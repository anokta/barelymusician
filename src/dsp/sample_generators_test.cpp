#include "dsp/sample_generators.h"

#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

namespace barely {
namespace {

TEST(SampleGeneratorsTest, SamplePositionAdvance) {
  static constexpr int32_t kStartIndex = 60 * 48000;  // one minute at 48kHz
  static constexpr int kStepCount = 1000;
  const float increment = std::pow(2.0f, 1.0f / 12.0f);  // one semitone up

  SamplePosition position = {.index = kStartIndex};
  for (int i = 0; i < kStepCount; ++i) {
    position.Advance(increment);
  }
  EXPECT_NEAR(static_cast<double>(position.index) + position.fraction,
              static_cast<double>(kStartIndex) + kStepCount * static_cast<double>(increment), 1e-2);
}

TEST(SampleGeneratorsTest, ReadSample) {
  static constexpr int32_t kDataLength = 5;
  static constexpr float kData[kDataLength] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};

  for (int32_t i = 0; i < kDataLength; ++i) {
    EXPECT_FLOAT_EQ(ReadSample(kData, kDataLength, {.index = i}, /*is_looping=*/false), kData[i]);
    if (i < kDataLength - 1) {
      EXPECT_FLOAT_EQ(ReadSample(kData, kDataLength, {.index = i, .fraction = 0.5f},
                                 /*is_looping=*/false),
                      0.5f * (kData[i] + kData[i + 1]));
    } else {
      EXPECT_FLOAT_EQ(ReadSample(kData, kDataLength, {.index = i, .fraction = 0.5f},
                                 /*is_looping=*/true),
                      0.5f * (kData[i] + kData[0]));
    }
  }
  EXPECT_FLOAT_EQ(ReadSample(kData, kDataLength, {.index = kDataLength}, /*is_looping=*/false),
                  0.0f);
}

}  // namespace
}  // namespace barely
