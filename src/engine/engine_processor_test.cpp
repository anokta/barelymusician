#include "engine/engine_processor.h"

#include <barelymusician.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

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
      InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kOscMix, 0.0f});
  engine.ScheduleCmd(
      InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kRelease, 0.0f});

  ToneFilter filters[kStereoChannelCount];
  ToneFilterParams filter_params;
  filter_params.SetCutoff(kSampleRate, 1.0f);
  filter_params.SetResonance(0.5f);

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
      static_cast<void>(envelope.Next(adr, 1.0f));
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
      engine.ScheduleCmd(InstrumentControlCmd{
          kInstrumentIndex,
          BarelyInstrumentControlType_kSidechainSend,
          -1.0f,
      });
    }

    auto& output_samples = samples[has_sidechain_send ? 1 : 0];
    output_samples.fill(0.0f);
    processor.Process(output_samples.data(), kStereoChannelCount, kFrameCount, 0.0);
  }

  for (int i = 0; i < kStereoChannelCount * kFrameCount; ++i) {
    EXPECT_FLOAT_EQ(samples[1][i], samples[0][i]) << "sample=" << i;
  }
}

TEST(EngineProcessorTest, PlayNoteAfterVoiceEnds) {
  constexpr int kFrameCount = 50;
  constexpr float kHeldPitch = 0.0f;

  const auto size = GetAllocSize<EngineState>(EngineConfig(kSampleRate));
  const auto data = std::make_unique<std::byte[]>(size);
  Arena arena(data.get(), size);
  EngineState engine(arena, EngineConfig(kSampleRate));
  EngineProcessor processor(engine);

  const auto schedule_cmd = [&](int frame, Cmd cmd) {
    engine.timestamp = static_cast<double>(frame) / kSampleRate;
    engine.ScheduleCmd(cmd);
  };
  schedule_cmd(0, InstrumentCreateCmd{kInstrumentIndex});
  schedule_cmd(0,
               InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kRelease, 0.0f});
  schedule_cmd(
      0, InstrumentControlCmd{kInstrumentIndex, BarelyInstrumentControlType_kVoiceCount, 2.0f});
  schedule_cmd(0, NoteOnCmd{kInstrumentIndex, kHeldPitch});
  schedule_cmd(0, NoteOnCmd{kInstrumentIndex, 1.0f});
  schedule_cmd(10, NoteOffCmd{kInstrumentIndex, 1.0f});  // ends within a few frames
  schedule_cmd(40, NoteOnCmd{kInstrumentIndex, 2.0f});   // should not steal the held voice

  std::array<float, kStereoChannelCount * kFrameCount> samples;
  processor.Process(samples.data(), kStereoChannelCount, kFrameCount, 0.0);

  EXPECT_EQ(engine.voice_pool.ActiveCount(), 2u);
  bool is_held_voice_on = false;
  uint32_t voice_index = engine.instrument_params[kInstrumentIndex].first_voice_index;
  while (voice_index != kInvalidIndex) {
    const auto& voice = engine.GetVoice(voice_index);
    is_held_voice_on |= (voice.pitch == kHeldPitch && voice.envelope.IsOn());
    voice_index = voice.next_voice_index;
  }
  EXPECT_TRUE(is_held_voice_on);
}

TEST(EngineProcessorTest, PlayNoteWithChorus) {
  constexpr int kFrameCount = 60;
  constexpr int kChorusDelayFrameCount = 6;  // without depth
  const auto process = [](float chorus_mix, uint32_t* output_instrument_count) {
    const auto size = GetAllocSize<EngineState>(EngineConfig(kSampleRate));
    const auto data = std::make_unique<std::byte[]>(size);
    Arena arena(data.get(), size);
    EngineState engine(arena, EngineConfig(kSampleRate));
    EngineProcessor processor(engine);

    const auto schedule_cmd = [&](int frame, Cmd cmd) {
      engine.timestamp = static_cast<double>(frame) / kSampleRate;
      engine.ScheduleCmd(cmd);
    };
    schedule_cmd(0, InstrumentCreateCmd{kInstrumentIndex});
    for (const auto& [type, value] : {
             std::pair{BarelyInstrumentControlType_kRelease, 0.0f},
             std::pair{BarelyInstrumentControlType_kChorusMix, chorus_mix},
             std::pair{BarelyInstrumentControlType_kChorusDepth, 0.0f},
         }) {
      schedule_cmd(0, InstrumentControlCmd{kInstrumentIndex, type, value});
    }
    schedule_cmd(0, NoteOnCmd{kInstrumentIndex, 0.0f});
    schedule_cmd(20, NoteOffCmd{kInstrumentIndex, 0.0f});

    std::array<float, kStereoChannelCount * kFrameCount> samples;
    processor.Process(samples.data(), kStereoChannelCount, kFrameCount, 0.0);

    // Process past the tail of the chorus.
    std::array<float, kStereoChannelCount> next_frame;
    processor.Process(next_frame.data(), kStereoChannelCount, 1,
                      static_cast<double>(kFrameCount) / kSampleRate);
    *output_instrument_count = engine.output_instrument_count;
    return samples;
  };

  uint32_t output_instrument_count = 0;
  const auto dry_samples = process(0.0f, &output_instrument_count);
  const auto wet_samples = process(1.0f, &output_instrument_count);
  EXPECT_EQ(output_instrument_count, 0u);

  for (int frame = 0; frame < kFrameCount; ++frame) {
    for (int channel = 0; channel < kStereoChannelCount; ++channel) {
      const float expected_sample =
          (frame >= kChorusDelayFrameCount)
              ? dry_samples[kStereoChannelCount * (frame - kChorusDelayFrameCount) + channel]
              : 0.0f;
      EXPECT_FLOAT_EQ(wet_samples[kStereoChannelCount * frame + channel], expected_sample) << frame;
    }
  }
}

