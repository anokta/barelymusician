#include "godot/instrument.h"

#include <barelymusician.h>

#include <algorithm>
#include <cmath>

#include "godot/engine.h"
#include "godot_cpp/classes/audio_frame.hpp"
#include "godot_cpp/classes/audio_listener2d.hpp"
#include "godot_cpp/classes/audio_listener3d.hpp"
#include "godot_cpp/classes/audio_stream_playback.hpp"
#include "godot_cpp/classes/audio_stream_player3d.hpp"
#include "godot_cpp/classes/audio_stream_wav.hpp"
#include "godot_cpp/classes/viewport.hpp"
#include "godot_cpp/core/class_db.hpp"
#include "godot_cpp/core/object.hpp"

namespace barely::godot {

using ::godot::AudioFrame;
using ::godot::AudioStreamPlayback;
using ::godot::AudioStreamWAV;
using ::godot::Callable;
using ::godot::ClassDB;
using ::godot::D_METHOD;
using ::godot::MethodInfo;
using ::godot::Node;
using ::godot::Object;
using ::godot::PropertyHint;
using ::godot::PropertyInfo;
using ::godot::Ref;
using ::godot::StringName;
using ::godot::TypedArray;
using ::godot::Variant;

namespace {

// Reads interleaved samples into mono samples.
template <typename SampleType>
void ReadSamples(const uint8_t* bytes, int byte_count, int channel_count, float max_sample,
                 std::vector<float>& samples) {
  const auto* pcm_samples = reinterpret_cast<const SampleType*>(bytes);
  const int frame_count = byte_count / (channel_count * static_cast<int>(sizeof(SampleType)));
  const float scale = 1.0f / (static_cast<float>(channel_count) * max_sample);
  samples.resize(frame_count);
  for (int frame = 0; frame < frame_count; ++frame) {
    float sample = 0.0f;
    for (int channel = 0; channel < channel_count; ++channel) {
      sample += static_cast<float>(pcm_samples[frame * channel_count + channel]);
    }
    samples[frame] = scale * sample;
  }
}

}  // namespace

#define BARELY_BIND_GODOT_ENUM_VALUE(EnumType, Name, Value)                \
  ClassDB::bind_integer_constant(get_class_static(), StringName(), #Value, \
                                 Barely##EnumType##_k##Name);
#define BARELY_BIND_GODOT_INSTRUMENT_CONTROL(ClassName, Name, name, ...)                 \
  ClassDB::bind_method(D_METHOD(BARELY_STR(set_##name), #name), &ClassName::set_##name); \
  ClassDB::bind_method(D_METHOD(BARELY_STR(get_##name)), &ClassName::get_##name);

#define BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(VariantType, Name, name, options)           \
  ADD_PROPERTY(                                                                                  \
      PropertyInfo(                                                                              \
          Variant::VariantType, #name, PropertyHint::PROPERTY_HINT_RANGE,                        \
          GetRangeHint(kInstrumentControlRanges[BarelyInstrumentControlType_k##Name], options)), \
      BARELY_STR(set_##name), BARELY_STR(get_##name))

#define BARELY_BIND_GODOT_INSTRUMENT_COMMON(ClassName)                                \
  ClassDB::bind_method(D_METHOD("set_all_notes_off"), &ClassName::set_all_notes_off); \
  ClassDB::bind_method(D_METHOD("set_note_off", "pitch"), &ClassName::set_note_off);  \
  ClassDB::bind_method(D_METHOD("set_note_on", "pitch", "gain", "pitch_shift"),       \
                       &ClassName::set_note_on, DEFVAL(1.0f), DEFVAL(0.0f));          \
  ClassDB::bind_method(D_METHOD("is_note_on", "pitch"), &ClassName::is_note_on);      \
  ClassDB::bind_method(D_METHOD("set_slices", "slices"), &ClassName::set_slices);     \
  ClassDB::bind_method(D_METHOD("get_slices"), &ClassName::get_slices);               \
  ClassDB::bind_method(D_METHOD("_on_slice_changed"), &ClassName::on_slice_changed);  \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Crossfade, OSC_MODE_CROSSFADE);               \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Am, OSC_MODE_AM);                             \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Fm, OSC_MODE_FM);                             \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Ma, OSC_MODE_MA);                             \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Mf, OSC_MODE_MF);                             \
  BARELY_BIND_GODOT_ENUM_VALUE(OscMode, Ring, OSC_MODE_RING);                         \
  BARELY_BIND_GODOT_ENUM_VALUE(SliceMode, Sustain, SLICE_MODE_SUSTAIN);               \
  BARELY_BIND_GODOT_ENUM_VALUE(SliceMode, Once, SLICE_MODE_ONCE);                     \
  BARELY_BIND_GODOT_ENUM_VALUE(SliceMode, Loop, SLICE_MODE_LOOP);                     \
  BARELY_GODOT_INSTRUMENT_CONTROLS(ClassName, BARELY_BIND_GODOT_INSTRUMENT_CONTROL);  \
  ADD_SIGNAL(MethodInfo("note_on", PropertyInfo(Variant::FLOAT, "pitch")));           \
  ADD_SIGNAL(MethodInfo("note_off", PropertyInfo(Variant::FLOAT, "pitch")));          \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, Gain, gain, ",0.01");           \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, PitchShift, pitch_shift, ",0.01");

#define BARELY_BIND_GODOT_INSTRUMENT_GROUPS(ClassName)                                             \
  ADD_GROUP("Envelope", "");                                                                       \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, Attack, attack, ",0.01,suffix:s");           \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, Decay, decay, ",0.01,suffix:s");             \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, Sustain, sustain, ",0.01");                  \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, Release, release, ",0.01,suffix:s");         \
  ADD_GROUP("Slice", "");                                                                          \
  ADD_PROPERTY(PropertyInfo(Variant::INT, "slice_mode", PropertyHint::PROPERTY_HINT_ENUM,          \
                            "Sustain,Loop,Once"),                                                  \
               "set_slice_mode", "get_slice_mode");                                                \
  ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "slices", PropertyHint::PROPERTY_HINT_ARRAY_TYPE,      \
                            "BarelySliceResource"),                                                \
               "set_slices", "get_slices");                                                        \
  ADD_GROUP("Oscillator", "");                                                                     \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, OscMix, osc_mix, ",0.01");                   \
  ADD_PROPERTY(PropertyInfo(Variant::INT, "osc_mode", PropertyHint::PROPERTY_HINT_ENUM,            \
                            "Crossfade,AM,FM,MA,MF,Ring"),                                         \
               "set_osc_mode", "get_osc_mode");                                                    \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, OscNoiseMix, osc_noise_mix, ",0.01");        \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, OscPitchShift, osc_pitch_shift, ",0.01");    \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, OscShape, osc_shape, ",0.01");               \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, OscSkew, osc_skew, ",0.01");                 \
  ADD_GROUP("Bit Crusher", "");                                                                    \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, CrushDepth, crush_depth, ",0.01");           \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, CrushRate, crush_rate, ",0.01");             \
  ADD_GROUP("Distortion", "");                                                                     \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, DistortionMix, distortion_mix, ",0.01");     \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, DistortionDrive, distortion_drive, ",0.01"); \
  ADD_GROUP("Filter", "");                                                                         \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterCutoff, filter_cutoff, ",0.01");       \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterResonance, filter_resonance, ",0.01"); \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterTone, filter_tone, ",0.01");           \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterSweep, filter_sweep, ",0.01");         \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterAttack, filter_attack,                 \
                                               ",0.01,suffix:s");                                  \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterDecay, filter_decay,                   \
                                               ",0.01,suffix:s");                                  \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterSustain, filter_sustain, ",0.01");     \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, FilterRelease, filter_release,               \
                                               ",0.01,suffix:s");                                  \
  ADD_GROUP("Chorus", "");                                                                         \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, ChorusMix, chorus_mix, ",0.01");             \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, ChorusDepth, chorus_depth, ",0.01");         \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, ChorusRate, chorus_rate, ",0.01");           \
  ADD_GROUP("Send Effects", "");                                                                   \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, DelaySend, delay_send, ",0.01");             \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, ReverbSend, reverb_send, ",0.01");           \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, SidechainSend, sidechain_send, ",0.01");     \
  ADD_GROUP("Polyphony", "");                                                                      \
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "retrigger"), "set_retrigger", "get_retrigger");        \
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(INT, VoiceCount, voice_count, "");

