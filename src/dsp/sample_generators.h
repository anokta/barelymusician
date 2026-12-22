#ifndef BARELYMUSICIAN_DSP_SAMPLE_GENERATORS_H_
#define BARELYMUSICIAN_DSP_SAMPLE_GENERATORS_H_

#include <cassert>
#include <cstdint>

#include "core/rng.h"

namespace barely {

inline constexpr float kOscSkewRange = 0.25f;

struct SamplePosition {
  int32_t index = 0;
  float fraction = 0.0f;

  void Advance(float increment) noexcept {
    assert(increment >= 0.0f && "SamplePosition::Advance");
    fraction += increment;
    const int32_t whole = static_cast<int32_t>(fraction);
    index += whole;
    fraction -= static_cast<float>(whole);
  }
};

template <typename RngType>
[[nodiscard]] float GenerateNoiseSample(RngType& rng) noexcept {
  return (2.0f * static_cast<float>(rng.Generate())) - 1.0f;
}

[[nodiscard]] inline float ReadSample(const float* samples, int32_t sample_count,
                                      SamplePosition position, bool is_looping) noexcept {
  assert((samples != nullptr || sample_count == 0) && "ReadSample");
  assert(position.index >= 0 && "ReadSample");
  if (position.index >= sample_count) {
    return 0.0f;
  }
  const float sample = samples[position.index];
  const float next_sample = (position.index + 1 < sample_count) ? samples[position.index + 1]
                                                                : (is_looping ? samples[0] : 0.0f);
  return sample + position.fraction * (next_sample - sample);
}

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_SAMPLE_GENERATORS_H_
