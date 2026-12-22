using UnityEngine;

namespace Barely.Examples {
  /// Outlined text that is drawn on top of the screen.
  [ExecuteAlways]
  public class OverlayText : MonoBehaviour {
    /// Text.
    [TextArea(1, 10)]
    public string text = "";

    /// Font size relative to the screen height.
    [Range(0.0f, 1.0f)]
    public float fontSize = 0.035f;

    /// Alignment on the screen.
    public TextAnchor alignment = TextAnchor.MiddleCenter;

    /// Text color.
    public Color color = new(1.0f, 1.0f, 0.7294118f, 1.0f);

    /// Outline color.
    public Color outlineColor = new(1.0f, 0.7019608f, 0.7294118f, 1.0f);

    /// Outline thickness relative to the font size.
    [Range(0.0f, 0.5f)]
    public float outlineThickness = 0.08f;

    // Screen margin relative to the screen height.
    private const float _margin = 0.02f;

    // Minimum and maximum number of outline copies.
    private const int _minOutlineCount = 8;
    private const int _maxOutlineCount = 32;

    // Depth to draw on top of the other examples.
    private const int _depth = -1000;

    private GUIContent _content = new();
    private GUIStyle _style = null;

    private void OnGUI() {
      GUI.depth = _depth;
      if (string.IsNullOrEmpty(text) || Event.current.type != EventType.Repaint) {
        return;
      }
      if (_style == null) {
        _style = new GUIStyle(GUI.skin.label) { richText = false, wordWrap = true };
      }
      _content.text = text;
      _style.alignment = alignment;
      _style.fontSize = Mathf.Max(1, Mathf.RoundToInt(fontSize * Screen.height));

      float margin = _margin * Screen.height;
      var rect = new Rect(margin, margin, Screen.width - 2.0f * margin,
                          Screen.height - 2.0f * margin);
      float thickness = Mathf.Max(1.0f, outlineThickness * _style.fontSize);
      GUI.color = Color.white;
      GUI.contentColor = Color.white;
      GUI.backgroundColor = Color.white;
      if (outlineColor.a > 0.0f && outlineThickness > 0.0f) {
        _style.normal.textColor = outlineColor;
        int outlineCount =
            Mathf.Clamp(Mathf.CeilToInt(Mathf.PI * thickness), _minOutlineCount, _maxOutlineCount);
        for (int i = 0; i < outlineCount; ++i) {
          float angle = 2.0f * Mathf.PI * i / outlineCount;
          var offset = thickness * new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
          Draw(new Rect(rect.position + offset, rect.size));
        }
      }
      _style.normal.textColor = color;
      Draw(rect);
    }

    // Draws the text in the given rectangle without any pointer interaction.
    private void Draw(Rect rect) {
      _style.Draw(rect, _content, /*isHover=*/false, /*isActive=*/false, /*on=*/false,
                  /*hasKeyboardFocus=*/false);
    }
  }
}  // namespace Barely.Examples