BarelyInstrumentState::BarelyInstrumentState(Node& instrument) : instrument_(&instrument) {
  ::BarelyEngine* engine = BarelyEngine::get_singleton()->get();
  instrument_id_ = BarelyEngine_CreateInstrument(engine);
}

BarelyInstrumentState::~BarelyInstrumentState() {
  BarelyInstrument_Destroy(BarelyEngine::get_singleton()->get(), instrument_id_);
  instrument_id_ = 0;
}

void BarelyInstrumentState::on_slice_changed() {
  if (!slice_buffers_.empty()) {
    BarelyInstrument_SetSampleData(BarelyEngine::get_singleton()->get(), instrument_id_, nullptr,
                                   0);
    slice_buffers_.clear();
  }

  if (slices_.is_empty()) {
    return;
  }

  std::vector<BarelySlice> sample_data(slices_.size(), BarelySlice{nullptr, 0, 0, 0.0f});
  slice_buffers_.resize(slices_.size());

  for (int i = 0; i < slices_.size(); ++i) {
    const Ref<BarelySliceResource>& slice = slices_[i];
    if (slice.is_null()) {
      continue;
    }

    Ref<AudioStreamWAV> stream = slice->get_stream();
    if (stream.is_null()) {
      continue;
    }

    const auto& data = stream->get_data();
    const uint8_t* bytes = data.ptr();
    const int byte_count = static_cast<int>(data.size());

    const auto format = stream->get_format();
    const int32_t sample_rate = stream->get_mix_rate();

    auto& samples = slice_buffers_[i];
    const int channel_count = stream->is_stereo() ? 2 : 1;
    if (format == AudioStreamWAV::FORMAT_16_BITS) {
      ReadSamples<int16_t>(bytes, byte_count, channel_count, 32768.0f, samples);
    } else if (format == AudioStreamWAV::FORMAT_8_BITS) {
      ReadSamples<int8_t>(bytes, byte_count, channel_count, 128.0f, samples);  // signed
    } else if (format == AudioStreamWAV::FORMAT_QOA) {
      Ref<AudioStreamPlayback> playback = stream->instantiate_playback();
      if (!playback.is_valid()) {
        continue;
      }
      playback->start(0.0);

      const float length = static_cast<float>(stream->get_length());
      samples.reserve(static_cast<int32_t>(length * static_cast<float>(sample_rate)));

      static constexpr int kQoaFrameCount = 512;
      while (playback->is_playing()) {
        const auto frames = playback->mix_audio(1.0f, kQoaFrameCount);
        if (frames.size() == 0) {
          break;
        }
        for (int frame_index = 0; frame_index < static_cast<int>(frames.size()); ++frame_index) {
          const auto& frame = frames.ptr()[frame_index];
          samples.push_back(0.5f * (frame.x + frame.y));
        }
      }
    } else {
      continue;  // TODO(#181): Support all formats.
    }

    sample_data[i] = {samples.data(), static_cast<int32_t>(samples.size()), sample_rate,
                      slice->get_root_pitch()};
  }

  BarelyInstrument_SetSampleData(BarelyEngine::get_singleton()->get(), instrument_id_,
                                 sample_data.data(), static_cast<int32_t>(sample_data.size()));
}

