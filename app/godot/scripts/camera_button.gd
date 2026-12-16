# The camera button: a touch button drawn as a video camera on a tripod (a
# body with two film reels on top and a lens in front, on three legs), so
# it reads at a glance and needs no image file.
class_name CameraButton
extends TouchButton

# Of the button's smaller side: the body's width and height, and its
# centre from the button's; the reels' radius, their centres along the body
# and above its top; the lens's length and its height at the body and at
# its front; the tripod's spread and how far below the body its feet stand.
const BODY_SHARE := Vector2(0.46, 0.26)
const BODY_OFFSET_SHARE := Vector2(-0.07, -0.06)
const CORNER_SHARE := 0.05
const REEL_SHARE := 0.075
const REEL_ALONG_SHARES: Array[float] = [0.24, 0.66]
const REEL_ABOVE_SHARE := 0.05
const LENS_LENGTH_SHARE := 0.15
const LENS_BACK_SHARE := 0.1
const LENS_FRONT_SHARE := 0.2
const TRIPOD_SPREAD_SHARE := 0.2
const TRIPOD_HEIGHT_SHARE := 0.27
# The tripod's legs [px], and the reels' hubs: a share of their radius.
const LEG_WIDTH_PX := 3.0
const HUB_SHARE := 0.35
const ICON_COLOUR := Color(0.95, 0.95, 0.95)
const HUB_COLOUR := Color(0.15, 0.15, 0.18)

var _body := StyleBoxFlat.new()


func _draw() -> void:
	draw_key()
	var side := minf(size.x, size.y)
	var colour := icon_colour(ICON_COLOUR)
	var body_size := BODY_SHARE * side
	var body := Rect2(size / 2.0 + BODY_OFFSET_SHARE * side - body_size / 2.0, body_size)
	# The tripod first, its head under the body's middle.
	var head := Vector2(body.get_center().x, body.end.y)
	var feet_y := body.end.y + side * TRIPOD_HEIGHT_SHARE
	for dx: float in [-TRIPOD_SPREAD_SHARE, 0.0, TRIPOD_SPREAD_SHARE]:
		draw_line(head, Vector2(head.x + dx * side, feet_y), colour, LEG_WIDTH_PX, true)
	for along: float in REEL_ALONG_SHARES:
		var reel := Vector2(body.position.x + along * body.size.x,
				body.position.y - side * REEL_ABOVE_SHARE)
		draw_circle(reel, side * REEL_SHARE, colour)
		draw_circle(reel, side * REEL_SHARE * HUB_SHARE, HUB_COLOUR)
	_body.bg_color = colour
	_body.set_corner_radius_all(int(side * CORNER_SHARE))
	draw_style_box(_body, body)
	# The lens: wider at its front, pointing right.
	var back_x := body.end.x
	var front_x := back_x + side * LENS_LENGTH_SHARE
	var mid_y := body.get_center().y
	draw_colored_polygon(PackedVector2Array([
		Vector2(back_x, mid_y - side * LENS_BACK_SHARE / 2.0),
		Vector2(front_x, mid_y - side * LENS_FRONT_SHARE / 2.0),
		Vector2(front_x, mid_y + side * LENS_FRONT_SHARE / 2.0),
		Vector2(back_x, mid_y + side * LENS_BACK_SHARE / 2.0),
	]), colour)
