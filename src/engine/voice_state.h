#ifndef BARELYMUSICIAN_ENGINE_VOICE_STATE_H_
#define BARELYMUSICIAN_ENGINE_VOICE_STATE_H_

#include <cmath>
#include <cstdint>

#include "core/constants.h"
#include "core/control.h"
#include "dsp/bit_crusher.h"
#include "dsp/envelope.h"
#include "dsp/sample_generators.h"
#include "dsp/tone_filter.h"
#include "engine/params.h"
#include "engine/slice_state.h"

namespace barely {

struct VoiceState {
  BitCrusher bit_crusher = {};
  Envelope envelope = {};
  Envelope filter_envelope = {};
  ToneFilter filter = {};

  VoiceParams params = {};
  SamplePosition slice_position = {};

  ToneFilterParams filter_params = {};  // modulated by the filter envelope
  float filter_g_increment = 0.0f;
  float filter_tilt_coeff_increment = 0.0f;

  struct {
    float gain = 1.0f;
    float osc_increment = 0.0f;
    float slice_increment = 0.0f;
  } note_params = {};

  float pitch = 0.0f;
  float pitch_shift = 0.0f;

  float osc_phase = 0.0f;

  uint32_t instrument_index = kInvalidIndex;
  uint32_t slice_index = kInvalidIndex;

  uint32_t prev_voice_index = kInvalidIndex;
  uint32_t next_voice_index = kInvalidIndex;

  uint32_t start_order = 0;  // for round-robin voice stealing

  int32_t remaining_smoothing_frame_count = 0;

  bool is_note_off_pending = false;

  void Approach(const VoiceParams& new_params, float coeff) noexcept {
    if (remaining_smoothing_frame_count == 0) {
      return;
    }
    if (--remaining_smoothing_frame_count == 0) {
      params = new_params;
      params.gain *= note_params.gain;
      params.osc_increment *= note_params.osc_increment;
      params.slice_increment *= note_params.slice_increment;
      return;
    }
    params.filter_params.Approach(new_params.filter_params, coeff);
    ApproachValue(params.filter_sweep, new_params.filter_sweep, coeff);
    ApproachValue(params.filter_sustain, new_params.filter_sustain, coeff);
    ApproachValue(params.gain, note_params.gain * new_params.gain, coeff);
    ApproachValue(params.sustain, new_params.sustain, coeff);
    ApproachValue(params.bit_crusher_increment, new_params.bit_crusher_increment, coeff);
    ApproachValue(params.bit_crusher_range, new_params.bit_crusher_range, coeff);
    ApproachValue(params.distortion_mix, new_params.distortion_mix, coeff);
    ApproachValue(params.distortion_drive, new_params.distortion_drive, coeff);
    ApproachValue(params.osc_mix, new_params.osc_mix, coeff);
    ApproachValue(params.osc_noise_mix, new_params.osc_noise_mix, coeff);
    ApproachValue(params.osc_shape, new_params.osc_shape, coeff);
    if (params.osc_skew_point != new_params.osc_skew_point) {
      float osc_skew_point = params.osc_skew_point;
      ApproachValue(osc_skew_point, new_params.osc_skew_point, coeff);
      params.SetOscSkewPoint(osc_skew_point);
    }
    ApproachValue(params.stereo_gains[0], new_params.stereo_gains[0], coeff);
    ApproachValue(params.stereo_gains[1], new_params.stereo_gains[1], coeff);
    ApproachValue(params.osc_increment, note_params.osc_increment * new_params.osc_increment,
                  coeff);
    ApproachValue(params.slice_increment, note_params.slice_increment * new_params.slice_increment,
                  coeff);
  }

  [[nodiscard]] const ToneFilterParams& NextFilterParams() noexcept {
    filter_params.g += filter_g_increment;
    filter_params.k = params.filter_params.k;
    filter_params.UpdateA();
    filter_params.tilt_amount = params.filter_params.tilt_amount;
    filter_params.tilt_coeff += filter_tilt_coeff_increment;
    return filter_params;
  }

  void Start(const InstrumentParams& instrument_params, const SliceState* slice,
             float note_pitch) noexcept {
    params = instrument_params.voice_params;
    note_params = {.gain = 1.0f};
    pitch = note_pitch;
    pitch_shift = 0.0f;
    UpdatePitchIncrements(slice);
    params.osc_increment *= note_params.osc_increment;
    params.slice_increment *= note_params.slice_increment;
    bit_crusher.Reset();
    filter.Reset();
    osc_phase = 0.0f;
    slice_position = {};
    is_note_off_pending = false;
    envelope.Start();
    filter_envelope.Reset();
    filter_envelope.Start();
    remaining_smoothing_frame_count = 0;
  }

  void UpdatePitchIncrements(const SliceState* slice) noexcept {
    const float shifted_pitch = pitch + pitch_shift;
    note_params.osc_increment = std::pow(2.0f, shifted_pitch);
    note_params.slice_increment =
        (slice != nullptr && slice->sample_count > 0)
            ? slice->sample_rate * std::pow(2.0f, shifted_pitch - slice->root_pitch)
            : 0.0f;
  }
};

}  // namespace barely

#endif  // BARELYMUSICIAN_ENGINE_VOICE_STATE_H_
