#ifndef BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_
#define BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_

#include <barelymusician.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

#include "core/constants.h"
#include "core/control.h"
#include "core/pool.h"
#include "dsp/distortion.h"
#include "dsp/sample_generators.h"
#include "dsp/tone_filter.h"
#include "engine/engine_state.h"
#include "engine/params.h"
#include "engine/slice_state.h"
#include "engine/voice_state.h"

namespace barely {

class InstrumentProcessor {
 public:
  explicit InstrumentProcessor(EngineState& engine) noexcept : engine_(engine) {}

  void SetControl(uint32_t instrument_index, BarelyInstrumentControlType type,
                  float value) noexcept;
  void SetNoteControl(uint32_t instrument_index, float pitch, BarelyNoteControlType type,
                      float value) noexcept;
  void SetNoteOff(uint32_t instrument_index, float pitch) noexcept;
  void SetNoteOn(uint32_t instrument_index, float pitch) noexcept;
  void SetSampleData(uint32_t instrument_index, uint32_t first_slice_index) noexcept;

  void Init(uint32_t instrument_index) noexcept {
    InstrumentParams& instrument_params = engine_.instrument_params[instrument_index];
    uint32_t voice_index = instrument_params.first_voice_index;
    while (voice_index != kInvalidIndex) {
      auto& voice = engine_.GetVoice(voice_index);
      const uint32_t next_voice_index = voice.next_voice_index;
      voice.prev_voice_index = kInvalidIndex;
      voice.next_voice_index = kInvalidIndex;
      engine_.voice_pool.Release(voice_index);
      voice_index = next_voice_index;
    }
    instrument_params = {};
    for (int i = 0; i < BarelyInstrumentControlType_kCount; ++i) {
      const auto type = static_cast<BarelyInstrumentControlType>(i);
      SetControl(instrument_index, type, kInstrumentControls[type].default_value);
    }
  }

  void Shutdown(uint32_t instrument_index) const noexcept {
    engine_.queued_sample_data_counts[instrument_index].fetch_sub(1, std::memory_order_acq_rel);
    const InstrumentParams& params = engine_.instrument_params[instrument_index];
    uint32_t voice_index = params.first_voice_index;
    while (voice_index != kInvalidIndex) {
      auto& voice = engine_.GetVoice(voice_index);
      voice.slice_index = kInvalidIndex;
      voice.envelope.Stop(params.adr, voice.params.sustain);
      voice_index = voice.next_voice_index;
    }
  }

  void ApproachAllInstruments(int32_t frame) const noexcept {
    for (uint32_t i = 0; i < engine_.output_instrument_count; ++i) {
      auto& params = engine_.instrument_params[engine_.output_instrument_indices[i]];
      if (frame < params.output_frame_count && params.remaining_smoothing_frame_count > 0) {
        if (--params.remaining_smoothing_frame_count == 0) {
          params.current_chorus_params = params.target_chorus_params;
          params.current_send_params = params.target_send_params;
        } else {
          params.current_chorus_params.Approach(params.target_chorus_params,
                                                engine_.smoothing_coeff);
          params.current_send_params.Approach(params.target_send_params, engine_.smoothing_coeff);
        }
      }
    }
  }

  template <bool kIsSidechainSend>
  void ProcessAllInstruments(int32_t frame, float delay_frame[kStereoChannelCount],
                             float reverb_frame[kStereoChannelCount],
                             float sidechain_frame[kStereoChannelCount],
                             float output_frame[kStereoChannelCount]) noexcept {
    for (uint32_t i = 0; i < engine_.output_instrument_count; ++i) {
      const uint32_t instrument_index = engine_.output_instrument_indices[i];
      auto& params = engine_.instrument_params[instrument_index];
      if (frame < params.output_frame_count &&
          (params.current_send_params.sidechain_send > 0.0f) == kIsSidechainSend) {
        float* instrument_frame = &params.output_samples[kStereoChannelCount * frame];
        if (params.current_chorus_params.mix > 0.0f) {
          engine_.instrument_choruses[instrument_index].Process(instrument_frame,
                                                                params.current_chorus_params);
        }
        ProcessInstrument<kIsSidechainSend>(params.current_send_params, instrument_frame,
                                            delay_frame, reverb_frame, sidechain_frame,
                                            output_frame);
      }
    }
  }

