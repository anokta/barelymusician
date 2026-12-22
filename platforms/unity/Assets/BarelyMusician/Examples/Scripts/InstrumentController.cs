using UnityEngine;

namespace Barely.Examples {
  /// Instrument keyboard controller.
  public class InstrumentController : MonoBehaviour {
    // Instrument to control.
    public Instrument instrument = null;

    // Maximum octave offset.
    public const int MaxOctaveOffset = 3;

    // Octave offset.
    [Range(-MaxOctaveOffset, MaxOctaveOffset)]
    public int octaveOffset = 0;

    // Note gain.
    [Range(0.0f, 1.0f)]
    public float noteGain = 1.0f;

    // Note gain step.
    private const float _noteGainStep = 0.25f;

    // Ordered keys of one octave.
    private KeyCode[] _octaveKeys =
        new KeyCode[] { KeyCode.A, KeyCode.W, KeyCode.S, KeyCode.E, KeyCode.D,
                        KeyCode.F, KeyCode.T, KeyCode.G, KeyCode.Y, KeyCode.H,
                        KeyCode.U, KeyCode.J, KeyCode.K, KeyCode.O, KeyCode.L };

    /// Returns the corresponding pitch for the given note index in the current octave.
    public float GetPitch(int noteIndex) {
      return (float)octaveOffset + (float)noteIndex / 12.0f;
    }

    private void Update() {
      // Shift octaves.
      if (Input.GetKeyDown(KeyCode.Z)) {
        instrument.SetAllNotesOff();
        octaveOffset = Mathf.Max(octaveOffset - 1, -MaxOctaveOffset);
      } else if (Input.GetKeyDown(KeyCode.X)) {
        instrument.SetAllNotesOff();
        octaveOffset = Mathf.Min(octaveOffset + 1, MaxOctaveOffset);
      }
      // Adjust note gain.
      if (Input.GetKeyDown(KeyCode.C)) {
        noteGain = Mathf.Max(noteGain - _noteGainStep, 0.0f);
      } else if (Input.GetKeyDown(KeyCode.V)) {
        noteGain = Mathf.Min(noteGain + _noteGainStep, 1.0f);
      }
      // Play notes.
      for (int i = 0; i < _octaveKeys.Length; ++i) {
        if (Input.GetKeyDown(_octaveKeys[i])) {
          instrument.SetNoteOn(GetPitch(i), noteGain);
        } else if (Input.GetKeyUp(_octaveKeys[i])) {
          instrument.SetNoteOff(GetPitch(i));
        }
      }
    }
  }
}  // namespace Barely.Examples