void BarelyInstrumentState::set_all_notes_off() {
  for (const float pitch : std::exchange(pitches_, {})) {
    BarelyInstrument_SetNoteOff(BarelyEngine::get_singleton()->get(), instrument_id_, pitch);
    instrument_->emit_signal("note_off", pitch);
  }
}

void BarelyInstrumentState::set_note_off(float pitch) {
  if (pitches_.erase(pitch) > 0) {
    BarelyInstrument_SetNoteOff(BarelyEngine::get_singleton()->get(), instrument_id_, pitch);
    instrument_->emit_signal("note_off", pitch);
  }
}

void BarelyInstrumentState::set_note_on(float pitch, float gain, float pitch_shift) {
  if (pitches_.insert(pitch).second) {
    ::BarelyEngine* engine = BarelyEngine::get_singleton()->get();
    BarelyInstrument_SetNoteOn(engine, instrument_id_, pitch);
    if (gain != 1.0f) {
      BarelyInstrument_SetNoteControl(engine, instrument_id_, pitch, BarelyNoteControlType_kGain,
                                      gain);
    }
    if (pitch_shift != 0.0f) {
      BarelyInstrument_SetNoteControl(engine, instrument_id_, pitch,
                                      BarelyNoteControlType_kPitchShift, pitch_shift);
    }
    instrument_->emit_signal("note_on", pitch);
  }
}

void BarelyInstrumentState::set_slices(const TypedArray<Ref<BarelySliceResource>>& slices) {
  for (int i = 0; i < slices_.size(); ++i) {
    Ref<BarelySliceResource> slice = slices_[i];
    if (slice.is_valid()) {
      slice->disconnect("slice_changed", Callable(instrument_, "_on_slice_changed"));
    }
  }
  slices_ = slices;
  for (int i = 0; i < slices_.size(); ++i) {
    Ref<BarelySliceResource> slice = slices_[i];
    if (slice.is_valid()) {
      slice->connect("slice_changed", Callable(instrument_, "_on_slice_changed"),
                     Object::CONNECT_DEFERRED);
    }
  }
  on_slice_changed();
}

