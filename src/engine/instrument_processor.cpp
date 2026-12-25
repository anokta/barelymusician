#include "engine/instrument_processor.h"

#include <barelymusician.h>

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>

#include "core/constants.h"
#include "core/control.h"

namespace barely {

void InstrumentProcessor::SetControl(uint32_t instrument_index, BarelyInstrumentControlType type,
                                     float value) noexcept {
  auto& params = engine_.instrument_params[instrument_index];
  switch (type) {
    case BarelyInstrumentControlType_kGain:
      params.voice_params.gain = value * value;
      break;
    case BarelyInstrumentControlType_kPitchShift:
      params.pitch_shift = value;
      params.UpdatePitchIncrements(engine_.sample_rate);
      break;
    case BarelyInstrumentControlType_kStereoPan:
      params.voice_params.stereo_gains[0] = 0.5f * std::sqrt(1.0f - value);
      params.voice_params.stereo_gains[1] = 0.5f * std::sqrt(1.0f + value);
      break;
    case BarelyInstrumentControlType_kAttack:
      params.adr.SetAttack(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kDecay:
      params.adr.SetDecay(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kSustain:
      params.voice_params.sustain = value * value;
      break;
    case BarelyInstrumentControlType_kRelease:
      params.adr.SetRelease(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kSliceMode:
      params.slice_mode = static_cast<BarelySliceMode>(value);
      break;
    case BarelyInstrumentControlType_kOscMix:
      params.voice_params.osc_mix = value;
      break;
    case BarelyInstrumentControlType_kOscMode:
      params.osc_mode = static_cast<BarelyOscMode>(value);
      break;
    case BarelyInstrumentControlType_kOscNoiseMix:
      params.voice_params.osc_noise_mix = value;
      break;
    case BarelyInstrumentControlType_kOscPitchShift:
      params.osc_pitch_shift = value;
      params.UpdatePitchIncrements(engine_.sample_rate);
      break;
    case BarelyInstrumentControlType_kOscShape:
      params.voice_params.osc_shape = value;
      break;
    case BarelyInstrumentControlType_kOscSkew: {
      static constexpr float kOscSkewRange = 0.45f;  // of the phase
      params.voice_params.SetOscSkewPoint(0.5f - kOscSkewRange * value);
    } break;
    case BarelyInstrumentControlType_kCrushDepth:
      params.voice_params.bit_crusher_range = std::pow(2.0f, (1.0f - value) * 15.0f);
      break;
    case BarelyInstrumentControlType_kCrushRate:
      params.voice_params.bit_crusher_increment = std::min(
          2.0f * GetFrequency(1.0f - value, 0.5f * engine_.sample_rate) / engine_.sample_rate,
          1.0f);
      break;
    case BarelyInstrumentControlType_kDistortionMix:
      params.voice_params.distortion_mix = value;
      break;
    case BarelyInstrumentControlType_kDistortionDrive: {
      static constexpr float kMaxDistortionDrive = 20.0f;
      params.voice_params.distortion_drive = std::pow(kMaxDistortionDrive, value);
    } break;
    case BarelyInstrumentControlType_kDelaySend:
      params.target_send_params.delay_send = value;
      break;
    case BarelyInstrumentControlType_kReverbSend:
      params.target_send_params.reverb_send = value;
      break;
    case BarelyInstrumentControlType_kSidechainSend:
      params.target_send_params.sidechain_send = value;
      break;
    case BarelyInstrumentControlType_kFilterCutoff:
      params.voice_params.filter_params.SetCutoff(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kFilterResonance:
      params.voice_params.filter_params.SetResonance(value);
      break;
    case BarelyInstrumentControlType_kFilterTone:
      params.voice_params.filter_params.SetTone(value);
      break;
    case BarelyInstrumentControlType_kFilterSweep:
      params.voice_params.filter_sweep = value;
      break;
    case BarelyInstrumentControlType_kFilterAttack:
      params.filter_adr.SetAttack(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kFilterDecay:
      params.filter_adr.SetDecay(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kFilterSustain:
      params.voice_params.filter_sustain = value;
      break;
    case BarelyInstrumentControlType_kFilterRelease:
      params.filter_adr.SetRelease(engine_.sample_rate, value);
      break;
    case BarelyInstrumentControlType_kChorusMix:
      if (params.current_chorus_params.mix == 0.0f && params.target_chorus_params.mix == 0.0f &&
          value > 0.0f) {  // clear the delay lines
        engine_.instrument_choruses[instrument_index].Reset();
      }
      params.target_chorus_params.mix = value;
      break;
    case BarelyInstrumentControlType_kChorusDepth:
      params.target_chorus_params.depth = value;
      break;
    case BarelyInstrumentControlType_kChorusRate: {
      static constexpr float kChorusRateOctaveRange = 8.0f;  // from 1/16 to 16 hertz
      params.target_chorus_params.rate = std::pow(2.0f, kChorusRateOctaveRange * (value - 0.5f));
    } break;
    case BarelyInstrumentControlType_kRetrigger:
      params.should_retrigger = static_cast<bool>(value);
      break;
    case BarelyInstrumentControlType_kVoiceCount: {
      params.voice_count = static_cast<uint32_t>(value);
      // Release the previously active voices beyond the new voice count.
      uint32_t voice_index = params.first_voice_index;
      for (uint32_t i = 0; voice_index != kInvalidIndex; ++i) {
        auto& voice = engine_.GetVoice(voice_index);
        const uint32_t next_voice_index = voice.next_voice_index;
        if (i >= params.voice_count) {
          ReleaseVoice(voice, params);
          engine_.voice_pool.Release(voice_index);
        }
        voice_index = next_voice_index;
      }
    } break;
    default:
      assert(!"Invalid control type");
      return;
  }
  if (params.first_voice_index == kInvalidIndex && params.remaining_tail_frame_count == 0) {
    // Skip smoothing if there is no output.
    params.current_chorus_params = params.target_chorus_params;
    params.current_send_params = params.target_send_params;
  } else {
    params.remaining_smoothing_frame_count = engine_.smoothing_frame_count;
  }
  uint32_t voice_index = params.first_voice_index;
  while (voice_index != kInvalidIndex) {
    auto& voice = engine_.GetVoice(voice_index);
    voice.remaining_smoothing_frame_count = engine_.smoothing_frame_count;
    voice_index = voice.next_voice_index;
  }
}

void InstrumentProcessor::SetNoteControl(uint32_t instrument_index, float pitch,
                                         BarelyNoteControlType type, float value) noexcept {
  const auto& params = engine_.instrument_params[instrument_index];
  const uint32_t voice_index = FindVoice(params, pitch);
  if (voice_index == kInvalidIndex) {
    return;
  }
  auto& voice = engine_.GetVoice(voice_index);
  switch (type) {
    case BarelyNoteControlType_kGain:
      voice.note_params.gain = value * value;
      if (voice.envelope.IsStartFrame()) {
        voice.params.gain *= voice.note_params.gain;
      }
      voice.remaining_smoothing_frame_count = engine_.smoothing_frame_count;
      break;
    case BarelyNoteControlType_kPitchShift:
      voice.pitch_shift = value;
      voice.UpdatePitchIncrements(engine_.GetSlice(voice.instrument_index, voice.slice_index));
      if (voice.envelope.IsStartFrame()) {
        voice.params.osc_increment =
            params.voice_params.osc_increment * voice.note_params.osc_increment;
        voice.params.slice_increment =
            params.voice_params.slice_increment * voice.note_params.slice_increment;
      }
      voice.remaining_smoothing_frame_count = engine_.smoothing_frame_count;
      break;
    default:
      assert(!"Invalid note control type");
      break;
  }
}

void InstrumentProcessor::SetNoteOff(uint32_t instrument_index, float pitch) noexcept {
  const auto& params = engine_.instrument_params[instrument_index];
  const uint32_t voice_index = FindVoice(params, pitch);
  if (voice_index == kInvalidIndex) {
    return;
  }
  auto& voice = engine_.GetVoice(voice_index);
  if (params.first_slice_index == kInvalidIndex || params.slice_mode != BarelySliceMode_kOnce) {
    voice.envelope.Stop(params.adr, voice.params.sustain);
  } else {
    voice.is_note_off_pending = true;
  }
}

void InstrumentProcessor::SetNoteOn(uint32_t instrument_index, float pitch) noexcept {
  auto& params = engine_.instrument_params[instrument_index];
  if (const uint32_t voice_index = AcquireVoice(params, pitch); voice_index != kInvalidIndex) {
    auto& voice = engine_.GetVoice(voice_index);
    voice.instrument_index = instrument_index;
    voice.slice_index = engine_.SelectSlice(instrument_index, params.first_slice_index, pitch);
    voice.Start(params, engine_.GetSlice(instrument_index, voice.slice_index), pitch);
    voice.start_order = params.voice_start_count++;
  }
}

void InstrumentProcessor::SetSampleData(uint32_t instrument_index,
                                        uint32_t first_slice_index) noexcept {
  engine_.queued_sample_data_counts[instrument_index].fetch_sub(1, std::memory_order_acq_rel);
  auto& params = engine_.instrument_params[instrument_index];
  params.first_slice_index = first_slice_index;
  uint32_t active_voice_index = params.first_voice_index;
  while (active_voice_index != kInvalidIndex) {
    auto& voice = engine_.GetVoice(active_voice_index);
    voice.slice_index =
        engine_.SelectSlice(instrument_index, params.first_slice_index, voice.pitch);
    voice.UpdatePitchIncrements(engine_.GetSlice(instrument_index, voice.slice_index));
    voice.params.slice_increment =
        params.voice_params.slice_increment * voice.note_params.slice_increment;
    active_voice_index = voice.next_voice_index;
  }
}

uint32_t InstrumentProcessor::AcquireVoice(InstrumentParams& params, float pitch) noexcept {
  uint32_t current_voice_index = params.first_voice_index;
  uint32_t last_voice_index = current_voice_index;
  uint32_t oldest_active_voice_index = current_voice_index;
  uint32_t oldest_active_voice_age = 0;
  uint32_t active_voice_count = 0;
  while (current_voice_index != kInvalidIndex) {
    const auto& voice = engine_.GetVoice(current_voice_index);
    if (voice.pitch == pitch && (params.should_retrigger || voice.envelope.IsOn())) {
      return current_voice_index;
    }
    if (const uint32_t voice_age = params.voice_start_count - voice.start_order;
        voice_age > oldest_active_voice_age) {
      oldest_active_voice_index = current_voice_index;
      oldest_active_voice_age = voice_age;
    }
    ++active_voice_count;
    last_voice_index = current_voice_index;
    current_voice_index = voice.next_voice_index;
  }

  // Try to acquire a new voice.
  if (engine_.voice_pool.CanAcquire() && active_voice_count < params.voice_count) {
    const uint32_t new_voice_index = engine_.voice_pool.Acquire();
    VoiceState& new_voice = engine_.GetVoice(new_voice_index);
    new_voice.prev_voice_index = last_voice_index;
    new_voice.next_voice_index = kInvalidIndex;
    if (last_voice_index != kInvalidIndex) {
      engine_.GetVoice(last_voice_index).next_voice_index = new_voice_index;
    } else {
      params.first_voice_index = new_voice_index;
    }
    return new_voice_index;
  }

  // No voices are available to acquire, steal the oldest active voice.
  return oldest_active_voice_index;
}

void InstrumentProcessor::UpdateFilterEnvelope(VoiceState& voice,
                                               const InstrumentParams& instrument_params,
                                               int32_t frame_count) const noexcept {
  const bool is_start_frame = voice.filter_envelope.IsStartFrame();
  if (!voice.envelope.IsOn()) {
    voice.filter_envelope.Stop(instrument_params.filter_adr, voice.params.filter_sustain);
  }

  const auto get_next_cutoff = [&](int32_t next_frame_count) noexcept {
    const float level = voice.filter_envelope.Next(instrument_params.filter_adr,
                                                   voice.params.filter_sustain, next_frame_count);
    return std::clamp(voice.params.filter_params.cutoff + voice.params.filter_sweep * level, 0.0f,
                      1.0f);
  };

  if (voice.params.filter_sweep == 0.0f) {
    (void)get_next_cutoff(frame_count);
    voice.filter_params = voice.params.filter_params;
    voice.filter_g_increment = 0.0f;
    voice.filter_tilt_coeff_increment = 0.0f;
    return;
  }

  if (is_start_frame) {
    voice.filter_params.SetCutoff(engine_.sample_rate, get_next_cutoff(1));
  }

  // Ramp to the new cutoff by the end of the block.
  ToneFilterParams target_params = voice.params.filter_params;
  target_params.SetCutoff(engine_.sample_rate, get_next_cutoff(frame_count));
  const float frame_scale = 1.0f / static_cast<float>(frame_count);
  voice.filter_g_increment = frame_scale * (target_params.g - voice.filter_params.g);
  voice.filter_tilt_coeff_increment =
      frame_scale * (target_params.tilt_coeff - voice.filter_params.tilt_coeff);
}

}  // namespace barely
