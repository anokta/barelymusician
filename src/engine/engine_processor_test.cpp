#include "engine/engine_processor.h"

#include <barelymusician.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "core/arena.h"
#include "core/constants.h"
#include "dsp/distortion.h"
#include "dsp/envelope.h"
#include "dsp/tone_filter.h"
#include "engine/cmd.h"
#include "engine/engine_state.h"
#include "gtest/gtest.h"

namespace barely {
namespace {

constexpr uint32_t kInstrumentIndex = 1;
constexpr int kSampleRate = 1000;
constexpr int kSampleCount = 4;
constexpr std::array<float, kSampleCount> kSamples = {1.0f, 2.0f, 3.0f, 4.0f};

constexpr float kEpsilon = 1e-5f;

TEST(EngineProcessorTest, PlayNote) {
  constexpr int kFrameCount = 5;
  constexpr float kPitch = 1.0f;
  constexpr std::array<BarelySlice, 1> kSlices = {
      BarelySlice{kSamples.data(), kSampleCount, kSampleRate, kPitch},
  };

  const auto size = GetAllocSize<EngineState>(EngineConfig(kSampleRate));
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  EngineState engine(arena, EngineConfig(kSampleRate));

  const uint32_t slice_index =
      engine.slice_pool.Acquire(kSlices.data(), static_cast<uint32_t>(kSlices.size()));

  EngineProcessor processor(engine);
  engine.ScheduleCmd(InstrumentCreateCmd{kInstrumentIndex});
  engine.ScheduleCmd(SampleDataCmd{kInstrumentIndex, slice_index});

  Envelope envelope;
  Envelope::Adr adr;
  adr.SetRelease(kSampleRate, 0.0f);

  engine.ScheduleCmd(
      InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kRelease, 0.0f});

  ToneFilter filters[kStereoChannelCount];
  ToneFilterParams filter_params;
  filter_params.SetCutoff(kSampleRate, 1.0f);

  std::array<float, kStereoChannelCount * kFrameCount> samples;

  // Control is set to its default value.
  samples.fill(0.0f);
  processor.Process(samples.data(), kStereoChannelCount, kFrameCount, 0.0);
  for (int frame = 0; frame < kFrameCount; ++frame) {
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      EXPECT_FLOAT_EQ(samples[frame * kStereoChannelCount + channel], 0.0f);
    }
  }

  // Set a note on.
  engine.ScheduleCmd(NoteOnCmd{kInstrumentIndex, kPitch});
  envelope.Start();

  samples.fill(0.0f);
  processor.Process(samples.data(), kStereoChannelCount, kFrameCount, 0.0);
  for (int frame = 0; frame < kFrameCount; ++frame) {
    const float envelope_output = envelope.Next(adr, 1.0f);
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      EXPECT_NEAR(
          samples[frame * kStereoChannelCount + channel],
          SoftClip((envelope_output > 0.0f)
                       ? (filters[channel].Next(
                             (frame < kSampleCount) ? (envelope_output * kSamples[frame]) : 0.0f,
                             filter_params))
                       : 0.0f,
                   0.25f),
          kEpsilon);
    }
  }

  // Set the note off.
  engine.ScheduleCmd(NoteOffCmd{kInstrumentIndex, kPitch});
  envelope.Stop(adr, 1.0f);

  samples.fill(0.0f);
  processor.Process(samples.data(), kStereoChannelCount, kFrameCount, 0.0);
  for (int frame = 0; frame < kFrameCount; ++frame) {
    const bool is_envelope_active = envelope.IsActive();
    if (is_envelope_active) {
      envelope.Next(adr, 1.0f);
    }
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      EXPECT_NEAR(
          samples[frame * kStereoChannelCount + channel],
          SoftClip(is_envelope_active ? filters[channel].Next(0.0f, filter_params) : 0.0f, 0.25f),
          kEpsilon);
    }
  }
}

// Tests that a note is processed once in each frame while its sidechain send changes its sign.
TEST(EngineProcessorTest, PlayNoteWithChangingSidechainSend) {
  constexpr int kFrameCount = 200;
  constexpr float kPitch = 0.0f;

  // The sidechain has no gain reduction by default, so the output is the same as without a send.
  std::array<std::array<float, kStereoChannelCount * kFrameCount>, 2> samples;
  for (const bool has_sidechain_send : {false, true}) {
    const auto size = GetAllocSize<EngineState>(EngineConfig(kSampleRate));
    const auto data = std::make_unique<std::byte[]>(size);
    Arena arena(data.get(), size);
    EngineState engine(arena, EngineConfig(kSampleRate));
    EngineProcessor processor(engine);

    engine.ScheduleCmd(InstrumentCreateCmd{kInstrumentIndex});
    engine.ScheduleCmd(
        InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kOscMix, 1.0f});
    if (has_sidechain_send) {
      engine.ScheduleCmd(
          InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kSidechainSend, 1.0f});
    }
    engine.ScheduleCmd(NoteOnCmd{kInstrumentIndex, kPitch});
    if (has_sidechain_send) {
      engine.timestamp = 0.05;
      engine.ScheduleCmd(InstrumentControlCmd{kInstrumentIndex,
                                              BarelyInstrumentControlType_kSidechainSend, -1.0f});
    }

    auto& output_samples = samples[has_sidechain_send ? 1 : 0];
    output_samples.fill(0.0f);
    processor.Process(output_samples.data(), kStereoChannelCount, kFrameCount, 0.0);
  }

  for (int i = 0; i < kStereoChannelCount * kFrameCount; ++i) {
    EXPECT_FLOAT_EQ(samples[1][i], samples[0][i]) << "sample=" << i;
  }
}

}  // namespace
}  // namespace barely
