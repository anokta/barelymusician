#ifndef BARELYMUSICIAN_DSP_OSC_WAVETABLE_H_
#define BARELYMUSICIAN_DSP_OSC_WAVETABLE_H_

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "core/arena.h"
#include "dsp/sample_generators.h"

namespace barely {

// Band-limited oscillator wavetable of sine, triangle, square and sawtooth shapes. Each shape has
// a mip level per octave, which holds as many harmonics as fit below the nyquist frequency.
class OscWavetable {
 public:
  explicit OscWavetable(Arena& arena) noexcept : samples_(arena.AllocArray<float>(kSampleCount)) {
    if (arena.is_null()) {
      return;
    }
    int32_t offset = 0;
    for (int32_t shape = 0; shape < kShapeCount; ++shape) {
      for (int32_t level = 0; level < kLevelCount; ++level) {
        if (shape == kSine && level > 0) {
          tables_[shape][level] = tables_[shape][0];  // sine has no harmonics to remove
          continue;
        }
        // NOLINTNEXTLINE(bugprone-signed-bitwise)
        const int32_t harmonic_count = (shape == kSine) ? 1 : (kMaxHarmonicCount >> level);
        const int32_t size =
            // NOLINTNEXTLINE(bugprone-signed-bitwise)
            (shape == kSine) ? kMaxTableSize : std::max(kMaxTableSize >> level, kMinTableSize);
        tables_[shape][level] = {.offset = offset, .size = size};
        FillTable(static_cast<Shape>(shape), harmonic_count, &samples_[offset], size);
        offset += size;
      }
    }
    assert(offset == kSampleCount);
  }

  [[nodiscard]] float GenerateSample(float shape, float phase, float increment) const noexcept {
    assert(shape >= 0.0f && shape <= 1.0f && "OscWavetable::GenerateSample");
    assert(phase >= 0.0f && phase <= 1.0f && "OscWavetable::GenerateSample");
    assert(increment >= 0.0f && "OscWavetable::GenerateSample");
    const int32_t level = std::min(
        static_cast<int32_t>(std::bit_width(static_cast<uint32_t>(increment * kLevelScale))),
        kLevelCount - 1);
    const float scaled_shape = shape * static_cast<float>(kShapeCount - 1);
    const int32_t shape_index = static_cast<int32_t>(scaled_shape);
    const float shape_fraction = scaled_shape - static_cast<float>(shape_index);
    const float sample = GenerateTableSample(shape_index, level, phase);
    return (shape_fraction > 0.0f)
               ? sample +
                     shape_fraction * (GenerateTableSample(shape_index + 1, level, phase) - sample)
               : sample;
  }

 private:
  enum Shape : uint8_t { kSine = 0, kTriangle, kSquare, kSawtooth, kShapeCount };

  // Number of mip levels where each level halves the number of harmonics of the previous one.
  static constexpr int32_t kLevelCount = 10;
  static constexpr int32_t kMaxHarmonicCount = 512;
  static constexpr float kLevelScale = 2.0f * static_cast<float>(kMaxHarmonicCount);

  // Keep at least four samples per period of the highest harmonic.
  static constexpr int32_t kMaxTableSize = 4 * kMaxHarmonicCount;
  static constexpr int32_t kMinTableSize = 256;

  static constexpr int32_t kSampleCount = [] {
    int32_t sample_count = kMaxTableSize;  // sine
    for (int32_t level = 0; level < kLevelCount; ++level) {
      // NOLINTNEXTLINE(bugprone-signed-bitwise)
      sample_count += (kShapeCount - 1) * std::max(kMaxTableSize >> level, kMinTableSize);
    }
    return sample_count;
  }();

  struct Table {
    int32_t offset = 0;
    int32_t size = 0;
  };

  [[nodiscard]] float GenerateTableSample(int32_t shape, int32_t level,
                                          float phase) const noexcept {
    const Table& table = tables_[shape][level];
    const float position = phase * static_cast<float>(table.size);
    SamplePosition sample_position = {.index = static_cast<int32_t>(position)};
    sample_position.fraction = position - static_cast<float>(sample_position.index);
    if (sample_position.index >= table.size) {
      sample_position.index -= table.size;  // wrap the phase of one to the start
    }
    return ReadSample(&samples_[table.offset], table.size, sample_position, /*is_looping=*/true);
  }

  // Fills a table with the fourier series of a shape using the chebyshev recurrence of sines.
  static void FillTable(Shape shape, int32_t harmonic_count, float* samples,
                        int32_t size) noexcept {
    // Triangle and square shapes only have odd harmonics.
    const int32_t harmonic_step = (shape == kTriangle || shape == kSquare) ? 2 : 1;
    std::array<double, kMaxHarmonicCount + 1> harmonic_gains = {};
    for (int32_t harmonic = 1; harmonic <= harmonic_count; harmonic += harmonic_step) {
      harmonic_gains[harmonic] = GetHarmonicGain(shape, harmonic);
    }
    for (int32_t i = 0; i < size; ++i) {
      const double angle =
          2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(size);
      const double two_cos = 2.0 * std::cos(static_cast<double>(harmonic_step) * angle);
      double prev_sin = std::sin(static_cast<double>(1 - harmonic_step) * angle);
      double sin = std::sin(angle);
      double sample = 0.0;
      for (int32_t harmonic = 1; harmonic <= harmonic_count; harmonic += harmonic_step) {
        sample += harmonic_gains[harmonic] * sin;
        const double next_sin = two_cos * sin - prev_sin;
        prev_sin = sin;
        sin = next_sin;
      }
      samples[i] = static_cast<float>(sample);
    }
  }

  [[nodiscard]] static double GetHarmonicGain(Shape shape, int32_t harmonic) noexcept {
    const bool is_odd = (harmonic % 2) == 1;
    const double n = static_cast<double>(harmonic);
    switch (shape) {
      case kSine:
        return (harmonic == 1) ? 1.0 : 0.0;
      case kTriangle:
        return is_odd ? ((harmonic % 4 == 1) ? 8.0 : -8.0) /
                            (std::numbers::pi * std::numbers::pi * n * n)
                      : 0.0;
      case kSquare:
        return is_odd ? 4.0 / (std::numbers::pi * n) : 0.0;
      case kSawtooth:
        return (is_odd ? 2.0 : -2.0) / (std::numbers::pi * n);
      default:
        assert(!"Invalid shape");
        return 0.0;
    }
  }

  std::array<std::array<Table, kLevelCount>, kShapeCount> tables_ = {};
  float* samples_ = nullptr;
};

}  // namespace barely

#endif  // BARELYMUSICIAN_DSP_OSC_WAVETABLE_H_
