using System;
using System.Collections.Generic;
using System.Linq;
using UnityEngine;

namespace Barely {
  /// Oscillator modes.
  public enum OscMode {
    /// Linear crossfade between the slice and the oscillator.
    [InspectorName("Crossfade")] CROSSFADE = 0,
    /// Amplitude modulation applied to the slice by the oscillator.
    [InspectorName("AM")] AM,
    /// Frequency modulation applied to the slice by the oscillator.
    [InspectorName("FM")] FM,
    /// Amplitude modulation applied to the oscillator by the slice.
    [InspectorName("MA")] MA,
    /// Frequency modulation applied to the oscillator by the slice.
    [InspectorName("MF")] MF,
    /// Ring modulation.
    [InspectorName("Ring")] RING,
  }

  /// Slice modes.
  public enum SliceMode {
    /// Sustain.
    [InspectorName("Sustain")] SUSTAIN = 0,
    /// Loop.
    [InspectorName("Loop")] LOOP,
    /// Once.
    [InspectorName("Once")] ONCE,
  }

  /// A representation of a musical instrument that can be played in real-time.
  [ExecuteInEditMode]
  public class Instrument : MonoBehaviour {
    /// Slice.
    [Serializable]
    public class Slice {
      /// Root note pitch.
      public int RootPitch = 0;

      /// Sample.
      public AudioClip Sample = null;

      /// Internal data.
      public float[] Data {
        get {
          if (_data == null || HasChanged) {
            _rootPitch = RootPitch;
            if (Sample != null && Sample.loadState != AudioDataLoadState.Loaded) {
              return null;  // not ready yet.
            }
            _sample = Sample;
            if (_sample == null || _sample.samples == 0) {
              _data = null;
              return _data;
            }
            if (_data == null || _sample.samples != _data.Length) {
              _data = new float[_sample.samples];
            }
            // Write the sample data.
            float[] sampleData = new float[_sample.samples * _sample.channels];
            _sample.GetData(sampleData, 0);
            for (int frame = 0; frame < _sample.samples; ++frame) {
              _data[frame] = 0.0f;
              for (int channel = 0; channel < _sample.channels; ++channel) {
                _data[frame] += sampleData[frame * _sample.channels + channel];
              }
              _data[frame] /= _sample.channels;
            }
          }
          return _data;
        }
      }
      private float[] _data = null;

      /// Denotes whether any changes has occured since the last update.
      public bool HasChanged {
        get { return Sample != _sample || RootPitch != _rootPitch; }
      }

      /// Current root pitch.
      private int _rootPitch = 0;

      /// Current sample.
      private AudioClip _sample = null;
    }

    /// Gain in logarithmic scale.
    [Range(0.0f, 1.0f)]
    public float Gain = 1.0f;

    /// Pitch shift.
    [Range(-2.0f, 2.0f)]
    public float PitchShift = 0.0f;

    /// Stereo pan.
    [Range(-1.0f, 1.0f)]
    public float StereoPan = 0.0f;

    [Header("Spatial")]

    /// Blends between 2D and 3D spatialization.
    [Range(0.0f, 1.0f)]
    public float SpatialBlend = 0.0f;

    /// Distance-based volume rolloff mode.
    public AudioRolloffMode VolumeRolloff = AudioRolloffMode.Logarithmic;

    /// Custom distance-based volume rolloff curve.
    [HideInInspector]
    public AnimationCurve VolumeRolloffCurve = AnimationCurve.Linear(0.0f, 1.0f, 1.0f, 1.0f);

    /// Distance at which volume rolloff begins.
    [Min(0.0f)]
    public float MinDistance = 1.0f;

    /// Distance at which volume rolloff reaches silence.
    [Min(0.0f)]
    public float MaxDistance = 500.0f;

    /// Reduces positional stereo panning as the spread widens.
    [Range(0.0f, 360.0f)]
    public float Spread = 0.0f;

    [Header("Envelope")]

    /// Envelope attack in seconds.
    [Range(0.0f, 8.0f)]
    public float Attack = 0.0f;

    /// Envelope decay in seconds.
    [Range(0.0f, 8.0f)]
    public float Decay = 0.0f;

    /// Envelope sustain.
    [Range(0.0f, 1.0f)]
    public float Sustain = 1.0f;

