#ifndef BARELYMUSICIAN_DSP_REVERB_H_
#define BARELYMUSICIAN_DSP_REVERB_H_

#include <algorithm>
#include <array>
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

  void Process(const float input_frame[kStereoChannelCount],
               float output_frame[kStereoChannelCount], const ReverbParams& params) noexcept {
    if (!params.freeze && input_frame[0] == 0.0f && input_frame[1] == 0.0f &&
        silent_frame_count_ == max_frame_count_) {  // skip if silent
      return;
    }

    float damping_ratio = 0.0f;
    float feedback = kMaxDelayFeedback;
    float input_sample = 0.0f;
    if (!params.freeze) {
      damping_ratio = params.damping_ratio;
      feedback = params.feedback;
      input_sample = (input_frame[0] + input_frame[1]) * kStereoInputGain;
    }

    float wet_frame[kStereoChannelCount] = {};
    float peak = 0.0f;
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      for (int i = 0; i < kCombFilterCount; ++i) {
        const float comb_sample =
            comb_filters_[channel][i].Process(input_sample, feedback, damping_ratio);
        wet_frame[channel] += comb_sample;
        peak = std::max(peak, std::abs(comb_sample));
      }
      for (int i = 0; i < kAllPassFilterCount; ++i) {
        wet_frame[channel] = all_pass_filters_[channel][i].Process(wet_frame[channel]);
      }
      peak = std::max(peak, std::abs(wet_frame[channel]));
    }

    silent_frame_count_ = (!params.freeze && input_sample == 0.0f && peak < kSilenceThreshold)
                              ? std::min(silent_frame_count_ + 1, max_frame_count_)
                              : 0;

    const float wet_1 = params.mix * 0.5f * (1.0f + params.width);
    const float wet_2 = params.mix * 0.5f * (1.0f - params.width);
    output_frame[0] += wet_1 * wet_frame[0] + wet_2 * wet_frame[1];
    output_frame[1] += wet_1 * wet_frame[1] + wet_2 * wet_frame[0];
  }

 private:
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

    [[nodiscard]] float Process(float input_sample, float feedback, float damping_ratio) noexcept {
      const float output_sample = delay_samples_[write_frame_];
      damped_sample_ = std::lerp(output_sample, damped_sample_, damping_ratio);
      delay_samples_[write_frame_] = input_sample + damped_sample_ * feedback;
      if (++write_frame_ == frame_count_) {
        write_frame_ = 0;
      }
      return output_sample;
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

    [[nodiscard]] float Process(float input_sample) noexcept {
      const float delayed_sample = delay_samples_[write_frame_];
      const float output_sample = delayed_sample - input_sample;
      delay_samples_[write_frame_] = input_sample + delayed_sample * kAllPassFeedback;
      if (++write_frame_ == frame_count_) {
        write_frame_ = 0;
      }
      return output_sample;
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
