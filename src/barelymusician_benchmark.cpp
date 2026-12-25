#include <barelymusician.h>

#include <array>

#include "benchmark/benchmark.h"

namespace barely {
namespace {

using ::benchmark::State;

constexpr int kSampleRate = 48000;
constexpr int kChannelCount = 2;
constexpr int kFrameCount = 1024;

constexpr float kInstrumentControlDefaults[] = {
#define BARELY_FETCH_DEFAULT(EnumType, Name, Default, ...) Default,
    BARELY_INSTRUMENT_CONTROL_TYPES(InstrumentControlType, BARELY_FETCH_DEFAULT)
#undef BARELY_FETCH_DEFAULT
};

void BM_BarelyEngine_AddRemoveInstrument(State& state) {
  Engine engine(kSampleRate);

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.CreateInstrument().Destroy();
  }
}
BENCHMARK(BM_BarelyEngine_AddRemoveInstrument);

void BM_BarelyEngine_AddRemovePerformer(State& state) {
  Engine engine(kSampleRate);

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.CreatePerformer().Destroy();
  }
}
BENCHMARK(BM_BarelyEngine_AddRemovePerformer);

void BM_BarelyEngine_ProcessEmpty(State& state) {
  Engine engine(kSampleRate);

  std::array<float, kChannelCount * kFrameCount> output_samples;

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyEngine_ProcessEmpty);

template <int kUpdateCount>
void BM_BarelyEngine_ProcessInstrumentUpdates(State& state) {
  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  instrument.SetControl(InstrumentControlType::kRelease, 0.0f);
  instrument.SetControl(InstrumentControlType::kOscMix, 0.0f);
  instrument.SetControl(InstrumentControlType::kOscMode, OscMode::kCrossfade);
  instrument.SetControl(InstrumentControlType::kOscShape, 0.0f);

  std::array<float, kChannelCount * kFrameCount> output_samples;

  double timestamp = 0.0;

  constexpr double kTimestampIncrement =
      static_cast<double>(kFrameCount) / static_cast<double>(kSampleRate);

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    state.PauseTiming();
    for (int i = 0; i < kUpdateCount; ++i) {
      engine.Update(timestamp);
      instrument.SetControl(InstrumentControlType::kAttack, 0.001f * static_cast<float>(i));
      const float pitch = static_cast<float>(i) / static_cast<float>(kUpdateCount);
      instrument.SetNoteOn(pitch);
      instrument.SetNoteControl(pitch, NoteControlType::kPitchShift, static_cast<float>(i));
      engine.Update(timestamp + kTimestampIncrement * static_cast<double>(i) /
                                    static_cast<double>(kUpdateCount));
      instrument.SetNoteOff(pitch);
      instrument.SetControl(InstrumentControlType::kAttack, 0.01f * static_cast<float>(i));
    }
    state.ResumeTiming();
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, timestamp);
    timestamp += kTimestampIncrement;
  }
}
BENCHMARK(BM_BarelyEngine_ProcessInstrumentUpdates<1>);
BENCHMARK(BM_BarelyEngine_ProcessInstrumentUpdates<10>);
BENCHMARK(BM_BarelyEngine_ProcessInstrumentUpdates<100>);

template <int kInstrumentCount>
void BM_BarelyEngine_ProcessMultipleInstruments(State& state) {
  Engine engine(kSampleRate);

  for (int i = 0; i < kInstrumentCount; ++i) {
    Instrument instrument = engine.CreateInstrument();
    instrument.SetControl(InstrumentControlType::kOscMode, OscMode::kCrossfade);
    instrument.SetControl(InstrumentControlType::kOscShape, 0.0f);
    const int voice_count =
        static_cast<int>(kInstrumentControlDefaults[BarelyInstrumentControlType_kVoiceCount]);
    for (int voice_index = 0; voice_index < voice_count; ++voice_index) {
      instrument.SetNoteOn(static_cast<float>(i * voice_index) / 12.0f);
    }
  }

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);  // start voices

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyEngine_ProcessMultipleInstruments<5>);
BENCHMARK(BM_BarelyEngine_ProcessMultipleInstruments<20>);
BENCHMARK(BM_BarelyEngine_ProcessMultipleInstruments<50>);
BENCHMARK(BM_BarelyEngine_ProcessMultipleInstruments<100>);