  void ProcessAllVoices(int32_t frame_count) noexcept {
    // Keep the instruments with remaining tails, which have output without any voices.
    uint32_t output_instrument_count = 0;
    for (uint32_t i = 0; i < engine_.output_instrument_count; ++i) {
      const uint32_t instrument_index = engine_.output_instrument_indices[i];
      auto& params = engine_.instrument_params[instrument_index];
      params.output_frame_count = 0;
      if (params.remaining_tail_frame_count > 0) {
        std::fill_n(params.output_samples, kStereoChannelCount * frame_count, 0.0f);
        engine_.output_instrument_indices[output_instrument_count++] = instrument_index;
      }
    }
    engine_.output_instrument_count = output_instrument_count;

    for (uint32_t i = 0; i < engine_.voice_pool.ActiveCount();) {
      const uint32_t voice_index = engine_.voice_pool.GetActive(i);
      VoiceState& voice = engine_.GetVoice(voice_index);
      auto& params = engine_.instrument_params[voice.instrument_index];
      if (params.output_frame_count == 0 && params.remaining_tail_frame_count == 0) {
        std::fill_n(params.output_samples, kStereoChannelCount * frame_count, 0.0f);
        engine_.output_instrument_indices[engine_.output_instrument_count++] =
            voice.instrument_index;
      }
      params.output_frame_count =
          std::max(params.output_frame_count, ProcessVoice(voice, params, frame_count));
      if (voice.envelope.IsActive()) {
        ++i;
      } else {
        ReleaseVoice(voice, params);
        engine_.voice_pool.Release(voice_index);
      }
    }

    // Extend the output by the tail of the chorus, which outlasts the voices by its delay.
    for (uint32_t i = 0; i < engine_.output_instrument_count; ++i) {
      const uint32_t instrument_index = engine_.output_instrument_indices[i];
      auto& params = engine_.instrument_params[instrument_index];
      const bool has_chorus =
          params.current_chorus_params.mix > 0.0f || params.target_chorus_params.mix > 0.0f;
      const int32_t end_frame =
          (params.output_frame_count > 0)
              ? (params.output_frame_count +
                 (has_chorus ? engine_.instrument_choruses[instrument_index].frame_count() : 0))
              : params.remaining_tail_frame_count;
      params.output_frame_count = std::min(end_frame, frame_count);
      params.remaining_tail_frame_count = end_frame - params.output_frame_count;
    }
  }

 private:
  [[nodiscard]] uint32_t AcquireVoice(InstrumentParams& params, float pitch) noexcept;

  [[nodiscard]] uint32_t FindVoice(const InstrumentParams& params, float pitch) const noexcept {
    uint32_t voice_index = params.first_voice_index;
    while (voice_index != kInvalidIndex) {
      const auto& voice = engine_.GetVoice(voice_index);
      if (voice.pitch == pitch && voice.envelope.IsOn()) {
        return voice_index;
      }
      voice_index = voice.next_voice_index;
    }
    return kInvalidIndex;
  }

  void ReleaseVoice(VoiceState& voice, InstrumentParams& params) noexcept {
    if (voice.prev_voice_index != kInvalidIndex) {
      engine_.GetVoice(voice.prev_voice_index).next_voice_index = voice.next_voice_index;
      if (voice.next_voice_index != kInvalidIndex) {
        engine_.GetVoice(voice.next_voice_index).prev_voice_index = voice.prev_voice_index;
      }
      voice.prev_voice_index = kInvalidIndex;
    } else {
      params.first_voice_index = voice.next_voice_index;
      if (voice.next_voice_index != kInvalidIndex) {
        engine_.GetVoice(voice.next_voice_index).prev_voice_index = kInvalidIndex;
      }
    }
    voice.next_voice_index = kInvalidIndex;
  }

  template <bool kIsSidechainSend>
  static void ProcessInstrument(const SendParams& send_params,
                                const float instrument_frame[kStereoChannelCount],
                                float delay_frame[kStereoChannelCount],
                                float reverb_frame[kStereoChannelCount],
                                float sidechain_frame[kStereoChannelCount],
                                float output_frame[kStereoChannelCount]) noexcept {
    float left_output = instrument_frame[0];   // NOLINT(misc-const-correctness)
    float right_output = instrument_frame[1];  // NOLINT(misc-const-correctness)

    if constexpr (kIsSidechainSend) {
      sidechain_frame[0] += send_params.sidechain_send * left_output;
      sidechain_frame[1] += send_params.sidechain_send * right_output;
    } else {
      if (send_params.sidechain_send < 0.0f) {
        const float sidechain_send = -send_params.sidechain_send;
        left_output = std::lerp(left_output, sidechain_frame[0] * left_output, sidechain_send);
        right_output = std::lerp(right_output, sidechain_frame[1] * right_output, sidechain_send);
      }
    }

    const float delay_scale = std::min(send_params.delay_send, 1.0f);
    delay_frame[0] += delay_scale * left_output;
    delay_frame[1] += delay_scale * right_output;

    const float reverb_scale = std::min(send_params.reverb_send, 1.0f);
    reverb_frame[0] += reverb_scale * left_output;
    reverb_frame[1] += reverb_scale * right_output;

    const float dry_scale = std::min(2.0f - send_params.delay_send, 1.0f) *
                            std::min(2.0f - send_params.reverb_send, 1.0f);
    output_frame[0] += dry_scale * left_output;
    output_frame[1] += dry_scale * right_output;
  }

  // Returns the number of processed frames, which is less than `frame_count` if the voice ends.
  [[nodiscard]] int32_t ProcessVoice(VoiceState& voice, InstrumentParams& instrument_params,
                                     int32_t frame_count) noexcept {
    const SliceState* slice = engine_.GetSlice(voice.instrument_index, voice.slice_index);
    UpdateFilterEnvelope(voice, instrument_params, frame_count);
    for (int32_t frame = 0; frame < frame_count; ++frame) {
      ProcessVoiceFrame(voice, instrument_params, slice,
                        &instrument_params.output_samples[kStereoChannelCount * frame]);
      if (!voice.envelope.IsActive()) {
        return frame + 1;
      }
    }
    return frame_count;
  }

