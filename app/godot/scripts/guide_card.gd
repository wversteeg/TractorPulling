# The guide's card (Guide's step) over any screen: a title, a few lines,
# "Got it" and "Skip guide", with an orange frame round the control the
# step is about and the card beside it, never over it. The rest of the
# screen keeps working; only a touch on the card itself stays with it. A
# hint, while the tractor drives, is one line without buttons, under the
# HUD's.
class_name GuideCard
extends Control

signal next_tapped
signal skip_tapped

const CARD_WIDTH := 460.0
const PADDING := 20.0
const TITLE_SIZE := 24
const TEXT_SIZE := 19
const BUTTON_FONT_SIZE := 21
const NEXT_SIZE := Vector2(170.0, 60.0)
const SKIP_SIZE := Vector2(160.0, 60.0)
const LINE_GAP := 10.0
# Between the card and the control it is about, and the screen's edges.
const TARGET_GAP := 22.0
const EDGE := 16.0
const FRAME_GROW := 6.0
const FRAME_WIDTH := 4
const FRAME_CORNER := 14
# How fast the frame pulses [rad/s], and how faint it gets.
const PULSE_RAD_S := 4.0
const PULSE_FAINTEST := 0.45
const HINT_TOP := 262.0
# Small enough that the longest stays clear of the gear readout.
const HINT_SIZE := 22
const HINT_PADDING := Vector2(18.0, 8.0)

# A hint ends left of this, clear of the gear readout (which the pro layout
# has nearer the middle), on the screen [px].
var hint_end_x := INF
var next_button := TouchButton.new()
var skip_button := TouchButton.new()
var _card := Panel.new()
var _title := Label.new()
var _text := Label.new()
var _hint := Label.new()
var _frame := Panel.new()
var _step_id := ""
var _time_s := 0.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_frame.add_theme_stylebox_override("panel", _box(Color.TRANSPARENT, GarageArt.ORANGE_LIGHT,
			FRAME_WIDTH, FRAME_CORNER))
	_frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_frame)
	_hint.add_theme_stylebox_override("normal", _hint_box())
	_hint.add_theme_font_size_override("font_size", HINT_SIZE)
	_hint.add_theme_color_override("font_color", GarageArt.ORANGE_LIGHT)
	_hint.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_hint)
	var style := _box(Color(GarageArt.PANEL, 0.98), GarageArt.ORANGE, 2, MenuPanel.CORNER)
	style.shadow_size = MenuPanel.SHADOW_SIZE
	style.shadow_color = MenuPanel.SHADOW
	_card.add_theme_stylebox_override("panel", style)
	_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_card)
	for label: Label in [_title, _text]:
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_card.add_child(label)
	_title.add_theme_font_size_override("font_size", TITLE_SIZE)
	_title.add_theme_color_override("font_color", GarageArt.ORANGE_LIGHT)
	_text.add_theme_font_size_override("font_size", TEXT_SIZE)
	_text.add_theme_color_override("font_color", GarageArt.TEXT)
	next_button.text = "Got it"
	next_button.primary = true
	skip_button.text = "Skip guide"
	for button: TouchButton in [next_button, skip_button]:
		button.rounded = true
		button.fires_on_release = true
		button.font_size = BUTTON_FONT_SIZE
		_card.add_child(button)
	next_button.tapped.connect(func() -> void: next_tapped.emit())
	skip_button.tapped.connect(func() -> void: skip_tapped.emit())
	show_step({}, {}, Rect2())


