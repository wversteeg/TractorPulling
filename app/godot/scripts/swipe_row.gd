# Lets a finger swipe a row of things wider than the screen sideways (the
# career screen's class cards): the row follows the finger, glides on when
# it lifts and stops at its ends; a bar underneath shows how far along it
# is. A swipe may start on a TouchButton in the row: it says so
# (swipe_started) for that button to be let go of. It must come after the
# row in the tree, to see a finger land before the row's buttons take it.
class_name SwipeRow
extends Control

signal swipe_started

# How far a finger moves sideways before it is a swipe, not a tap [px].
const SWIPE_FROM_PX := 14.0
# How fast a glide dies out [1/s], and the speed it stops at [px/s].
const GLIDE_DECAY_PER_S := 4.0
const GLIDE_STOP_PX_S := 15.0
# How much of the finger's speed each frame counts [-].
const SPEED_SHARE := 0.4
const BAR_WIDTH_PX := 240.0
const BAR_HEIGHT_PX := 6.0

# How far the row has gone to the left, 0 at its start [px].
var scrolled_px := 0.0:
	set(value):
		scrolled_px = clampf(value, 0.0, _most_px)
		_row.position.x = -scrolled_px
		queue_redraw()
var _row: Control
# How far the row goes: 0 when all of it fits, and no swipe then [px].
var _most_px := 0.0
var _touching := false
var _finger := 0
var _from_px := 0.0
var _swiping := false
var _moved_px := 0.0
var _speed_px_s := 0.0


func _init(row: Control) -> void:
	_row = row
	mouse_filter = Control.MOUSE_FILTER_IGNORE


# The row is `row_px` long, from its first thing's left edge to its last
# one's right, and `view_px` of it fits. Back to its start.
func set_length(row_px: float, view_px: float) -> void:
	_most_px = maxf(row_px - view_px, 0.0)
	_touching = false
	_swiping = false
	_speed_px_s = 0.0
	scrolled_px = 0.0


func _input(event: InputEvent) -> void:
	if not is_visible_in_tree() or _most_px <= 0.0:
		return
	var touch := event as InputEventScreenTouch
	if touch != null:
		# Anywhere across the screen, at the row's height.
		var rect := get_global_rect()
		if touch.pressed and not _touching and touch.position.y >= rect.position.y \
				and touch.position.y < rect.end.y:
			_touching = true
			_finger = touch.index
			_from_px = touch.position.x
			_swiping = false
			_speed_px_s = 0.0
		elif not touch.pressed and _touching and touch.index == _finger:
			_touching = false
		return
	var drag := event as InputEventScreenDrag
	if drag == null or not _touching or drag.index != _finger:
		return
	if not _swiping and absf(drag.position.x - _from_px) >= SWIPE_FROM_PX:
		_swiping = true
		_from_px = drag.position.x
		_moved_px = 0.0
		swipe_started.emit()
	if _swiping:
		var by := _from_px - drag.position.x
		_from_px = drag.position.x
		_moved_px += by
		scrolled_px += by


func _process(delta: float) -> void:
	if delta <= 0.0 or not _swiping:
		return
	if _touching:
		_speed_px_s = lerpf(_speed_px_s, _moved_px / delta, SPEED_SHARE)
		_moved_px = 0.0
		return
	scrolled_px += _speed_px_s * delta
	_speed_px_s *= exp(-GLIDE_DECAY_PER_S * delta)
	if absf(_speed_px_s) < GLIDE_STOP_PX_S or scrolled_px <= 0.0 or scrolled_px >= _most_px:
		_swiping = false


func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT or what == NOTIFICATION_VISIBILITY_CHANGED:
		_touching = false
		_swiping = false


func _draw() -> void:
	if _most_px <= 0.0:
		return
	var at := Vector2((size.x - BAR_WIDTH_PX) / 2.0, size.y - BAR_HEIGHT_PX)
	var shown := BAR_WIDTH_PX * size.x / (size.x + _most_px)
	_draw_bar(at, BAR_WIDTH_PX, GarageArt.LINE)
	_draw_bar(at + Vector2((BAR_WIDTH_PX - shown) * scrolled_px / _most_px, 0.0), shown,
			GarageArt.ORANGE)


func _draw_bar(at: Vector2, width_px: float, colour: Color) -> void:
	var middle := at.y + BAR_HEIGHT_PX / 2.0
	var end := BAR_HEIGHT_PX / 2.0
	draw_line(Vector2(at.x + end, middle), Vector2(at.x + width_px - end, middle), colour,
			BAR_HEIGHT_PX)
	draw_circle(Vector2(at.x + end, middle), end, colour)
	draw_circle(Vector2(at.x + width_px - end, middle), end, colour)
