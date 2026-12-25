#ifndef BARELYMUSICIAN_ENGINE_PARAMS_H_
#define BARELYMUSICIAN_ENGINE_PARAMS_H_

#include <barelymusician.h>

#include <cmath>
#include <cstdint>

#include "core/constants.h"
#include "core/control.h"
#include "dsp/bit_crusher.h"
#include "dsp/chorus.h"
#include "dsp/compressor.h"
#include "dsp/delay_filter.h"
#include "dsp/envelope.h"
#include "dsp/reverb.h"
#include "dsp/tone_filter.h"

namespace barely {

struct EffectParams {
  CompressorParams comp_params = {};
  CompressorParams sidechain_params = {};
  DelayParams delay_params = {};
  ReverbParams reverb_params = {};
  float gain = 1.0f;
};

struct SendParams {
  float delay_send = 0.0f;
  float reverb_send = 0.0f;
  float sidechain_send = 0.0f;

  void Approach(const SendParams& params, float coeff) noexcept {
    ApproachValue(delay_send, params.delay_send, coeff);
    ApproachValue(reverb_send, params.reverb_send, coeff);
    ApproachValue(sidechain_send, params.sidechain_send, coeff);
  }
};

struct VoiceParams {
  ToneFilterParams filter_params;

  float filter_sweep = 0.0f;
  float filter_sustain = 1.0f;

  float bit_crusher_range = kMaxBitCrusherRange;
  float bit_crusher_increment = 1.0f;

  float distortion_mix = 0.0f;
  float distortion_drive = 1.0f;

  float gain = 1.0f;
  float sustain = 1.0f;

  float osc_mix = 0.0f;
  float osc_noise_mix = 0.0f;

  float osc_shape = 0.0f;
  float osc_skew_point = 0.5f;              // of the phase that maps to the half cycle
  float osc_skew_slopes[2] = {1.0f, 1.0f};  // of the phase before and after the skew point

  float stereo_gains[kStereoChannelCount] = {0.5f, 0.5f};

  // Per-sample increments.
  float osc_increment = 0.0f;
  float slice_increment = 0.0f;

  void SetOscSkewPoint(float point) noexcept {
    osc_skew_point = point;
    osc_skew_slopes[0] = 0.5f / point;
    osc_skew_slopes[1] = 0.5f / (1.0f - point);
  }
};

struct InstrumentParams {
  VoiceParams voice_params = {};
  Envelope::Adr adr = {};
  Envelope::Adr filter_adr = {};

  ChorusParams current_chorus_params = {};
  ChorusParams target_chorus_params = {};

  SendParams current_send_params = {};
  SendParams target_send_params = {};

  BarelyOscMode osc_mode = BarelyOscMode_kCrossfade;
  BarelySliceMode slice_mode = BarelySliceMode_kSustain;

  float pitch_shift = 0.0f;
  float osc_pitch_shift = 0.0f;

  uint32_t first_slice_index = kInvalidIndex;
  uint32_t first_voice_index = kInvalidIndex;

  uint32_t voice_count = 0;
  uint32_t voice_start_count = 0;  // for round-robin voice stealing

  float output_samples[kStereoChannelCount * kMaxBlockFrameCount] = {};  // of all voices
  int32_t output_frame_count = 0;  // of the output samples in the current block

  int32_t remaining_smoothing_frame_count = 0;
  int32_t remaining_tail_frame_count = 0;  // of the output after the current block

  bool should_retrigger = false;

  void UpdatePitchIncrements(float sample_rate) noexcept {
    voice_params.osc_increment =
        std::pow(2.0f, osc_pitch_shift + pitch_shift) * kReferenceFreq / sample_rate;
    voice_params.slice_increment = std::pow(2.0f, pitch_shift) / sample_rate;
  }
};

}  // namespace barely

#endif  // BARELYMUSICIAN_ENGINE_PARAMS_H_
