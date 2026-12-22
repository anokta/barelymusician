extends Control

@export var instrument: BarelyInstrument
@export var metronome: BarelyPerformer
@export var label: Label

@export var lookahead: float = 0.2
@export_range(30.0, 960.0, 1) var bpm: float = 120.0
@export_range(1.0, 16.0, 1) var beat_count: float = 4

var _beat = 0
var _pitch = 0.0


func _ready() -> void:
  BarelyEngine.lookahead = lookahead

  var metronome_task = metronome.tasks[0]
  metronome_task.connect("task_begin", Callable(self, "_on_task_begin"))
  metronome_task.connect("task_end", Callable(self, "_on_task_end"))
  metronome.start()


func _process(_delta):
  BarelyEngine.speed = bpm / 60.0


func _input(event):
  if event is InputEventKey and event.pressed:
    if event.keycode == KEY_ESCAPE:
      if not OS.has_feature("web"):
        get_tree().quit()
      return
    if event.keycode == KEY_SPACE:
      _toggle()
    elif event.keycode == KEY_BACKSPACE:
      _stop()
  elif event is InputEventScreenTouch and event.pressed:
    _toggle()


func _toggle():
  if metronome.is_playing():
    metronome.stop()
    print("Metronome paused")
  else:
    metronome.start()
    print("Metronome started")


func _stop():
  metronome.stop()
  metronome.position = 0.0
  instrument.set_all_notes_off()
  _beat = 0
  label.text = "0.0"
  print("Metronome stopped")


func _on_task_begin():
  var bar = int(_beat / beat_count)
  var beat = _beat % int(beat_count)
  _pitch = 1.0 if beat == 0 else 0.0
  instrument.set_note_on(_pitch)
  label.text = "%d.%d" % [bar + 1, beat + 1]
  _beat += 1


func _on_task_end():
  instrument.set_note_off(_pitch)