BarelyInstrument::BarelyInstrument() : state_(*this) {}

void BarelyInstrument::_bind_methods() {
  BARELY_BIND_GODOT_INSTRUMENT_CONTROL(BarelyInstrument, Gain, gain);
  BARELY_BIND_GODOT_INSTRUMENT_COMMON(BarelyInstrument);
  BARELY_BIND_GODOT_INSTRUMENT_CONTROL(BarelyInstrument, StereoPan, stereo_pan);
  BARELY_ADD_GODOT_INSTRUMENT_CONTROL_PROPERTY(FLOAT, StereoPan, stereo_pan, ",0.01");
  BARELY_BIND_GODOT_INSTRUMENT_GROUPS(BarelyInstrument);
}

BarelyInstrument2D::BarelyInstrument2D() : state_(*this) {
  auto* engine = BarelyEngine::get_singleton()->get();
  BarelyInstrument_SetControl(engine, state_.get_instrument_id(), BarelyInstrumentControlType_kGain,
                              spatial_gain_);
  BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                              BarelyInstrumentControlType_kStereoPan, spatial_pan_);
}

void BarelyInstrument2D::_process([[maybe_unused]] double delta) {
  float spatial_gain = gain_;
  float spatial_pan = 0.0f;

  const auto* listener = get_viewport()->get_audio_listener_2d();
  if (listener != nullptr) {
    const auto offset = get_global_position() - listener->get_global_position();
    const float distance = offset.length();
    if (max_distance_ > 0.0f) {
      const float normalized_distance = std::clamp(distance / max_distance_, 0.0f, 1.0f);
      spatial_gain *= (normalized_distance >= 1.0f)
                          ? 0.0f
                          : std::pow(1.0f - normalized_distance, std::max(attenuation_, 0.0f));

      const float listener_local_x = listener->to_local(get_global_position()).x;
      spatial_pan = (listener_local_x / max_distance_) * panning_strength_;
    } else if (distance > 0.0f) {
      spatial_gain = 0.0f;
    }
  }

  auto* engine = BarelyEngine::get_singleton()->get();
  if (spatial_gain_ != spatial_gain) {
    spatial_gain_ = spatial_gain;
    BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                                BarelyInstrumentControlType_kGain, spatial_gain_);
  }
  if (spatial_pan_ != spatial_pan) {
    spatial_pan_ = spatial_pan;
    BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                                BarelyInstrumentControlType_kStereoPan, spatial_pan_);
  }
}

void BarelyInstrument2D::_bind_methods() {
  ClassDB::bind_method(D_METHOD("set_gain", "gain"), &BarelyInstrument2D::set_gain);
  ClassDB::bind_method(D_METHOD("get_gain"), &BarelyInstrument2D::get_gain);
  BARELY_BIND_GODOT_INSTRUMENT_COMMON(BarelyInstrument2D);
  ClassDB::bind_method(D_METHOD("set_max_distance", "max_distance"),
                       &BarelyInstrument2D::set_max_distance);
  ClassDB::bind_method(D_METHOD("get_max_distance"), &BarelyInstrument2D::get_max_distance);
  ClassDB::bind_method(D_METHOD("set_attenuation", "attenuation"),
                       &BarelyInstrument2D::set_attenuation);
  ClassDB::bind_method(D_METHOD("get_attenuation"), &BarelyInstrument2D::get_attenuation);
  ClassDB::bind_method(D_METHOD("set_panning_strength", "panning_strength"),
                       &BarelyInstrument2D::set_panning_strength);
  ClassDB::bind_method(D_METHOD("get_panning_strength"), &BarelyInstrument2D::get_panning_strength);
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_distance", PropertyHint::PROPERTY_HINT_RANGE,
                            "0,4096,1,or_greater,suffix:px"),
               "set_max_distance", "get_max_distance");
  ADD_PROPERTY(
      PropertyInfo(Variant::FLOAT, "attenuation", PropertyHint::PROPERTY_HINT_RANGE, "0,1000,0.01"),
      "set_attenuation", "get_attenuation");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "panning_strength", PropertyHint::PROPERTY_HINT_RANGE,
                            "0,10,0.01"),
               "set_panning_strength", "get_panning_strength");
  BARELY_BIND_GODOT_INSTRUMENT_GROUPS(BarelyInstrument2D);
}

BarelyInstrument3D::BarelyInstrument3D() : state_(*this) {
  auto* engine = BarelyEngine::get_singleton()->get();
  BarelyInstrument_SetControl(engine, state_.get_instrument_id(), BarelyInstrumentControlType_kGain,
                              spatial_gain_);
  BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                              BarelyInstrumentControlType_kStereoPan, spatial_pan_);
}