    /// Envelope release in seconds.
    [Range(0.0f, 8.0f)]
    public float Release = 0.2f;

    [Header("Slice")]

    /// Slice playback mode.
    public SliceMode SliceMode = SliceMode.SUSTAIN;

    /// List of slices.
    public List<Slice> Slices = null;
    private int _sliceCount = 0;

    [Header("Oscillator")]

    /// Oscillator mix.
    [Range(0.0f, 1.0f)]
    public float OscMix = 1.0f;

    /// Oscillator mode.
    public OscMode OscMode = OscMode.CROSSFADE;

    /// Oscillator noise mix.
    [Range(0.0f, 1.0f)]
    public float OscNoiseMix = 0.0f;

    /// Oscillator pitch shift.
    [Range(-2.0f, 2.0f)]
    public float OscPitchShift = 0.0f;

    /// Oscillator shape.
    [Range(0.0f, 1.0f)]
    public float OscShape = 0.0f;

    /// Oscillator skew.
    [Range(-1.0f, 1.0f)]
    public float OscSkew = 0.0f;

    [Header("Bit Crusher")]

    /// Bit crusher depth.
    [Range(0.0f, 1.0f)]
    public float CrushDepth = 0.0f;

    /// Bit crusher rate.
    [Range(0.0f, 1.0f)]
    public float CrushRate = 0.0f;

    [Header("Distortion")]

    /// Distortion mix.
    [Range(0.0f, 1.0f)]
    public float DistortionMix = 0.0f;

    /// Distortion drive.
    [Range(0.0f, 1.0f)]
    public float DistortionDrive = 0.0f;

    [Header("Filter")]

    /// Filter cutoff.
    [Range(0.0f, 1.0f)]
    public float FilterCutoff = 1.0f;

    /// Filter resonance.
    [Range(0.0f, 1.0f)]
    public float FilterResonance = 0.5f;

    /// Filter tone.
    [Range(-1.0f, 1.0f)]
    public float FilterTone = 0.0f;

    /// Filter envelope sweep.
    [Range(-1.0f, 1.0f)]
    public float FilterSweep = 0.0f;

    /// Filter envelope attack in seconds.
    [Range(0.0f, 8.0f)]
    public float FilterAttack = 0.0f;

    /// Filter envelope decay in seconds.
    [Range(0.0f, 8.0f)]
    public float FilterDecay = 0.0f;

    /// Filter envelope sustain.
    [Range(0.0f, 1.0f)]
    public float FilterSustain = 1.0f;

    /// Filter envelope release in seconds.
    [Range(0.0f, 8.0f)]
    public float FilterRelease = 0.2f;

    [Header("Chorus")]

    /// Chorus mix.
    [Range(0.0f, 1.0f)]
    public float ChorusMix = 0.0f;

    /// Chorus depth.
    [Range(0.0f, 1.0f)]
    public float ChorusDepth = 0.5f;

    /// Chorus rate.
    [Range(0.0f, 1.0f)]
    public float ChorusRate = 0.5f;

    [Header("Send Effects")]

    /// Delay send.
    [Range(0.0f, 2.0f)]
    public float DelaySend = 0.0f;

    /// Reverb send.
    [Range(0.0f, 2.0f)]
    public float ReverbSend = 0.0f;

    /// Sidechain send.
    [Range(-1.0f, 1.0f)]
    public float SidechainSend = 0.0f;

    [Header("Polyphony")]

    /// Retrigger.
    public bool Retrigger = false;

    /// Number of voices.
    [Range(1, 32)]
    public int VoiceCount = 16;

    /// Note off callback.
    /// @param pitch Note pitch.
    public delegate void NoteOffCallback(float pitch);
    public event NoteOffCallback OnNoteOff;

    [Serializable]
    public class NoteOffEvent : UnityEngine.Events.UnityEvent<float> {}
    public NoteOffEvent OnNoteOffEvent;

    /// Note on callback.
    /// @param pitch Note pitch.
    public delegate void NoteOnCallback(float pitch);
    public event NoteOnCallback OnNoteOn;

    [Serializable]
    public class NoteOnEvent : UnityEngine.Events.UnityEvent<float> {}
    public NoteOnEvent OnNoteOnEvent;

    /// Set of active note pitches.
    public HashSet<float> Pitches { get; private set; } = new HashSet<float>();