void BM_BarelyEngine_ProcessWithEffects(State& state) {
  Engine engine(kSampleRate);
  engine.SetControl(EngineControlType::kCompThreshold, 0.5f);
  engine.SetControl(EngineControlType::kCompRatio, 0.5f);
  engine.SetControl(EngineControlType::kDelayTime, 0.25f);
  engine.SetControl(EngineControlType::kDelayFeedback, 0.5f);
  engine.SetControl(EngineControlType::kReverbRoomSize, 0.5f);
  engine.SetControl(EngineControlType::kSidechainThreshold, 0.5f);
  engine.SetControl(EngineControlType::kSidechainRatio, 0.5f);

  Instrument kick = engine.CreateInstrument();
  kick.SetControl(InstrumentControlType::kOscMix, 1.0f);
  kick.SetControl(InstrumentControlType::kSidechainSend, 1.0f);
  kick.SetNoteOn(-2.0f);

  Instrument pad = engine.CreateInstrument();
  pad.SetControl(InstrumentControlType::kOscMix, 1.0f);
  pad.SetControl(InstrumentControlType::kDelaySend, 0.5f);
  pad.SetControl(InstrumentControlType::kReverbSend, 0.5f);
  pad.SetControl(InstrumentControlType::kSidechainSend, -1.0f);
  pad.SetNoteOn(0.0f);

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);  // start voices

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyEngine_ProcessWithEffects);

void BM_BarelyInstrument_PlaySingleNoteWithLoopingSample(State& state) {
  constexpr std::array<float, 5> kSamples = {-0.5f, -0.25f, 0.0f, 0.25f, 1.0f};
  const std::array<Slice, 1> kSlices = {Slice(kSamples, kSampleRate, 0.0)};

  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  instrument.SetControl(InstrumentControlType::kOscMix, 0.0f);
  instrument.SetControl(InstrumentControlType::kSliceMode, SliceMode::kLoop);
  instrument.SetSampleData(kSlices);
  instrument.SetControl(InstrumentControlType::kFilterCutoff, 0.5f);
  instrument.SetNoteOn(1.0);

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);  // start voices

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyInstrument_PlaySingleNoteWithLoopingSample);

void BM_BarelyInstrument_PlaySingleNoteWithNoise(State& state) {
  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  instrument.SetControl(InstrumentControlType::kOscMode, OscMode::kCrossfade);
  instrument.SetControl(InstrumentControlType::kOscMix, 1.0f);
  instrument.SetControl(InstrumentControlType::kOscNoiseMix, 1.0f);
  instrument.SetNoteOn(0.0);

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyInstrument_PlaySingleNoteWithNoise);

template <int kVoiceCount, float kOscShape>
void BM_BarelyInstrument_PlayMultipleNotesWithOsc(State& state) {
  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  instrument.SetControl(InstrumentControlType::kOscMode, OscMode::kCrossfade);
  instrument.SetControl(InstrumentControlType::kOscMix, 1.0f);
  instrument.SetControl(InstrumentControlType::kOscShape, kOscShape);
  instrument.SetControl(InstrumentControlType::kFilterCutoff, 0.5f);
  instrument.SetControl(InstrumentControlType::kVoiceCount, kVoiceCount);
  for (int i = 0; i < kVoiceCount; ++i) {
    instrument.SetNoteOn(static_cast<float>(i));
  }

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);  // start voices

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<1, 0.0f>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<1, 1.0f>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<8, 0.0f>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<8, 1.0f>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<16, 0.0f>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithOsc<16, 1.0f>);

template <int kVoiceCount>
void BM_BarelyInstrument_PlayMultipleNotesWithChorus(State& state) {
  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  instrument.SetControl(InstrumentControlType::kOscMode, OscMode::kCrossfade);
  instrument.SetControl(InstrumentControlType::kOscMix, 1.0f);
  instrument.SetControl(InstrumentControlType::kFilterCutoff, 0.5f);
  instrument.SetControl(InstrumentControlType::kChorusMix, 0.5f);
  instrument.SetControl(InstrumentControlType::kVoiceCount, kVoiceCount);
  for (int i = 0; i < kVoiceCount; ++i) {
    instrument.SetNoteOn(static_cast<float>(i));
  }

  std::array<float, kChannelCount * kFrameCount> output_samples;
  engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);  // start voices

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    engine.Process(output_samples.data(), kChannelCount, kFrameCount, 0.0);
  }
}
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithChorus<1>);
BENCHMARK(BM_BarelyInstrument_PlayMultipleNotesWithChorus<16>);

void BM_BarelyInstrument_SetMultipleControls(State& state) {
  Engine engine(kSampleRate);

  Instrument instrument = engine.CreateInstrument();
  int i = 0;

  for (const auto _ : state) {  // NOLINT(clang-analyzer-deadcode.DeadStores)
    state.PauseTiming();
    const auto type = static_cast<InstrumentControlType>(i % BarelyInstrumentControlType_kCount);
    const float value = static_cast<float>(i++);
    state.ResumeTiming();
    instrument.SetControl(type, value);
  }
}
BENCHMARK(BM_BarelyInstrument_SetMultipleControls);

}  // namespace
}  // namespace barely
