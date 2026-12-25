# What the pit board marks on the tractor (Showroom): the hitch's holes on
# a bar beside it, drawn bigger than they are, the one set in blue with a
# line to the hitch; and the rear tire's footprint, orange along its
# outside, longer as the tire is let down.
class_name SetupMarks
extends Control

const BAR := Color(0.2, 0.22, 0.28)
const HOLE := Color(0.62, 0.66, 0.75)
# The bar left of the hitch, its holes this far apart [px].
const BAR_LEFT_PX := 74.0
const HOLE_PITCH_PX := 11.0
const BAR_WIDTH_PX := 18.0
const HOLE_PX := 3.0
const SET_PX := 6.0
const FOOTPRINT_PX := 6.0

# The holes [m above the ground]: none drawn unless `hitch_low_m` > 0.
var hitch_low_m := 0.0
var hitch_top_m := 0.5
var hitch_m := 0.5
var shows_footprint := false
var _showroom: Showroom
var _bar := StyleBoxFlat.new()


func _init(showroom: Showroom) -> void:
	_showroom = showroom
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_bar.bg_color = BAR
	_bar.border_color = GarageArt.LINE
	_bar.set_border_width_all(1)
	_bar.set_corner_radius_all(int(BAR_WIDTH_PX / 2.0))


# How many holes the bar has.
func hole_count() -> int:
	return roundi((hitch_top_m - hitch_low_m) / SetupScreen.HITCH_STEP_M) + 1 if hitch_low_m > 0.0 else 0


# The hole the hitch is in, 0 the lowest.
func hole_set() -> int:
	return clampi(roundi((hitch_m - hitch_low_m) / SetupScreen.HITCH_STEP_M), 0,
			maxi(hole_count() - 1, 0))


func _draw() -> void:
	if shows_footprint:
		var patch := _showroom.tractor.footprint()
		draw_line(_showroom.point_px(patch[0]), _showroom.point_px(patch[1]),
				GarageArt.ORANGE_LIGHT, FOOTPRINT_PX, true)
	if hole_count() > 0:
		_draw_holes()


func _draw_holes() -> void:
	var hitch := _showroom.part_px("hitch_height_m")
	var tall := (hole_count() - 1) * HOLE_PITCH_PX
	var lowest := hitch + Vector2(-BAR_LEFT_PX, tall / 2.0)
	draw_style_box(_bar, Rect2(lowest - Vector2(BAR_WIDTH_PX / 2.0, tall + BAR_WIDTH_PX / 2.0),
			Vector2(BAR_WIDTH_PX, tall + BAR_WIDTH_PX)))
	for i in hole_count():
		draw_circle(lowest - Vector2(0.0, i * HOLE_PITCH_PX), HOLE_PX, HOLE)
	var at := lowest - Vector2(0.0, hole_set() * HOLE_PITCH_PX)
	draw_dashed_line(at, hitch, GarageArt.BLUE_LIGHT, 2.0, 5.0)
	draw_circle(at, SET_PX, GarageArt.BLUE_LIGHT)
	draw_circle(hitch, SET_PX * 0.7, GarageArt.BLUE_LIGHT)
