#ifndef BARELYMUSICIAN_DSP_REVERB_H_
#define BARELYMUSICIAN_DSP_REVERB_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>

#include "core/arena.h"
#include "core/constants.h"
#include "core/control.h"

namespace barely {

inline constexpr float kMaxDampingRatio = 0.4f;

struct ReverbParams {
  float mix = 1.0f;
  float feedback = 0.7f;
  float damping_ratio = 0.0f;
  float width = 1.0f;
  bool freeze = false;

  void Approach(const ReverbParams& params, float coeff) noexcept {
    ApproachValue(mix, params.mix, coeff);
    ApproachValue(feedback, params.feedback, coeff);
    ApproachValue(damping_ratio, params.damping_ratio, coeff);
    ApproachValue(width, params.width, coeff);
    freeze = params.freeze;
  }

  void SetFeedback(float room_size) noexcept { feedback = 0.7f + 0.28f * room_size; }
};

// Simple stereo reverb implementation based on freeverb.
class Reverb {
 public:
  Reverb(Arena& arena, float sample_rate) noexcept {
    const float sample_rate_scale = sample_rate / kTuningSampleRate;
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      for (int i = 0; i < kCombFilterCount; ++i) {
        const uint32_t frame_count =
            GetScaledTuning(kCombFilterTunings[i], channel, sample_rate_scale);
        comb_filters_[channel][i].Init(arena, frame_count);
        max_frame_count_ = std::max(max_frame_count_, frame_count);
      }
      for (int i = 0; i < kAllPassFilterCount; ++i) {
        all_pass_filters_[channel][i].Init(
            arena, GetScaledTuning(kAllPassFilterTunings[i], channel, sample_rate_scale));
      }
    }
    silent_frame_count_ = max_frame_count_;
  }

  void Process(const float* input_samples, float* output_samples, int32_t frame_count,
               const ReverbParams& params) noexcept {
    assert(frame_count <= kMaxBlockFrameCount);
    for (int32_t frame = 0; frame < frame_count;) {
      if (!params.freeze && input_samples[kStereoChannelCount * frame] == 0.0f &&
          input_samples[kStereoChannelCount * frame + 1] == 0.0f &&
          silent_frame_count_ == max_frame_count_) {  // skip if silent
        ++frame;
        continue;
      }
      // No frame can be skipped until the silent frame count reaches its maximum.
      const int32_t run_frame_count =
          params.freeze ? (frame_count - frame)
                        : std::clamp(static_cast<int32_t>(max_frame_count_ - silent_frame_count_),
                                     1, frame_count - frame);
      ProcessFrames(&input_samples[kStereoChannelCount * frame],
                    &output_samples[kStereoChannelCount * frame], run_frame_count, params);
      frame += run_frame_count;
    }
  }

 private:
  void ProcessFrames(const float* input_samples, float* output_samples, int32_t frame_count,
                     const ReverbParams& params) noexcept {
    float damping_ratio = 0.0f;
    float feedback = kMaxDelayFeedback;
    float mono_input_samples[kMaxBlockFrameCount] = {};
    if (!params.freeze) {
      damping_ratio = params.damping_ratio;
      feedback = params.feedback;
      for (int32_t frame = 0; frame < frame_count; ++frame) {
        mono_input_samples[frame] = (input_samples[kStereoChannelCount * frame] +
                                     input_samples[kStereoChannelCount * frame + 1]) *
                                    kStereoInputGain;
      }
    }

    float wet_samples[kStereoChannelCount][kMaxBlockFrameCount] = {};
    float peaks[kMaxBlockFrameCount] = {};
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      for (int i = 0; i < kCombFilterCount; ++i) {
        comb_filters_[channel][i].Process(mono_input_samples, wet_samples[channel], peaks,
                                          frame_count, feedback, damping_ratio);
      }
      for (int i = 0; i < kAllPassFilterCount; ++i) {
        all_pass_filters_[channel][i].Process(wet_samples[channel], frame_count);
      }
      for (int32_t frame = 0; frame < frame_count; ++frame) {
        peaks[frame] = std::max(peaks[frame], std::abs(wet_samples[channel][frame]));
      }
    }

