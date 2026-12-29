# Between the pit board's "Pull" and the pull: building the scene and
# compiling its shaders (WarmUp) holds the game up for a moment, on a phone
# most, so this shows at once that the tap is heard. It hides the scene
# while that is first drawn, and takes the touches meant for nothing yet.
class_name LoadingScreen
extends MenuPanel

const LOADING_SIZE := Vector2(760.0, 200.0)
const TITLE_SIZE := 40
const LINE_SIZE := 22
const BEHIND := Color(0.06, 0.07, 0.09)

var _line: Label


func _init() -> void:
	panel_size = LOADING_SIZE
	visible = false


func _ready() -> void:
	var behind := ColorRect.new()
	behind.color = BEHIND
	behind.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(behind)
	super()
	behind.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_title("Loading the pull...", TITLE_SIZE)
	_line = add_line(LINE_SIZE, GarageArt.DIM)


# `pull` says which pull is coming, in the game's language.
func show_loading(pull: String) -> void:
	_line.text = pull
	visible = true


# The last screen in the tree hears a touch first. A finger lifted is
# still let through, to let go of the button it is on.
func _input(event: InputEvent) -> void:
	var touch := event as InputEventScreenTouch
	var meant := event is InputEventScreenDrag or (touch != null and touch.pressed)
	if meant and is_visible_in_tree():
		get_viewport().set_input_as_handled()
