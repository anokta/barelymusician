#ifndef BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_
#define BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_

#include <barelymusician.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/constants.h"
#include "core/pool.h"
#include "core/rng.h"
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

  void Init(uint32_t instrument_index) const noexcept {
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
    instrument_params.adr.SetRelease(engine_.sample_rate, 0.0f);
    instrument_params.osc_increment = kReferenceFreq / engine_.sample_rate;
    instrument_params.slice_increment = 1.0f / engine_.sample_rate;
    instrument_params.voice_params.filter_params.SetCutoff(engine_.sample_rate, 1.0f);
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

  template <bool kIsSidechainSend = false>
  void ProcessAllVoices(float delay_frame[kStereoChannelCount],
                        float reverb_frame[kStereoChannelCount],
                        float sidechain_frame[kStereoChannelCount],
                        float output_frame[kStereoChannelCount]) noexcept {
    for (uint32_t i = 0; i < engine_.voice_pool.ActiveCount();) {
      const uint32_t voice_index = engine_.voice_pool.GetActive(i);
      VoiceState& voice = engine_.GetVoice(voice_index);
      if constexpr (kIsSidechainSend) {
        if (!voice.envelope.IsActive()) {
          ReleaseVoice(voice, engine_.instrument_params[voice.instrument_index]);
          engine_.voice_pool.Release(voice_index);
          continue;
        }
      }
      ProcessVoice<kIsSidechainSend>(voice, engine_.instrument_params[voice.instrument_index],
                                     delay_frame, reverb_frame, sidechain_frame, output_frame);
      ++i;
    }
  }

 private:
  [[nodiscard]] uint32_t AcquireVoice(InstrumentParams& params, float pitch) noexcept;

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

  template <bool kIsSidechainSend = false>
  void ProcessVoice(VoiceState& voice, const InstrumentParams& instrument_params,
                    float delay_frame[kStereoChannelCount], float reverb_frame[kStereoChannelCount],
                    float sidechain_frame[kStereoChannelCount],
                    float output_frame[kStereoChannelCount]) noexcept {
    if constexpr (kIsSidechainSend) {
      if (voice.params.sidechain_send <= 0.0f) {
        return;
      }
    } else {
      if (voice.params.sidechain_send > 0.0f) {
        return;
      }
    }

    const SliceState* slice = engine_.GetSlice(voice.instrument_index, voice.slice_index);

    if (voice.stop_on_slice_end &&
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

    float osc_increment = instrument_params.osc_increment * voice.note_params.osc_increment;
    if (instrument_params.osc_mode == BarelyOscMode_kMf) {
      osc_increment += slice_sample * osc_increment;
    }
    osc_increment = std::min(osc_increment, 0.5f);

    float osc_output = 0.0f;
    if (voice.params.osc_mix > 0.0f) {
      float osc_sample = 0.0f;
      if (voice.params.osc_noise_mix < 1.0f) {
        const float osc_skew_scale = 1.0f + voice.params.osc_skew;
        const float skewed_osc_phase = std::min(1.0f, osc_skew_scale * voice.osc_phase);
        osc_sample =
            engine_.osc_wavetable.GenerateSample(voice.params.osc_shape, skewed_osc_phase,
                                                 std::max(osc_skew_scale, 1.0f) * osc_increment);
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

    float slice_increment = instrument_params.slice_increment * voice.note_params.slice_increment;
    if (slice_increment > 0) {
      if (instrument_params.osc_mode == BarelyOscMode_kFm) {
        slice_increment += osc_output * slice_increment;
      }
      voice.slice_position.Advance(slice_increment);
      if (is_slice_looping && slice != nullptr &&
          voice.slice_position.index >= slice->sample_count) {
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
    output = Distortion(output, voice.params.distortion_amount, voice.params.distortion_drive);
    output = voice.filter.Next(output, voice.params.filter_params);

    output *= voice.params.gain;

    const float left_gain = 0.5f * (1.0f - voice.params.stereo_pan);
    const float right_gain = 1.0f - left_gain;

    float left_output = left_gain * output;    // NOLINT(misc-const-correctness)
    float right_output = right_gain * output;  // NOLINT(misc-const-correctness)

    if constexpr (kIsSidechainSend) {
      sidechain_frame[0] += voice.params.sidechain_send * left_output;
      sidechain_frame[1] += voice.params.sidechain_send * right_output;
    } else {
      if (voice.params.sidechain_send < 0.0f) {
        const float sidechain_send = -voice.params.sidechain_send;
        left_output = std::lerp(left_output, sidechain_frame[0] * left_output, sidechain_send);
        right_output = std::lerp(right_output, sidechain_frame[1] * right_output, sidechain_send);
      }
    }

    delay_frame[0] += voice.params.delay_send * left_output;
    delay_frame[1] += voice.params.delay_send * right_output;

    const float wet_scale = std::min(voice.params.reverb_send, 1.0f);
    reverb_frame[0] += wet_scale * left_output;
    reverb_frame[1] += wet_scale * right_output;

    const float dry_scale =
        (voice.params.reverb_send <= 1.0f) ? 1.0f : (2.0f - voice.params.reverb_send);
    output_frame[0] += dry_scale * left_output;
    output_frame[1] += dry_scale * right_output;

    voice.Approach(instrument_params.voice_params, engine_.smoothing_coeff);
  }

  EngineState& engine_;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_ENGINE_INSTRUMENT_PROCESSOR_H_
