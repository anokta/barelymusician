using System.Collections.Generic;
using UnityEngine;

namespace Barely.Examples {
  public class InstrumentDemo : MonoBehaviour {
    public InstrumentController controller = null;
    public Texture2D pixel = null;
    public Color color = Color.white;

    public bool enableModeSwitch = false;
    [Range(0.0f, 1.0f)]
    public float oscShape = 0.0f;
    public OscMode oscMode = OscMode.CROSSFADE;
    public SliceMode sliceMode = SliceMode.LOOP;

    private const int N = 4;
    private Dictionary<float, Vector2> _activeNotes = null;
    private float[,] _alphas = null;
    private float[,] _targetAlphas = null;

    // Pitch of the note that is played by the pointer.
    private float? _pointerPitch = null;

    private void Awake() {
      if (enableModeSwitch) {
        controller.instrument.OscMix = 1.0f;
        controller.instrument.OscMode = oscMode;
        controller.instrument.OscShape = oscShape;
        controller.instrument.SliceMode = sliceMode;
      }
    }

    private void OnEnable() {
      _activeNotes = new Dictionary<float, Vector2>();
      _alphas = new float[N, N];
      _targetAlphas = new float[N, N];
      controller.instrument.OnNoteOff += OnNoteOff;
      controller.instrument.OnNoteOn += OnNoteOn;
    }

    private void OnDisable() {
      _alphas = null;
      _targetAlphas = null;
      controller.instrument.OnNoteOff -= OnNoteOff;
      controller.instrument.OnNoteOn -= OnNoteOn;
    }

    private void OnGUI() {
      GUI.depth = -100;
      for (int x = 0; x < N; ++x) {
        for (int y = 0; y < N; ++y) {
          _alphas[x, y] = Mathf.Lerp(_alphas[x, y], _targetAlphas[x, y], 8.0f * Time.deltaTime);
          color.a = _alphas[x, y];
          GUI.color = color;
          GUI.DrawTexture(new Rect(x * Screen.width / N, y * Screen.height / N, Screen.width / N,
                                   Screen.height / N),
                          pixel);
        }
      }
    }

    private void Update() {
      UpdatePointer();
      if (!enableModeSwitch) {
        return;
      }
      if (Input.GetKeyDown(KeyCode.Alpha1) || Input.GetKeyDown(KeyCode.Keypad1)) {
        controller.instrument.OscMix = 1.0f;
        controller.instrument.OscMode = oscMode;
        controller.instrument.OscShape = oscShape;
      } else if (Input.GetKeyDown(KeyCode.Alpha2) || Input.GetKeyDown(KeyCode.Keypad2)) {
        controller.instrument.OscMix = 0.0f;
        controller.instrument.OscMode = oscMode;
        controller.instrument.SliceMode = sliceMode;
      } else if (Input.GetKeyDown(KeyCode.Alpha3) || Input.GetKeyDown(KeyCode.Keypad3)) {
        controller.instrument.OscMix = 0.5f;
        controller.instrument.OscMode = oscMode;
        controller.instrument.OscShape = oscShape;
        controller.instrument.SliceMode = sliceMode;
      }
    }

    // Plays the note of the grid cell under the pointer.
    private void UpdatePointer() {
      float? pitch = null;
      if (Input.GetMouseButton(0)) {
        int x = Mathf.FloorToInt(N * Input.mousePosition.x / Screen.width);
        int y = Mathf.FloorToInt(N * Input.mousePosition.y / Screen.height);
        if (x >= 0 && x < N && y >= 0 && y < N) {
          pitch = controller.GetPitch(N * y + x);
        }
      }
      if (pitch == _pointerPitch) {
        return;
      }
      if (_pointerPitch.HasValue) {
        controller.instrument.SetNoteOff(_pointerPitch.Value);
      }
      if (pitch.HasValue) {
        controller.instrument.SetNoteOn(pitch.Value, controller.noteGain);
      }
      _pointerPitch = pitch;
    }

    private void OnNoteOff(float pitch) {
      Vector2 value = Vector2.zero;
      if (_activeNotes.TryGetValue(pitch, out value)) {
        _targetAlphas[(int)value.x, (int)value.y] = 0.0f;
        _activeNotes.Remove(pitch);
      }
    }

    private void OnNoteOn(float pitch) {
      int i = Mathf.RoundToInt(12.0f * (pitch - controller.octaveOffset));
      if (i < 0 || i >= N * N || _activeNotes.ContainsKey(pitch)) {
        return;
      }
      int y = i / N;
      int x = i - N * y;
      _targetAlphas[x, N - 1 - y] = 1.0f;
      _activeNotes.Add(pitch, new Vector2(x, N - 1 - y));
    }
  }
}  // namespace Barely.Examples
