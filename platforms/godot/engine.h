#ifndef BARELYMUSICIAN_GODOT_ENGINE_H_
#define BARELYMUSICIAN_GODOT_ENGINE_H_

#include <barelymusician.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "godot_cpp/classes/audio_frame.hpp"
#include "godot_cpp/classes/audio_server.hpp"
#include "godot_cpp/classes/audio_stream.hpp"
#include "godot_cpp/classes/audio_stream_playback.hpp"
#include "godot_cpp/classes/audio_stream_playback_resampled.hpp"
#include "godot_cpp/classes/audio_stream_player.hpp"
#include "godot_cpp/classes/node.hpp"
#include "godot_cpp/classes/object.hpp"
#include "godot_cpp/classes/ref.hpp"
#include "godot_cpp/classes/wrapped.hpp"
#include "godot_cpp/variant/string.hpp"

namespace barely::godot {

#define BARELY_STR(x) #x

#define BARELY_GODOT_ENGINE_CONTROLS(X)             \
  X(Gain, gain, float)                              \
  X(CompMix, comp_mix, float)                       \
  X(CompAttack, comp_attack, float)                 \
  X(CompRelease, comp_release, float)               \
  X(CompThreshold, comp_threshold, float)           \
  X(CompRatio, comp_ratio, float)                   \
  X(DelayMix, delay_mix, float)                     \
  X(DelayTime, delay_time, float)                   \
  X(DelayFeedback, delay_feedback, float)           \
  X(DelayLpfCutoff, delay_lpf_cutoff, float)        \
  X(DelayHpfCutoff, delay_hpf_cutoff, float)        \
  X(DelayPingPong, delay_ping_pong, float)          \
  X(DelayReverbSend, delay_reverb_send, float)      \
  X(ReverbMix, reverb_mix, float)                   \
  X(ReverbDamping, reverb_damping, float)           \
  X(ReverbRoomSize, reverb_room_size, float)        \
  X(ReverbStereoWidth, reverb_stereo_width, float)  \
  X(ReverbFreeze, reverb_freeze, bool)              \
  X(SidechainMix, sidechain_mix, float)             \
  X(SidechainAttack, sidechain_attack, float)       \
  X(SidechainRelease, sidechain_release, float)     \
  X(SidechainThreshold, sidechain_threshold, float) \
  X(SidechainRatio, sidechain_ratio, float)

#define BARELY_DEFINE_GODOT_ENGINE_CONTROL(Name, name, type)                                 \
 private:                                                                                    \
  type name##_ = static_cast<type>(kEngineControlDefaults[BarelyEngineControlType_k##Name]); \
                                                                                             \
 public:                                                                                     \
  void set_##name(type name) {                                                               \
    if (name##_ == name) return;                                                             \
    name##_ = name;                                                                          \
    BarelyEngine_SetControl(engine_, BarelyEngineControlType_k##Name,                        \
                            static_cast<float>(name##_));                                    \
  }                                                                                          \
  type get_##name() const { return name##_; }

#define BARELY_GODOT_CONTROL_DEFAULT(EnumType, Name, Default, ...) static_cast<float>(Default),
inline constexpr std::array kEngineControlDefaults = {
    BARELY_ENGINE_CONTROL_TYPES(EngineControlType, BARELY_GODOT_CONTROL_DEFAULT)};
inline constexpr std::array kInstrumentControlDefaults = {
    BARELY_INSTRUMENT_CONTROL_TYPES(InstrumentControlType, BARELY_GODOT_CONTROL_DEFAULT)};
#undef BARELY_GODOT_CONTROL_DEFAULT

#define BARELY_GODOT_CONTROL_RANGE(EnumType, Name, Default, Min, Max, Label) \
  std::pair{static_cast<float>(Min), static_cast<float>(Max)},
inline constexpr std::array kEngineControlRanges = {
    BARELY_ENGINE_CONTROL_TYPES(EngineControlType, BARELY_GODOT_CONTROL_RANGE)};
inline constexpr std::array kInstrumentControlRanges = {
    BARELY_INSTRUMENT_CONTROL_TYPES(InstrumentControlType, BARELY_GODOT_CONTROL_RANGE)};
#undef BARELY_GODOT_CONTROL_RANGE

inline ::godot::String GetRangeHint(std::pair<float, float> range, const char* options) {
  return ::godot::String::num(range.first) + "," + ::godot::String::num(range.second) + options;
}

class BarelyAudioStreamPlayback : public ::godot::AudioStreamPlaybackResampled {
 public:
  static double get_audio_timestamp();

  BarelyAudioStreamPlayback();
  int32_t _mix_resampled(::godot::AudioFrame* buffer, int32_t frames) override;

  float _get_stream_sampling_rate() const override { return static_cast<float>(sample_rate_); }
  bool _is_playing() const override { return true; }
  void _start([[maybe_unused]] double p_from_pos) override {}

 private:
  GDCLASS(BarelyAudioStreamPlayback, ::godot::AudioStreamPlaybackResampled);
  static void _bind_methods() {}

  static_assert(std::atomic<double>::is_always_lock_free);
  static inline std::atomic<double> timestamp_ = 0.0;

  int64_t frame_ = 0;
  double sample_rate_ = 0.0;
};

class BarelyAudioStream : public ::godot::AudioStream {
 public:
  ::godot::Ref<::godot::AudioStreamPlayback> _instantiate_playback() const override;

 private:
  GDCLASS(BarelyAudioStream, ::godot::AudioStream);
  static void _bind_methods() {}

  static inline ::godot::Ref<BarelyAudioStreamPlayback> playback_ = {};
};

class BarelyEngineNode : public ::godot::Node {
 public:
  void _process(double delta) override;

 private:
  GDCLASS(BarelyEngineNode, ::godot::Node);
  static void _bind_methods() {}
};

class BarelyEngine : public ::godot::Object {
 public:
  static BarelyEngine* get_singleton() { return singleton_; }

  BarelyEngine();
  ~BarelyEngine() override;

  double get_speed() { return speed_; }
  double get_timestamp();
  void set_speed(double speed);

  ::BarelyEngine* get();
  void process(::godot::AudioFrame* buffer, int32_t frames, double timestamp);
  void update();

  double get_lookahead() const { return lookahead_; }
  void set_lookahead(double lookahead) { lookahead_ = lookahead; }

 private:
  GDCLASS(BarelyEngine, ::godot::Object);

  static void _bind_methods();
  static inline BarelyEngine* singleton_ = nullptr;

  ::BarelyEngine* engine_ = nullptr;
  ::godot::AudioStreamPlayer* audio_player_ = nullptr;
  std::vector<std::byte> engine_allocation_;
  std::vector<float> temp_samples_;
  double lookahead_ = 0.02;
  double speed_ = 1.0;
  int32_t sample_rate_ = 0;

  BARELY_GODOT_ENGINE_CONTROLS(BARELY_DEFINE_GODOT_ENGINE_CONTROL);
};

}  // namespace barely::godot

#endif  // BARELYMUSICIAN_GODOT_ENGINE_H_
