#include "composition/repeater.h"

#include <barelymusician.h>

#include <cassert>
#include <optional>
#include <utility>

namespace barely::examples {

// NOLINTNEXTLINE(bugprone-exception-escape)
Repeater::Repeater(Engine& engine, Instrument instrument) noexcept
    : engine_(engine),
      instrument_(instrument),
      performer_(engine_.CreatePerformer()),
      task_(performer_.CreateTask(0.0, 1.0, 0, [this](TaskEventType type) noexcept {
        if (type == TaskEventType::kBegin) {
          OnBeat();
        }
      })) {
  performer_.SetLooping(true);
  performer_.SetLoopLength(1.0);
}

void Repeater::Clear() noexcept {
  if (IsPlaying()) {
    for (const auto& [pitch_or, length] : pitches_) {
      if (pitch_or.has_value()) {
        instrument_.SetNoteOff(*pitch_or + pitch_offset_);
      }
    }
  }
  pitches_.clear();
  index_ = -1;
  remaining_length_ = 0;
}

// NOLINTNEXTLINE(bugprone-exception-escape)
void Repeater::Pop() noexcept {
  if (pitches_.empty()) {
    return;
  }
  if (index_ == static_cast<int>(pitches_.size()) - 1) {
    if (const auto& pitch_or = pitches_.back().first; pitch_or.has_value()) {
      instrument_.SetNoteOff(*pitch_or + pitch_offset_);
    }
    --index_;
    remaining_length_ = 0;
  }
  pitches_.pop_back();
}

// NOLINTNEXTLINE(bugprone-exception-escape)
void Repeater::Push(std::optional<float> pitch_or, int length) noexcept {
  pitches_.emplace_back(pitch_or, length);
}

// NOLINTNEXTLINE(bugprone-exception-escape)
void Repeater::Start(float pitch_offset) noexcept {
  if (IsPlaying()) {
    return;
  }
  pitch_offset_ = pitch_offset;
  performer_.Start();
}

// NOLINTNEXTLINE(bugprone-exception-escape)
void Repeater::Stop() noexcept {
  performer_.Stop();
  performer_.SetPosition(0.0);
  if (!IsPlaying()) {
    return;
  }
  for (const auto& [pitch_or, length] : pitches_) {
    if (pitch_or.has_value()) {
      instrument_.SetNoteOff(*pitch_or + pitch_offset_);
    }
  }
  index_ = -1;
  remaining_length_ = 0;
}

void Repeater::SetRate(double rate) noexcept {
  const double length = (rate > 0.0) ? 1.0 / rate : 0.0;
  performer_.SetLoopLength(length);
  task_.SetDuration(length);
}

void Repeater::OnBeat() noexcept {
  if (pitches_.empty()) {
    return;
  }
  if (index_ != -1 && pitches_[index_].first.has_value() && remaining_length_ == 1) {
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
    instrument_.SetNoteOff(*pitches_[index_].first + pitch_offset_);
  }
  if (!Update()) {
    return;
  }
  if (!pitches_[index_].first.has_value()) {
    return;
  }
  // NOLINTNEXTLINE(bugprone-unchecked-optional-access)
  const float pitch = *pitches_[index_].first + pitch_offset_;
  instrument_.SetNoteOn(pitch);
  if (note_callback_) {
    note_callback_(pitch);
  }
}

bool Repeater::Update() noexcept {
  if (--remaining_length_ > 0 || pitches_.empty()) {
    return false;
  }
  const int size = static_cast<int>(pitches_.size());
  switch (mode_) {
    case Mode::kForward:
      index_ = (index_ + 1) % size;
      break;
    case Mode::kBackward:
      index_ = (index_ == -1) ? size - 1 : (index_ + size - 1) % size;
      break;
    case Mode::kRandom:
      index_ = engine_.GenerateRandom(0, size);
      break;
    default:
      assert(!"Invalid repeater style");
      return false;
  }
  remaining_length_ = pitches_[index_].second;
  return true;
}

}  // namespace barely::examples