TEST(EngineProcessorTest, ProcessWithDifferentBlockSizes) {
  constexpr int kFrameCount = 300;
  const auto process = [](int block_frame_count) {
    const auto size = GetAllocSize<EngineState>(EngineConfig(kSampleRate));
    const auto data = std::make_unique<std::byte[]>(size);
    Arena arena(data.get(), size);
    EngineState engine(arena, EngineConfig(kSampleRate));
    EngineProcessor processor(engine);

    const auto schedule_cmd = [&](int frame, Cmd cmd) {
      engine.timestamp = static_cast<double>(frame) / kSampleRate;
      engine.ScheduleCmd(cmd);
    };
    for (const uint32_t instrument_index : {0u, 1u}) {
      schedule_cmd(0, InstrumentCreateCmd{instrument_index});
      for (const auto& [type, value] : {
               std::pair{BarelyInstrumentControlType_kOscMix, 1.0f},
               std::pair{BarelyInstrumentControlType_kRelease, 0.05f},
               std::pair{BarelyInstrumentControlType_kSidechainSend,
                         (instrument_index == 0) ? 1.0f : -1.0f},
           }) {
        schedule_cmd(0, InstrumentControlCmd{instrument_index, type, value});
      }
    }
    schedule_cmd(3, NoteOnCmd{0, 0.0f});
    schedule_cmd(70, NoteOnCmd{1, 0.5f});
    schedule_cmd(71, NoteOnCmd{0, 1.0f});
    for (const auto& [type, value] : {
             std::pair{BarelyInstrumentControlType_kChorusMix, 0.5f},
             std::pair{BarelyInstrumentControlType_kChorusDepth, 1.0f},
             std::pair{BarelyInstrumentControlType_kChorusRate, 0.75f},
         }) {
      schedule_cmd(0, InstrumentControlCmd{1, type, value});
    }
    schedule_cmd(150, NoteOffCmd{0, 0.0f});
    schedule_cmd(160, InstrumentControlCmd{1, BarelyInstrumentControlType_kChorusMix, 0.2f});
    schedule_cmd(151, InstrumentControlCmd{1, BarelyInstrumentControlType_kStereoPan, -0.5f});
    schedule_cmd(190, InstrumentControlCmd{0, BarelyInstrumentControlType_kReverbSend, 2.0f});
    schedule_cmd(199, NoteOffCmd{0, 1.0f});
    schedule_cmd(200, NoteOffCmd{1, 0.5f});
    schedule_cmd(270, NoteOnCmd{0, 0.0f});  // continues the reverb send smoothing

    std::array<float, kStereoChannelCount * kFrameCount> samples;
    for (int frame = 0; frame < kFrameCount; frame += block_frame_count) {
      processor.Process(&samples[kStereoChannelCount * frame], kStereoChannelCount,
                        std::min(block_frame_count, kFrameCount - frame),
                        static_cast<double>(frame) / kSampleRate);
    }
    return samples;
  };

  const auto expected_samples = process(1);
  for (const int block_frame_count : {7, kMaxBlockFrameCount, 100, kFrameCount}) {
    const auto samples = process(block_frame_count);
    for (int i = 0; i < kStereoChannelCount * kFrameCount; ++i) {
      EXPECT_NEAR(samples[i], expected_samples[i], kEpsilon) << block_frame_count << ", " << i;
    }
  }
}

}  // namespace
}  // namespace barely
