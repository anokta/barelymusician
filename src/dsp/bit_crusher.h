#ifndef BARELYMUSICIAN_DSP_BIT_CRUSHER_H_
#define BARELYMUSICIAN_DSP_BIT_CRUSHER_H_

#include <barelymusician.h>

#include <cassert>
#include <cmath>

namespace barely {

// Maximum bit crusher range which is 16 bits.
inline constexpr float kMaxBitCrusherRange = static_cast<float>(1 << 15);

// Bit crusher effect with bit depth and sample rate reduction.
class BitCrusher {
 public:
  [[nodiscard]] float Next(float input, float range, float increment) noexcept {
    assert(range >= 0.0f);
    assert(increment >= 0.0f);
    if (range >= kMaxBitCrusherRange && increment >= 1.0f) {
      output_ = input;
      return input;
    }
    phase_ += increment;
    if (phase_ >= 1.0f) {
      output_ = (range > 0.0f) ? (std::round(input * range) / range) : input;
      phase_ -= 1.0f;
    }
    return output_;
  }

  void Reset() noexcept {
    output_ = 0.0f;
    phase_ = 0.0f;
  }

 private:
  float output_ = 0.0f;
  float phase_ = 0.0f;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_BIT_CRUSHER_H_
