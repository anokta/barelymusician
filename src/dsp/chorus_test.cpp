#include "dsp/chorus.h"

#include <cstddef>
#include <memory>

#include "core/arena.h"
#include "core/constants.h"
#include "gtest/gtest.h"

namespace barely {
namespace {

// The delay is 6 frames, and the maximum depth is 4 frames at this sample rate.
constexpr float kSampleRate = 1000.0f;
constexpr int kDelayFrameCount = 6;
constexpr int kMaxDepthFrameCount = 4;

constexpr int kFrameCount = 20;

TEST(ChorusTest, Bypass) {
  const size_t size = GetAllocSize<Chorus>(kSampleRate);
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  Chorus chorus(arena, kSampleRate);
  const ChorusParams params = {.mix = 0.0f, .depth = 1.0f, .rate = 5.0f};
  for (int frame = 0; frame < kFrameCount; ++frame) {
    float stereo_frame[kStereoChannelCount] = {static_cast<float>(frame + 1),
                                               -static_cast<float>(frame + 1)};
    chorus.Process(stereo_frame, params);
    EXPECT_FLOAT_EQ(stereo_frame[0], static_cast<float>(frame + 1));
    EXPECT_FLOAT_EQ(stereo_frame[1], -static_cast<float>(frame + 1));
  }
}

TEST(ChorusTest, DelayWithoutDepth) {
  const size_t size = GetAllocSize<Chorus>(kSampleRate);
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  Chorus chorus(arena, kSampleRate);
  const ChorusParams params = {.mix = 1.0f, .depth = 0.0f, .rate = 5.0f};
  for (int frame = 0; frame < kFrameCount; ++frame) {
    float stereo_frame[kStereoChannelCount] = {static_cast<float>(frame + 1),
                                               -static_cast<float>(frame + 1)};
    chorus.Process(stereo_frame, params);
    const float expected =
        (frame >= kDelayFrameCount) ? static_cast<float>(frame + 1 - kDelayFrameCount) : 0.0f;
    EXPECT_FLOAT_EQ(stereo_frame[0], expected) << frame;
    EXPECT_FLOAT_EQ(stereo_frame[1], -expected) << frame;
  }
}

TEST(ChorusTest, OppositeDepths) {
  const size_t size = GetAllocSize<Chorus>(kSampleRate);
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  Chorus chorus(arena, kSampleRate);
  // Hold the lfo at its peak, which delays the left channel the most, and the right channel the
  // least.
  const ChorusParams params = {.mix = 1.0f, .depth = 1.0f, .rate = 0.0f};
  for (int frame = 0; frame < kFrameCount; ++frame) {
    float stereo_frame[kStereoChannelCount] = {(frame == 0) ? 1.0f : 0.0f,
                                               (frame == 0) ? 1.0f : 0.0f};
    chorus.Process(stereo_frame, params);
    EXPECT_FLOAT_EQ(stereo_frame[0],
                    (frame == kDelayFrameCount + kMaxDepthFrameCount) ? 1.0f : 0.0f)
        << frame;
    EXPECT_FLOAT_EQ(stereo_frame[1],
                    (frame == kDelayFrameCount - kMaxDepthFrameCount) ? 1.0f : 0.0f)
        << frame;
  }
}

TEST(ChorusTest, Reset) {
  const size_t size = GetAllocSize<Chorus>(kSampleRate);
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  Chorus chorus(arena, kSampleRate);
  const ChorusParams params = {.mix = 1.0f, .depth = 1.0f, .rate = 5.0f};
  for (int frame = 0; frame < kFrameCount; ++frame) {
    float stereo_frame[kStereoChannelCount] = {1.0f, 1.0f};
    chorus.Process(stereo_frame, params);
  }
  chorus.Reset();
  for (int frame = 0; frame < kFrameCount; ++frame) {
    float stereo_frame[kStereoChannelCount] = {0.0f, 0.0f};
    chorus.Process(stereo_frame, params);
    EXPECT_FLOAT_EQ(stereo_frame[0], 0.0f) << frame;
    EXPECT_FLOAT_EQ(stereo_frame[1], 0.0f) << frame;
  }
}

}  // namespace
}  // namespace barely
