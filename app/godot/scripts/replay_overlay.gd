# Over the replay (PullReplay): "Back" to the result at the top left, and
# beside it "REPLAY" and the pull's distance.
class_name ReplayOverlay
extends Control

signal back_requested

const MARGIN := 24.0
const TITLE_SIZE := 34
const LINE_SIZE := 26
# Where the words start, clear of the way back.
const WORDS_X := BackButton.PANEL_AT.x + BackButton.CARD_SIZE.x + 20.0

var back_button := BackButton.new(BackButton.PANEL_AT)
var _title := Label.new()
var _distance := Label.new()


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	for label: Label in [_title, _distance]:
		label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		label.add_theme_color_override("font_outline_color", Color.BLACK)
		label.add_theme_constant_override("outline_size", 6)
		add_child(label)
	_title.text = "REPLAY"
	_title.add_theme_font_size_override("font_size", TITLE_SIZE)
	_title.add_theme_color_override("font_color", GarageArt.ORANGE)
	_title.position = Vector2(WORDS_X, MARGIN)
	_distance.add_theme_font_size_override("font_size", LINE_SIZE)
	_distance.position = Vector2(WORDS_X, MARGIN + TITLE_SIZE + 12.0)
	back_button.tapped.connect(func() -> void: back_requested.emit())
	add_child(back_button)


# The pull's distance in the frame shown [m].
func show_distance(distance_m: float) -> void:
	_distance.text = EventTexts.metres(distance_m)


func release_buttons() -> void:
	back_button.release()