    /// Returns whether a note is on or not.
    /// @param pitch Note pitch
    /// @return True if on, false otherwise.
    public bool IsNoteOn(float pitch) {
      return Pitches.Contains(pitch);
    }

    /// Sets all notes off.
    public void SetAllNotesOff() {
      HashSet<float> pitches = Pitches;
      Pitches = new HashSet<float>();
      foreach (float pitch in pitches) {
        Engine.Internal.Instrument_SetNoteOff(_id, pitch);
        OnNoteOff?.Invoke(pitch);
        OnNoteOffEvent?.Invoke(pitch);
      }
    }

    /// Sets the gain of a note.
    /// @param pitch Note pitch.
    /// @param gain Note gain.
    public void SetNoteGain(float pitch, float gain) {
      Engine.Internal.Instrument_SetNoteControl(_id, pitch, Engine.Internal.NoteControlType.GAIN,
                                                gain);
    }

    /// Sets a note off.
    /// @param pitch Note pitch.
    public void SetNoteOff(float pitch) {
      if (Pitches.Remove(pitch)) {
        Engine.Internal.Instrument_SetNoteOff(_id, pitch);
        OnNoteOff?.Invoke(pitch);
        OnNoteOffEvent?.Invoke(pitch);
      }
    }

    /// Sets the pitch shift of a note.
    /// @param pitch Note pitch.
    /// @param pitchShift Note pitch shift.
    public void SetNotePitchShift(float pitch, float pitchShift) {
      Engine.Internal.Instrument_SetNoteControl(
          _id, pitch, Engine.Internal.NoteControlType.PITCH_SHIFT, pitchShift);
    }

    /// Sets a note on.
    /// @param pitch Note pitch.
    /// @param gain Note gain.
    /// @param pitchShift Note pitch shift.
    public void SetNoteOn(float pitch, float gain = 1.0f, float pitchShift = 0.0f) {
      if (Pitches.Add(pitch)) {
        Engine.Internal.Instrument_SetNoteOn(_id, pitch);
        if (gain != 1.0f) {
          SetNoteGain(pitch, gain);
        }
        if (pitchShift != 0.0f) {
          SetNotePitchShift(pitch, pitchShift);
        }
        OnNoteOn?.Invoke(pitch);
        OnNoteOnEvent?.Invoke(pitch);
      }
    }

    private void OnEnable() {
      Array.Fill(_controls, float.NaN);
      Engine.Internal.Instrument_Create(this, ref _id);
      Update();
    }

    private void OnDisable() {
      Engine.Internal.Instrument_Destroy(ref _id);
      _sliceCount = 0;
    }

