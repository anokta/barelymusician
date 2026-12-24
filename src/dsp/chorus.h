#ifndef BARELYMUSICIAN_DSP_CHORUS_H_
#define BARELYMUSICIAN_DSP_CHORUS_H_

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>

#include "core/arena.h"
#include "core/constants.h"
#include "core/control.h"

namespace barely {

struct ChorusParams {
  float mix = 0.0f;
  float depth = 0.5f;  // normalized
  float rate = 1.0f;   // hertz

  void Approach(const ChorusParams& params, float coeff) noexcept {
    ApproachValue(mix, params.mix, coeff);
    ApproachValue(depth, params.depth, coeff);
    ApproachValue(rate, params.rate, coeff);
  }
};

// Stereo chorus with a short delay line per channel that are modulated in opposite phases.
class Chorus {
 public:
  Chorus() noexcept = default;
  Chorus(Arena& arena, float sample_rate) noexcept
      : frame_count_(  // +1 for the frame being written, and +1 for rounding of the longest delay
            static_cast<int32_t>(std::ceil((kDelaySeconds + kMaxDepthSeconds) * sample_rate)) + 2),
        delay_frame_count_(kDelaySeconds * sample_rate),
        max_depth_frame_count_(kMaxDepthSeconds * sample_rate),
        sample_interval_(1.0f / sample_rate) {
    assert(sample_rate > 0.0f);
    delay_samples_ = arena.AllocArray<float>(kStereoChannelCount * frame_count_);
  }

  void Process(float frame[kStereoChannelCount], const ChorusParams& params) noexcept {
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      delay_samples_[kStereoChannelCount * write_frame_ + channel] = frame[channel];
    }

    // Shape a triangle wave like a sine wave to avoid sudden pitch changes at its peaks.
    const float triangle = 4.0f * std::abs(lfo_phase_ - 0.5f) - 1.0f;
    const float lfo = triangle * (1.5f - 0.5f * triangle * triangle);
    const float depth_frame_count = lfo * params.depth * max_depth_frame_count_;

    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      float position = static_cast<float>(write_frame_) - delay_frame_count_ -
                       ((channel == 0) ? depth_frame_count : -depth_frame_count);
      if (position < 0.0f) {
        position += static_cast<float>(frame_count_);
      }
      int32_t index = static_cast<int32_t>(position);
      const float fraction = position - static_cast<float>(index);
      if (index >= frame_count_) {
        index -= frame_count_;
      }
      const int32_t next_index = (index + 1 < frame_count_) ? (index + 1) : 0;
      const float delayed_sample =
          std::lerp(delay_samples_[kStereoChannelCount * index + channel],
                    delay_samples_[kStereoChannelCount * next_index + channel], fraction);
      frame[channel] = std::lerp(frame[channel], delayed_sample, params.mix);
    }

    if (++write_frame_ == frame_count_) {
      write_frame_ = 0;
    }
    lfo_phase_ += params.rate * sample_interval_;
    if (lfo_phase_ >= 1.0f) {
      lfo_phase_ -= 1.0f;
    }
  }

  void Reset() noexcept {
    std::fill_n(delay_samples_, kStereoChannelCount * frame_count_, 0.0f);
    write_frame_ = 0;
    lfo_phase_ = 0.0f;
  }

  [[nodiscard]] int32_t frame_count() const noexcept { return frame_count_; }

 private:
  static constexpr float kDelaySeconds = 0.006f;
  static constexpr float kMaxDepthSeconds = 0.004f;

  float* delay_samples_ = nullptr;  // interleaved
  int32_t frame_count_ = 0;
  int32_t write_frame_ = 0;

  float delay_frame_count_ = 0.0f;
  float max_depth_frame_count_ = 0.0f;
  float sample_interval_ = 0.0f;
  float lfo_phase_ = 0.0f;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_CHORUS_H_
