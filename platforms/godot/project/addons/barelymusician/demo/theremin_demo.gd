extends Control

const PITCH = 0.0

@export var instrument: BarelyInstrument

@export var cursor_color: Color = Color.WHITE
@export var cursor_size: float = 0.05
@export var color_lerp_speed: float = 8.0

var _cursor_alpha = 0.0
var _cursor_position = Vector2.ZERO


func _process(delta):
  var prev_alpha = _cursor_alpha
  var target_alpha = 1.0 if instrument.is_note_on(PITCH) else 0.0
  _cursor_alpha = lerpf(prev_alpha, target_alpha, color_lerp_speed * delta)
  if _cursor_alpha != prev_alpha:
    queue_redraw()


func _draw():
  var color = cursor_color
  color.a = _cursor_alpha
  var cursor_extent = Vector2.ONE * cursor_size * min(size.x, size.y)
  draw_rect(Rect2(_cursor_position - 0.5 * cursor_extent, cursor_extent), color)


func _input(event):
  if event is InputEventKey and event.pressed:
    if event.keycode == KEY_ESCAPE:
      if not OS.has_feature("web"):
        get_tree().quit()
  elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
    if event.pressed:
      _update_controls(event.position)
      instrument.set_note_on(PITCH)
    else:
      instrument.set_note_off(PITCH)
  elif event is InputEventMouseMotion and (event.button_mask & MOUSE_BUTTON_MASK_LEFT) != 0:
    _update_controls(event.position)


func _update_controls(screen_position):
  _cursor_position = get_global_transform_with_canvas().affine_inverse() * screen_position
  instrument.pitch_shift = 2.0 * clampf(_cursor_position.x / size.x, 0.0, 1.0) - 1.0
  instrument.gain = clampf(1.0 - _cursor_position.y / size.y, 0.0, 1.0)
  queue_redraw()
