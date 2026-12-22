#include "dsp/osc_wavetable.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>

#include "core/arena.h"
#include "gtest/gtest.h"

namespace barely {
namespace {

constexpr float kLowIncrement = 1e-4f;  // 4.8Hz at 48kHz
constexpr float kHighIncrement = 0.4f;  // 19.2kHz at 48kHz

constexpr float kSineShape = 0.0f;
constexpr float kTriangleShape = 1.0f / 3.0f;
constexpr float kSquareShape = 2.0f / 3.0f;
constexpr float kSawtoothShape = 1.0f;

TEST(OscWavetableTest, Sine) {
  constexpr float kEpsilon = 1e-5f;
  const size_t size = GetAllocSize<OscWavetable>();
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  const OscWavetable osc_wavetable(arena);
  for (int i = 0; i < 16; ++i) {
    const float phase = static_cast<float>(i) / 16.0f;
    EXPECT_NEAR(osc_wavetable.GenerateSample(kSineShape, phase, kLowIncrement),
                std::sin(2.0f * std::numbers::pi_v<float> * phase), kEpsilon);
  }
}

TEST(OscWavetableTest, ShapesAtLowPitch) {
  constexpr float kEpsilon = 1e-2f;
  const size_t size = GetAllocSize<OscWavetable>();
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  const OscWavetable osc_wavetable(arena);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kTriangleShape, 0.25f, kLowIncrement), 1.0f, kEpsilon);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kTriangleShape, 0.75f, kLowIncrement), -1.0f, kEpsilon);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kSquareShape, 0.25f, kLowIncrement), 1.0f, kEpsilon);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kSquareShape, 0.75f, kLowIncrement), -1.0f, kEpsilon);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kSawtoothShape, 0.25f, kLowIncrement), 0.5f, kEpsilon);
  EXPECT_NEAR(osc_wavetable.GenerateSample(kSawtoothShape, 0.75f, kLowIncrement), -0.5f, kEpsilon);
}

TEST(OscWavetableTest, ShapesAtHighPitch) {
  // Only the fundamental remains below the nyquist frequency.
  constexpr float kEpsilon = 1e-4f;
  const size_t size = GetAllocSize<OscWavetable>();
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  const OscWavetable osc_wavetable(arena);
  const float triangle_gain = 8.0f / (std::numbers::pi_v<float> * std::numbers::pi_v<float>);
  const float square_gain = 4.0f / std::numbers::pi_v<float>;
  const float sawtooth_gain = 2.0f / std::numbers::pi_v<float>;
  for (int i = 0; i < 16; ++i) {
    const float phase = static_cast<float>(i) / 16.0f;
    const float sine = std::sin(2.0f * std::numbers::pi_v<float> * phase);
    EXPECT_NEAR(osc_wavetable.GenerateSample(kTriangleShape, phase, kHighIncrement),
                triangle_gain * sine, kEpsilon);
    EXPECT_NEAR(osc_wavetable.GenerateSample(kSquareShape, phase, kHighIncrement),
                square_gain * sine, kEpsilon);
    EXPECT_NEAR(osc_wavetable.GenerateSample(kSawtoothShape, phase, kHighIncrement),
                sawtooth_gain * sine, kEpsilon);
  }
}

TEST(OscWavetableTest, PhaseWrap) {
  const size_t size = GetAllocSize<OscWavetable>();
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  const OscWavetable osc_wavetable(arena);
  for (const float shape : {kSineShape, kTriangleShape, kSquareShape, kSawtoothShape}) {
    EXPECT_FLOAT_EQ(osc_wavetable.GenerateSample(shape, 1.0f, kLowIncrement),
                    osc_wavetable.GenerateSample(shape, 0.0f, kLowIncrement));
  }
}

}  // namespace
}  // namespace barely