void BarelyInstrument3D::_process([[maybe_unused]] double delta) {
  float spatial_gain = gain_;
  float spatial_pan = 0.0f;

  const auto* listener = get_viewport()->get_audio_listener_3d();
  if (listener != nullptr) {
    const auto listener_local_position = listener->to_local(get_global_position());
    const float distance = listener_local_position.length();
    if (max_distance_ > 0.0f && distance > max_distance_) {
      spatial_gain = 0.0f;
    } else if (const float normalized_distance = (unit_size_ > 0.0f) ? distance / unit_size_ : 0.0f;
               normalized_distance > 0.0f) {
      switch (attenuation_model_) {
        case ::godot::AudioStreamPlayer3D::ATTENUATION_INVERSE_DISTANCE:
          spatial_gain *= 1.0f / normalized_distance;
          break;
        case ::godot::AudioStreamPlayer3D::ATTENUATION_INVERSE_SQUARE_DISTANCE:
          spatial_gain *= 1.0f / (normalized_distance * normalized_distance);
          break;
        case ::godot::AudioStreamPlayer3D::ATTENUATION_LOGARITHMIC:
          spatial_gain *= std::pow(10.0f, -std::log(normalized_distance));
          break;
        case ::godot::AudioStreamPlayer3D::ATTENUATION_DISABLED:
        default:
          break;
      }
    }
    const float horizontal_distance =
        std::hypot(listener_local_position.x, listener_local_position.z);
    if (horizontal_distance > 0.0f) {
      spatial_pan = (listener_local_position.x / horizontal_distance) * panning_strength_;
    }
  }

  auto* engine = BarelyEngine::get_singleton()->get();
  if (spatial_gain_ != spatial_gain) {
    spatial_gain_ = spatial_gain;
    BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                                BarelyInstrumentControlType_kGain, spatial_gain_);
  }
  if (spatial_pan_ != spatial_pan) {
    spatial_pan_ = spatial_pan;
    BarelyInstrument_SetControl(engine, state_.get_instrument_id(),
                                BarelyInstrumentControlType_kStereoPan, spatial_pan_);
  }
}

void BarelyInstrument3D::_bind_methods() {
  ClassDB::bind_method(D_METHOD("set_gain", "gain"), &BarelyInstrument3D::set_gain);
  ClassDB::bind_method(D_METHOD("get_gain"), &BarelyInstrument3D::get_gain);
  BARELY_BIND_GODOT_INSTRUMENT_COMMON(BarelyInstrument3D);
  ClassDB::bind_method(D_METHOD("set_attenuation_model", "attenuation_model"),
                       &BarelyInstrument3D::set_attenuation_model);
  ClassDB::bind_method(D_METHOD("get_attenuation_model"),
                       &BarelyInstrument3D::get_attenuation_model);
  ClassDB::bind_method(D_METHOD("set_unit_size", "unit_size"), &BarelyInstrument3D::set_unit_size);
  ClassDB::bind_method(D_METHOD("get_unit_size"), &BarelyInstrument3D::get_unit_size);
  ClassDB::bind_method(D_METHOD("set_max_distance", "max_distance"),
                       &BarelyInstrument3D::set_max_distance);
  ClassDB::bind_method(D_METHOD("get_max_distance"), &BarelyInstrument3D::get_max_distance);
  ClassDB::bind_method(D_METHOD("set_panning_strength", "panning_strength"),
                       &BarelyInstrument3D::set_panning_strength);
  ClassDB::bind_method(D_METHOD("get_panning_strength"), &BarelyInstrument3D::get_panning_strength);
  ADD_PROPERTY(PropertyInfo(Variant::INT, "attenuation_model", PropertyHint::PROPERTY_HINT_ENUM,
                            "Inverse Distance,Inverse Square Distance,Logarithmic,Disabled"),
               "set_attenuation_model", "get_attenuation_model");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "unit_size", PropertyHint::PROPERTY_HINT_RANGE,
                            "0.01,1000,0.01,or_greater,suffix:m"),
               "set_unit_size", "get_unit_size");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_distance", PropertyHint::PROPERTY_HINT_RANGE,
                            "0,4096,0.01,or_greater,suffix:m"),
               "set_max_distance", "get_max_distance");
  ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "panning_strength", PropertyHint::PROPERTY_HINT_RANGE,
                            "0,10,0.01"),
               "set_panning_strength", "get_panning_strength");
  BARELY_BIND_GODOT_INSTRUMENT_GROUPS(BarelyInstrument3D);
}

}  // namespace barely::godot