# `step` is Guide.step()'s, {} for nothing; `words` fill in its text's
# {names}; `target` the control it is about on the screen, an empty rect
# for none.
func show_step(step: Dictionary, words: Dictionary, target: Rect2) -> void:
	var id := String(step.get("id", ""))
	if id != _step_id:
		_step_id = id
		_time_s = 0.0
		next_button.release()
		skip_button.release()
	visible = not step.is_empty()
	if step.is_empty():
		return
	var text := Texts.t(String(step["text"])).format(words)
	var hint: bool = step.get("hint", false)
	_card.visible = not hint
	_hint.visible = hint
	_frame.visible = target.has_area()
	if _frame.visible:
		var frame := target.grow(FRAME_GROW)
		_frame.position = frame.position
		_frame.size = frame.size
	if hint:
		_hint.text = text
		_hint.size = _hint.get_minimum_size()
		_hint.position = Vector2(maxf(minf((size.x - _hint.size.x) / 2.0,
				hint_end_x - global_position.x - TARGET_GAP - _hint.size.x), 0.0), HINT_TOP)
		return
	next_button.text = String(step.get("yes", "Got it"))
	skip_button.text = String(step.get("no", "Skip guide"))
	_title.text = String(step["title"])
	_text.text = text
	_lay_out()
	_card.position = place(_card.size, target, size)


# A card asks for the player's attention: the run waits for it.
func shows_card() -> bool:
	return visible and _card.visible


# What it shows now, for tests: the step's id, "" for none.
func step_shown() -> String:
	return _step_id if visible else ""


func card_rect() -> Rect2:
	return _card.get_global_rect()


func hint_rect() -> Rect2:
	return _hint.get_global_rect()


# Where a card of `card` goes on a `screen`, both sizes: beside `target`
# where it fits, on the side with the most room, and always on the screen;
# in the lower middle without one.
static func place(card: Vector2, target: Rect2, screen: Vector2) -> Vector2:
	if not target.has_area():
		return Vector2((screen.x - card.x) / 2.0, screen.y - card.y - 2.0 * EDGE)
	var middle := target.get_center() - card / 2.0
	var spots: Array[Array] = [
		[target.position.y - card.y, Vector2(middle.x, target.position.y - TARGET_GAP - card.y)],
		[screen.y - target.end.y - card.y, Vector2(middle.x, target.end.y + TARGET_GAP)],
		[target.position.x - card.x, Vector2(target.position.x - TARGET_GAP - card.x, middle.y)],
		[screen.x - target.end.x - card.x, Vector2(target.end.x + TARGET_GAP, middle.y)],
	]
	spots.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
	var at: Vector2 = spots[0][1]
	return at.clamp(Vector2(EDGE, EDGE), screen - card - Vector2(EDGE, EDGE))


func _process(delta: float) -> void:
	if not visible:
		return
	_time_s += delta
	_frame.modulate.a = lerpf(PULSE_FAINTEST, 1.0, 0.5 + 0.5 * cos(_time_s * PULSE_RAD_S))


# A touch on the card goes no further: not to a button or slider under it.
# (The card's own buttons have had it by now: children come first.)
func _input(event: InputEvent) -> void:
	var touch := event as InputEventScreenTouch
	if touch != null and touch.pressed and shows_card() \
			and card_rect().has_point(touch.position):
		get_viewport().set_input_as_handled()


# The card as tall as its words need.
func _lay_out() -> void:
	var width := CARD_WIDTH - 2.0 * PADDING
	var y := PADDING
	for label: Label in [_title, _text]:
		label.position = Vector2(PADDING, y)
		label.size = Vector2(width, 0.0)
		label.size.y = label.get_line_count() * label.get_line_height()
		y += label.size.y + LINE_GAP
	y += LINE_GAP
	next_button.size = NEXT_SIZE
	next_button.position = Vector2(CARD_WIDTH - PADDING - NEXT_SIZE.x, y)
	skip_button.size = SKIP_SIZE
	skip_button.position = Vector2(PADDING, y)
	_card.size = Vector2(CARD_WIDTH, y + NEXT_SIZE.y + PADDING)


func _box(fill: Color, rim: Color, width: int, corner: int) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = fill
	box.border_color = rim
	box.set_border_width_all(width)
	box.set_corner_radius_all(corner)
	return box


func _hint_box() -> StyleBoxFlat:
	var box := _box(Color(GarageArt.PANEL, 0.85), GarageArt.ORANGE, 1, FRAME_CORNER)
	box.content_margin_left = HINT_PADDING.x
	box.content_margin_right = HINT_PADDING.x
	box.content_margin_top = HINT_PADDING.y
	box.content_margin_bottom = HINT_PADDING.y
	return box
