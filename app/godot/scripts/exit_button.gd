# The exit button: a touch button drawn as an open door with an arrow
# leaving through it, so it reads at a glance and needs no image file.
class_name ExitButton
extends TouchButton

# Of the button's smaller side: the door frame's width and height, and its
# centre from the button's; how far the open door swings out of the frame
# and drops at its free edge; the arrow's shaft (its length, from the
# frame's middle, and thickness) and head (length and width).
const FRAME_SHARE := Vector2(0.32, 0.64)
const FRAME_OFFSET_SHARE := Vector2(-0.14, 0.0)
const DOOR_SWING_SHARE := 0.2
const DOOR_DROP_SHARE := 0.07
const KNOB_SHARE := 0.03
const SHAFT_LENGTH_SHARE := 0.38
const SHAFT_WIDTH_SHARE := 0.07
const HEAD_LENGTH_SHARE := 0.14
const HEAD_WIDTH_SHARE := 0.24
# The frame's outline [px].
const FRAME_WIDTH_PX := 3.0
const ICON_COLOUR := Color(0.95, 0.95, 0.95)
const KNOB_COLOUR := Color(0.15, 0.15, 0.18)


func _draw() -> void:
	if rounded:
		draw_card()
	else:
		draw_key()
	var side := minf(size.x, size.y)
	var colour := icon_colour(ICON_COLOUR)
	var frame_size := FRAME_SHARE * side
	var frame := Rect2(size / 2.0 + FRAME_OFFSET_SHARE * side - frame_size / 2.0, frame_size)
	draw_rect(frame, colour, false, FRAME_WIDTH_PX)
	# The door, hinged on the frame's left, swung open towards the viewer.
	var swing := side * DOOR_SWING_SHARE
	var drop := side * DOOR_DROP_SHARE
	var hinge_top := frame.position
	var hinge_bottom := Vector2(frame.position.x, frame.end.y)
	draw_colored_polygon(PackedVector2Array([
		hinge_top,
		hinge_top + Vector2(swing, drop),
		hinge_bottom + Vector2(swing, drop),
		hinge_bottom,
	]), colour)
	draw_circle(Vector2(frame.position.x + swing * 0.75, frame.get_center().y + drop),
			side * KNOB_SHARE, KNOB_COLOUR)
	# The arrow, from the doorway out to the right.
	var start := frame.get_center()
	var tip_x := start.x + side * (SHAFT_LENGTH_SHARE + HEAD_LENGTH_SHARE)
	var head_x := tip_x - side * HEAD_LENGTH_SHARE
	draw_line(start, Vector2(head_x, start.y), colour, side * SHAFT_WIDTH_SHARE)
	draw_colored_polygon(PackedVector2Array([
		Vector2(tip_x, start.y),
		Vector2(head_x, start.y - side * HEAD_WIDTH_SHARE / 2.0),
		Vector2(head_x, start.y + side * HEAD_WIDTH_SHARE / 2.0),
	]), colour)
