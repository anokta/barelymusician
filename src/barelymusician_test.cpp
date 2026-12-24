#include <barelymusician.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

namespace barely {
namespace {

constexpr int kSampleRate = 48000;

TEST(BarelyEngineTest, CreateDestroyEngine) {
  // Failures.
  EXPECT_TRUE(BarelyEngine_Create(nullptr, nullptr, 0) == nullptr);

  // Success.
  const BarelyEngineConfig config = BARELY_ENGINE_CONFIG_DEFAULT(kSampleRate);
  const int32_t allocation_size = BarelyEngineConfig_GetRequiredSize(&config);
  std::vector<std::byte> allocation(allocation_size);
  BarelyEngine* engine = BarelyEngine_Create(&config, allocation.data(), allocation_size);
  EXPECT_TRUE(engine != nullptr);

  BarelyEngine_Destroy(engine);
}

TEST(BarelyEngineTest, CreateDestroyInstrument) {
  const BarelyEngineConfig config = BARELY_ENGINE_CONFIG_DEFAULT(kSampleRate);
  const int32_t allocation_size = BarelyEngineConfig_GetRequiredSize(&config);
  std::vector<std::byte> allocation(allocation_size);
  BarelyEngine* engine = BarelyEngine_Create(&config, allocation.data(), allocation_size);
  EXPECT_TRUE(engine != nullptr);

  const uint32_t instrument_id = BarelyEngine_CreateInstrument(engine);
  EXPECT_NE(instrument_id, 0);

  BarelyInstrument_Destroy(engine, instrument_id);
  BarelyEngine_Destroy(engine);
}

TEST(BarelyEngineTest, CreateDestroyPerformer) {
  const BarelyEngineConfig config = BARELY_ENGINE_CONFIG_DEFAULT(kSampleRate);
  const int32_t allocation_size = BarelyEngineConfig_GetRequiredSize(&config);
  std::vector<std::byte> allocation(allocation_size);
  BarelyEngine* engine = BarelyEngine_Create(&config, allocation.data(), allocation_size);
  EXPECT_TRUE(engine != nullptr);

  const uint32_t performer_id = BarelyEngine_CreatePerformer(engine);
  EXPECT_NE(performer_id, 0);

  BarelyPerformer_Destroy(engine, performer_id);
  BarelyEngine_Destroy(engine);
}

TEST(EngineTest, CreateDestroyEngine) { [[maybe_unused]] const Engine engine(kSampleRate); }

TEST(EngineTest, CreateDestroyInstrument) {
  Engine engine(kSampleRate);
  engine.CreateInstrument().Destroy();
}

TEST(EngineTest, CreateDestroyPerformer) {
  Engine engine(kSampleRate);
  engine.CreatePerformer().Destroy();
}

TEST(EngineTest, CreateTaskAfterPerformerDestroy) {
  Engine engine(kSampleRate);
  Performer performer = engine.CreatePerformer();
  Performer performer_copy = performer;
  performer.Destroy();

  // Validate that the destroyed performer copy does not create a task.
  EXPECT_EQ(static_cast<uint32_t>(performer_copy.CreateTask(0.0, 1.0, 0, nullptr)), 0);
  performer_copy.Destroy();
}

TEST(EngineTest, DestroyTaskAfterPerformerDestroy) {
  Engine engine(kSampleRate);
  Performer performer = engine.CreatePerformer();
  Task task = performer.CreateTask(0.0, 1.0, 0, nullptr);
  performer.Destroy();

  // Validate that the task is destroyed safely after its performer.
  task.Destroy();
  EXPECT_EQ(static_cast<uint32_t>(task), 0);
}

TEST(EngineTest, DestroyTaskCopies) {
  EngineConfig config(kSampleRate);
  config.max_task_count = 2;
  Engine engine(config);
  Performer performer = engine.CreatePerformer();

  Task task = performer.CreateTask(0.0, 1.0, 0, nullptr);
  Task task_copy = task;
  task.Destroy();
  task_copy.Destroy();

  // Validate that the task callback is released only once.
  std::array<int, 2> begin_counts = {0, 0};
  std::vector<Task> tasks;
  tasks.reserve(2);
  for (int i = 0; i < 2; ++i) {
    tasks.push_back(performer.CreateTask(0.0, 1.0, 0, [&, i](TaskEventType type) {
      if (type == TaskEventType::kBegin) {
        ++begin_counts[i];
      }
    }));
  }

  performer.Start();
  engine.Update(0.1);
  EXPECT_EQ(begin_counts[0], 1);
  EXPECT_EQ(begin_counts[1], 1);
}

TEST(EngineTest, SetTaskCallbackAfterTaskDestroy) {
  Engine engine(kSampleRate);
  Performer performer = engine.CreatePerformer();

  Task task = performer.CreateTask(0.0, 1.0, 0, nullptr);
  Task task_copy = task;
  task.Destroy();

  int begin_count = 0;
  int stale_begin_count = 0;
  [[maybe_unused]] const Task new_task = performer.CreateTask(0.0, 1.0, 0, [&](TaskEventType type) {
    if (type == TaskEventType::kBegin) {
      ++begin_count;
    }
  });

  // Validate that the destroyed task copy does not override the new task callback.
  task_copy.SetCallback([&](TaskEventType type) {
    if (type == TaskEventType::kBegin) {
      ++stale_begin_count;
    }
  });

  performer.Start();
  engine.Update(0.1);
  EXPECT_EQ(begin_count, 1);
  EXPECT_EQ(stale_begin_count, 0);
}

TEST(EngineTest, CreateTaskWithoutCallback) {
  Engine engine(kSampleRate);
  Performer performer = engine.CreatePerformer();
  [[maybe_unused]] const Task task = performer.CreateTask(0.0, 1.0, 0, nullptr);

  // Validate that the task without a callback is processed safely.
  performer.Start();
  engine.Update(0.1);
  EXPECT_DOUBLE_EQ(performer.GetPosition(), 0.1);
}

TEST(EngineTest, RecreateTaskInsideCallback) {
  Engine engine(kSampleRate);
  Performer performer = engine.CreatePerformer();

  int begin_count = 0;
  int next_begin_count = 0;
  Task task;
  Task next_task;
  task = performer.CreateTask(0.0, 1.0, 0, [&](TaskEventType type) {
    if (type == TaskEventType::kBegin) {
      // Validate that the task can be destroyed and recreated inside its own callback.
      task.Destroy();
      next_task = performer.CreateTask(0.25, 1.0, 0, [&](TaskEventType type) {
        if (type == TaskEventType::kBegin) {
          ++next_begin_count;
        }
      });
      ++begin_count;
    }
  });

  performer.Start();
  engine.Update(0.5);
  EXPECT_EQ(begin_count, 1);
  EXPECT_EQ(next_begin_count, 1);
}

TEST(EngineTest, GenerateRandom) {
  constexpr int kValueCount = 1000;
  constexpr int kMin = -7;
  constexpr int kMax = 35;

  Engine engine(1);
  for (int i = 0; i < kValueCount; ++i) {
    const int value = engine.GenerateRandom(kMin, kMax);
    EXPECT_GE(value, kMin);
    EXPECT_LT(value, kMax);
  }
}

TEST(EngineTest, ResetSeed) {
  constexpr int kSeed = 1;
  constexpr int kValueCount = 10;

  Engine engine(1);
  engine.ResetSeed(kSeed);

  // Generate some random values.
  std::array<double, kValueCount> values;
  for (int i = 0; i < kValueCount; ++i) {
    values[i] = engine.GenerateRandom();
  }

  // Reset the seed with the same value.
  engine.ResetSeed(kSeed);
  // Validate that the same numbers are generated for the next `kValueCount`.
  for (int i = 0; i < kValueCount; ++i) {
    EXPECT_DOUBLE_EQ(engine.GenerateRandom(), values[i]);
  }
}

}  // namespace
}  // namespace barely
