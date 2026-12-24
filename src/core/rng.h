#ifndef BARELYMUSICIAN_CORE_RNG_H_
#define BARELYMUSICIAN_CORE_RNG_H_

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <ctime>
#include <random>

namespace barely {

template <typename EngineType, typename RealType>
class Rng {
 public:
  // NOLINTNEXTLINE(bugprone-random-generator-seed)
  Rng() noexcept : engine_(static_cast<uint32_t>(std::time(nullptr))) {}

  void ResetSeed(int32_t seed) noexcept { engine_.seed(static_cast<uint32_t>(seed)); }

  [[nodiscard]] RealType Generate() noexcept { return distribution_(engine_); }

  [[nodiscard]] uint32_t Generate(uint32_t max) noexcept {
    assert(max > 0);
    return std::min(static_cast<uint32_t>(Generate() * static_cast<RealType>(max)), max - 1);
  }

 private:
  std::uniform_real_distribution<RealType> distribution_;
  EngineType engine_;
};

using AudioRng = Rng<std::minstd_rand, float>;
using MainRng = Rng<std::mt19937_64, double>;

}  // namespace barely

#endif  // BARELYMUSICIAN_CORE_RNG_H_