    const float wet_1 = params.mix * 0.5f * (1.0f + params.width);
    const float wet_2 = params.mix * 0.5f * (1.0f - params.width);
    for (int32_t frame = 0; frame < frame_count; ++frame) {
      silent_frame_count_ =
          (!params.freeze && mono_input_samples[frame] == 0.0f && peaks[frame] < kSilenceThreshold)
              ? std::min(silent_frame_count_ + 1, max_frame_count_)
              : 0;
      output_samples[kStereoChannelCount * frame] +=
          wet_1 * wet_samples[0][frame] + wet_2 * wet_samples[1][frame];
      output_samples[kStereoChannelCount * frame + 1] +=
          wet_1 * wet_samples[1][frame] + wet_2 * wet_samples[0][frame];
    }
  }

  static constexpr float kTuningSampleRate = 44100.0f;

  static constexpr int kCombFilterCount = 8;
  static constexpr std::array<int, kCombFilterCount> kCombFilterTunings = {
      1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617,
  };

  static constexpr int kAllPassFilterCount = 4;
  static constexpr std::array<int, kAllPassFilterCount> kAllPassFilterTunings = {
      556,
      441,
      341,
      225,
  };
  static constexpr float kAllPassFeedback = 0.5f;

  static constexpr float kStereoInputGain = 0.0075f;
  static constexpr int kStereoSpread = 23;

  static constexpr float kSilenceThreshold = 1e-5f;  // -100 decibels

  [[nodiscard]] static uint32_t GetScaledTuning(int base_tuning, int channel,
                                                float sample_rate_scale) noexcept {
    return std::max(
        static_cast<uint32_t>(static_cast<float>((base_tuning + channel * kStereoSpread)) *
                              sample_rate_scale),
        1u);
  }

  class CombFilter {
   public:
    void Init(Arena& arena, uint32_t frame_count) noexcept {
      delay_samples_ = arena.AllocArray<float>(frame_count);
      frame_count_ = frame_count;
    }

    // Adds the output samples, and updates their peaks.
    void Process(const float* input_samples, float* output_samples, float* peaks,
                 int32_t frame_count, float feedback, float damping_ratio) noexcept {
      float damped_sample = damped_sample_;
      uint32_t write_frame = write_frame_;
      for (int32_t frame = 0; frame < frame_count; ++frame) {
        const float output_sample = delay_samples_[write_frame];
        damped_sample = std::lerp(output_sample, damped_sample, damping_ratio);
        delay_samples_[write_frame] = input_samples[frame] + damped_sample * feedback;
        if (++write_frame == frame_count_) {
          write_frame = 0;
        }
        output_samples[frame] += output_sample;
        peaks[frame] = std::max(peaks[frame], std::abs(output_sample));
      }
      damped_sample_ = damped_sample;
      write_frame_ = write_frame;
    }

   private:
    float* delay_samples_ = nullptr;
    float damped_sample_ = 0.0f;
    uint32_t write_frame_ = 0;
    uint32_t frame_count_ = 1;
  };

  class AllPassFilter {
   public:
    void Init(Arena& arena, uint32_t frame_count) noexcept {
      delay_samples_ = arena.AllocArray<float>(frame_count);
      frame_count_ = frame_count;
    }

    // Processes the samples in place.
    void Process(float* samples, int32_t frame_count) noexcept {
      uint32_t write_frame = write_frame_;
      for (int32_t frame = 0; frame < frame_count; ++frame) {
        const float delayed_sample = delay_samples_[write_frame];
        delay_samples_[write_frame] = samples[frame] + delayed_sample * kAllPassFeedback;
        samples[frame] = delayed_sample - samples[frame];
        if (++write_frame == frame_count_) {
          write_frame = 0;
        }
      }
      write_frame_ = write_frame;
    }

   private:
    float* delay_samples_ = nullptr;
    uint32_t write_frame_ = 0;
    uint32_t frame_count_ = 1;
  };

  std::array<std::array<CombFilter, kCombFilterCount>, kStereoChannelCount> comb_filters_ = {};
  std::array<std::array<AllPassFilter, kAllPassFilterCount>, kStereoChannelCount>
      all_pass_filters_ = {};

  uint32_t max_frame_count_ = 0;
  uint32_t silent_frame_count_ = 0;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_REVERB_H_
