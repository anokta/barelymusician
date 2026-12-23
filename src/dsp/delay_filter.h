#ifndef BARELYMUSICIAN_DSP_DELAY_FILTER_H_
#define BARELYMUSICIAN_DSP_DELAY_FILTER_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/arena.h"
#include "core/constants.h"
#include "core/control.h"
#include "dsp/one_pole_filter.h"

namespace barely {

struct DelayParams {
  float mix = 1.0f;

  float frame_count = 1.0f;
  float feedback = 0.0f;

  float lpf_coeff = 0.0f;
  float hpf_coeff = 1.0f;

  float ping_pong = 0.0f;
  float reverb_send = 0.0f;

  void Approach(const DelayParams& params, float coeff) noexcept {
    ApproachValue(mix, params.mix, coeff);
    ApproachValue(frame_count, params.frame_count, coeff);
    ApproachValue(feedback, params.feedback, coeff);
    ApproachValue(lpf_coeff, params.lpf_coeff, coeff);
    ApproachValue(hpf_coeff, params.hpf_coeff, coeff);
    ApproachValue(ping_pong, params.ping_pong, coeff);
    ApproachValue(reverb_send, params.reverb_send, coeff);
  }
};

// Delay filter with smooth interpolation.
class DelayFilter {
 public:
  DelayFilter(Arena& arena, uint32_t max_frame_count) noexcept
      : delay_samples_(arena.AllocArray<int16_t>(max_frame_count *
                                                 static_cast<uint32_t>(kStereoChannelCount))),
        max_frame_count_(max_frame_count),
        silent_frame_count_(max_frame_count) {
    assert(max_frame_count > 0);
  }

  void Process(const float* input_samples, float* reverb_samples, float* output_samples,
               int32_t frame_count, const DelayParams& params) noexcept {
    assert(params.frame_count > 0);
    assert(static_cast<uint32_t>(params.frame_count) <= max_frame_count_);
    for (int32_t frame = 0; frame < frame_count; ++frame) {
      ProcessFrame(&input_samples[kStereoChannelCount * frame],
                   &reverb_samples[kStereoChannelCount * frame],
                   &output_samples[kStereoChannelCount * frame], params);
    }
  }

 private:
  void ProcessFrame(const float input_frame[kStereoChannelCount],
                    float reverb_frame[kStereoChannelCount],
                    float output_frame[kStereoChannelCount], const DelayParams& params) noexcept {
    if (input_frame[0] == 0.0f && input_frame[1] == 0.0f &&
        silent_frame_count_ == max_frame_count_) {  // skip if silent
      return;
    }

    const uint32_t delay_frame_count = static_cast<uint32_t>(params.frame_count);
    const uint32_t read_frame_begin = (write_frame_ >= delay_frame_count)
                                          ? (write_frame_ - delay_frame_count)
                                          : (write_frame_ + max_frame_count_ - delay_frame_count);
    const uint32_t read_frame_end =
        (read_frame_begin > 0) ? (read_frame_begin - 1) : (max_frame_count_ - 1);

    float delay_frame[kStereoChannelCount];
    for (uint32_t channel = 0; channel < kStereoChannelCount; ++channel) {
      delay_frame[channel] = lpf_[channel].Next<FilterType::kLowPass>(
          hpf_[channel].Next<FilterType::kHighPass>(
              std::lerp(
                  Int16ToFloat(delay_samples_[kStereoChannelCount * read_frame_begin + channel]),
                  Int16ToFloat(delay_samples_[kStereoChannelCount * read_frame_end + channel]),
                  params.frame_count - static_cast<float>(delay_frame_count)),
              params.hpf_coeff),
          params.lpf_coeff);
    }

    const float mono_input = 0.5f * (input_frame[0] + input_frame[1]);
    const float ping_pong_frame[kStereoChannelCount] = {
        mono_input + delay_frame[1] * params.feedback,
        delay_frame[0] * params.feedback,
    };

    bool is_silent = true;
    for (uint32_t channel = 0; channel < kStereoChannelCount; ++channel) {
      const int16_t delay_sample =
          FloatToInt16(std::lerp(input_frame[channel] + delay_frame[channel] * params.feedback,
                                 ping_pong_frame[channel], params.ping_pong));
      delay_samples_[kStereoChannelCount * write_frame_ + channel] = delay_sample;
      is_silent &= (delay_sample == 0);

      const float output_sample = delay_frame[channel] * params.mix;
      reverb_frame[channel] += std::min(params.reverb_send, 1.0f) * output_sample;
      output_frame[channel] +=
          ((params.reverb_send <= 1.0f) ? 1.0f : (2.0f - params.reverb_send)) * output_sample;
    }

    if (++write_frame_ == max_frame_count_) {
      write_frame_ = 0;
    }

    silent_frame_count_ = is_silent ? std::min(silent_frame_count_ + 1, max_frame_count_) : 0;
  }

  // Delay samples are stored in 16 bits with 12db headroom to reduce the memory footprint.
  static constexpr float kSampleScale = 8192.0f;  // [-4.0f, 4.0f]

  [[nodiscard]] static float Int16ToFloat(int16_t sample) noexcept {
    return static_cast<float>(sample) / kSampleScale;
  }

  [[nodiscard]] static int16_t FloatToInt16(float sample) noexcept {
    // Truncates towards zero to avoid limit cycles in the feedback loop.
    static constexpr float kInt16Max = static_cast<float>(INT16_MAX);
    return static_cast<int16_t>(std::clamp(sample * kSampleScale, -kInt16Max, kInt16Max));
  }

  std::array<OnePoleFilter, kStereoChannelCount> lpf_ = {};
  std::array<OnePoleFilter, kStereoChannelCount> hpf_ = {};

  int16_t* delay_samples_ = nullptr;  // interleaved
  uint32_t max_frame_count_ = 0;
  uint32_t write_frame_ = 0;
  uint32_t silent_frame_count_ = 0;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_DELAY_FILTER_H_
