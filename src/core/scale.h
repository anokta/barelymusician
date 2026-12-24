#ifndef BARELYMUSICIAN_CORE_SCALE_H_
#define BARELYMUSICIAN_CORE_SCALE_H_

#include <barelymusician.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>

namespace barely {

[[nodiscard]] inline float GetPitch(const BarelyScale& scale, int32_t degree) noexcept {
  if (scale.pitches == nullptr || scale.pitch_count <= 0) return 0.0f;
  const int32_t mode = std::clamp(scale.mode, int32_t{0}, scale.pitch_count - 1);
  const int32_t scale_degree = degree + mode;
  const int32_t octave = static_cast<int32_t>(
      std::floor(static_cast<float>(scale_degree) / static_cast<float>(scale.pitch_count)));
  const int32_t index = scale_degree - octave * scale.pitch_count;
  assert(index >= 0 && index < scale.pitch_count);
  return scale.root_pitch + static_cast<float>(octave) + scale.pitches[index] - scale.pitches[mode];
}

}  // namespace barely

#endif  // BARELYMUSICIAN_CORE_SCALE_H_