  void ProcessVoiceFrame(VoiceState& voice, const InstrumentParams& instrument_params,
                         const SliceState* slice,
                         float instrument_frame[kStereoChannelCount]) noexcept {
    if (voice.is_note_off_pending &&
        (slice == nullptr || instrument_params.slice_mode != BarelySliceMode_kOnce)) {
      voice.envelope.Stop(instrument_params.adr, voice.params.sustain);
    } else if (instrument_params.slice_mode == BarelySliceMode_kOnce && slice != nullptr &&
               voice.slice_position.index >= slice->sample_count) {
      voice.envelope.Reset();
    }

    const bool is_slice_looping = instrument_params.slice_mode == BarelySliceMode_kLoop;
    const float slice_sample = (slice != nullptr)
                                   ? ReadSample(slice->samples, slice->sample_count,
                                                voice.slice_position, is_slice_looping)
                                   : 0.0f;
    const float slice_output = (1.0f - voice.params.osc_mix) * slice_sample;

    float osc_increment = voice.params.osc_increment;
    if (instrument_params.osc_mode == BarelyOscMode_kMf) {
      osc_increment += slice_sample * osc_increment;
    }
    osc_increment = std::clamp(osc_increment, 0.0f, 0.5f);

    float osc_output = 0.0f;
    if (voice.params.osc_mix > 0.0f) {
      float osc_sample = 0.0f;
      if (voice.params.osc_noise_mix < 1.0f) {
        const bool is_before_skew_point = voice.osc_phase < voice.params.osc_skew_point;
        const float osc_skew_slope = voice.params.osc_skew_slopes[is_before_skew_point ? 0 : 1];
        const float skewed_osc_phase =
            is_before_skew_point
                ? osc_skew_slope * voice.osc_phase
                : 0.5f + osc_skew_slope * (voice.osc_phase - voice.params.osc_skew_point);
        osc_sample = engine_.osc_wavetable.GenerateSample(voice.params.osc_shape, skewed_osc_phase,
                                                          osc_skew_slope * osc_increment);
      }
      if (voice.params.osc_noise_mix > 0.0f) {
        osc_sample = std::lerp(osc_sample, GenerateNoiseSample(engine_.audio_rng),
                               voice.params.osc_noise_mix);
      }
      osc_output = osc_sample * voice.params.osc_mix;
    }

    voice.osc_phase += osc_increment;
    if (voice.osc_phase >= 1.0f) {
      voice.osc_phase -= 1.0f;
    }

    float slice_increment = voice.params.slice_increment;
    if (slice_increment > 0.0f && slice != nullptr &&
        (is_slice_looping || voice.slice_position.index < slice->sample_count)) {
      if (instrument_params.osc_mode == BarelyOscMode_kFm) {
        slice_increment = std::max(slice_increment + osc_output * slice_increment, 0.0f);
      }
      voice.slice_position.Advance(
          std::min(slice_increment, static_cast<float>(slice->sample_count)));
      if (is_slice_looping && voice.slice_position.index >= slice->sample_count) {
        voice.slice_position.index %= slice->sample_count;
      }
    }

    float output = voice.envelope.Next(instrument_params.adr, voice.params.sustain);

    if (instrument_params.osc_mode == BarelyOscMode_kCrossfade ||
        instrument_params.osc_mode == BarelyOscMode_kMf) {
      output *= osc_output + slice_output;
    } else if (instrument_params.osc_mode == BarelyOscMode_kFm) {
      output *= slice_sample;
    } else if (instrument_params.osc_mode == BarelyOscMode_kRing) {
      output *= osc_output * slice_sample + slice_output;
    } else if (instrument_params.osc_mode == BarelyOscMode_kAm) {
      output *= std::abs(osc_output) * slice_sample + slice_output;
    } else if (instrument_params.osc_mode == BarelyOscMode_kMa) {
      output *= osc_output * std::abs(slice_sample) + slice_output;
    }

    output = voice.bit_crusher.Next(output, voice.params.bit_crusher_range,
                                    voice.params.bit_crusher_increment);
    output = Distortion(output, voice.params.distortion_mix, voice.params.distortion_drive);
    output =
        voice.filter.Next(output, (voice.params.filter_sweep != 0.0f) ? voice.NextFilterParams()
                                                                      : voice.params.filter_params);

    output *= voice.params.gain;

    instrument_frame[0] += voice.params.stereo_gains[0] * output;
    instrument_frame[1] += voice.params.stereo_gains[1] * output;

    voice.Approach(instrument_params.voice_params, engine_.smoothing_coeff);
  }

  void UpdateFilterEnvelope(VoiceState& voice, const InstrumentParams& instrument_params,
                            int32_t frame_count) const noexcept;

  EngineState& engine_;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_