    private void Update() {
      UpdateSampleData();
      SetSpatialControls();
      SetControl(Engine.Internal.InstrumentControlType.PITCH_SHIFT, PitchShift);
      SetControl(Engine.Internal.InstrumentControlType.ATTACK, Attack);
      SetControl(Engine.Internal.InstrumentControlType.DECAY, Decay);
      SetControl(Engine.Internal.InstrumentControlType.SUSTAIN, Sustain);
      SetControl(Engine.Internal.InstrumentControlType.RELEASE, Release);
      SetControl(Engine.Internal.InstrumentControlType.SLICE_MODE, (float)SliceMode);
      SetControl(Engine.Internal.InstrumentControlType.OSC_MIX, OscMix);
      SetControl(Engine.Internal.InstrumentControlType.OSC_MODE, (float)OscMode);
      SetControl(Engine.Internal.InstrumentControlType.OSC_NOISE_MIX, OscNoiseMix);
      SetControl(Engine.Internal.InstrumentControlType.OSC_PITCH_SHIFT, OscPitchShift);
      SetControl(Engine.Internal.InstrumentControlType.OSC_SHAPE, OscShape);
      SetControl(Engine.Internal.InstrumentControlType.OSC_SKEW, OscSkew);
      SetControl(Engine.Internal.InstrumentControlType.CRUSH_DEPTH, CrushDepth);
      SetControl(Engine.Internal.InstrumentControlType.CRUSH_RATE, CrushRate);
      SetControl(Engine.Internal.InstrumentControlType.DISTORTION_MIX, DistortionMix);
      SetControl(Engine.Internal.InstrumentControlType.DISTORTION_DRIVE, DistortionDrive);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_CUTOFF, FilterCutoff);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_RESONANCE, FilterResonance);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_TONE, FilterTone);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_SWEEP, FilterSweep);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_ATTACK, FilterAttack);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_DECAY, FilterDecay);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_SUSTAIN, FilterSustain);
      SetControl(Engine.Internal.InstrumentControlType.FILTER_RELEASE, FilterRelease);
      SetControl(Engine.Internal.InstrumentControlType.CHORUS_MIX, ChorusMix);
      SetControl(Engine.Internal.InstrumentControlType.CHORUS_DEPTH, ChorusDepth);
      SetControl(Engine.Internal.InstrumentControlType.CHORUS_RATE, ChorusRate);
      SetControl(Engine.Internal.InstrumentControlType.DELAY_SEND, DelaySend);
      SetControl(Engine.Internal.InstrumentControlType.REVERB_SEND, ReverbSend);
      SetControl(Engine.Internal.InstrumentControlType.SIDECHAIN_SEND, SidechainSend);
      SetControl(Engine.Internal.InstrumentControlType.RETRIGGER, Retrigger ? 1.0f : 0.0f);
      SetControl(Engine.Internal.InstrumentControlType.VOICE_COUNT, (float)VoiceCount);
    }

    private void SetControl(Engine.Internal.InstrumentControlType type, float value) {
      if (_controls[(int)type] != value) {
        Engine.Internal.Instrument_SetControl(_id, type, value);
        _controls[(int)type] = value;
      }
    }

    private void SetSpatialControls() {
      float gain = Gain;
      float stereoPan = StereoPan;
      if (SpatialBlend > 0.0f) {
        float spatialGain = 1.0f;
        float spatialPan = 0.0f;
        if (_listener == null || !_listener.isActiveAndEnabled) {
          _listener = FindAnyObjectByType<AudioListener>();
        }
        if (_listener != null) {
          Vector3 listenerToSource = transform.position - _listener.transform.position;
          float distance = listenerToSource.magnitude;
          if (distance > 0.0f) {
            Vector3 direction = listenerToSource / distance;
            spatialPan =
                (1.0f - Spread / 360.0f) * Vector3.Dot(direction, _listener.transform.right);
            float minDistance = Mathf.Min(MinDistance, MaxDistance);
            float maxDistance = Mathf.Max(minDistance, MaxDistance);
            if (minDistance < maxDistance) {
              switch (VolumeRolloff) {
                case AudioRolloffMode.Logarithmic:
                  spatialGain = (minDistance > 0.0f)
                                    ? Mathf.Clamp01(1.0f - Mathf.Log(distance / minDistance) /
                                                               Mathf.Log(maxDistance / minDistance))
                                    : 0.0f;
                  break;
                case AudioRolloffMode.Custom:
                  spatialGain = VolumeRolloffCurve.Evaluate(
                      Mathf.Clamp01((distance - minDistance) / (maxDistance - minDistance)));
                  break;
                default:  // AudioRolloffMode.Linear
                  spatialGain =
                      Mathf.Clamp01((maxDistance - distance) / (maxDistance - minDistance));
                  break;
              }
            } else if (VolumeRolloff == AudioRolloffMode.Custom) {
              spatialGain = VolumeRolloffCurve.Evaluate((distance >= maxDistance) ? 1.0f : 0.0f);
            } else if (distance >= maxDistance) {
              spatialGain = 0.0f;
            }
          }
        }
        gain = Mathf.Lerp(gain, gain * spatialGain, SpatialBlend);
        stereoPan = Mathf.Lerp(stereoPan, spatialPan, SpatialBlend);
      }
      SetControl(Engine.Internal.InstrumentControlType.GAIN, gain);
      SetControl(Engine.Internal.InstrumentControlType.STEREO_PAN, stereoPan);
    }

    private void UpdateSampleData() {
      if (Slices != null &&
          (Slices.Count != _sliceCount || Slices.Any(slice => slice.HasChanged))) {
        _sliceCount = Slices.Count;
        Engine.Internal.Instrument_SetSampleData(_id, Slices);
      }
    }

    private float[] _controls = new float[(int)Engine.Internal.InstrumentControlType.COUNT];
    private AudioListener _listener = null;
    private UInt32 _id = 0;
  }
}  // namespace Barely
