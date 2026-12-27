# The shop's button: a touch button drawn as a shopping bag with its
# handle, so it reads the same in every language and needs no image file.
class_name ShopButton
extends TouchButton

# Of the button's smaller side: the bag's width at its top and bottom and
# its height, how far its middle is below the button's; the handle's radius
# and thickness.
const TOP_SHARE := 0.42
const BOTTOM_SHARE := 0.54
const HEIGHT_SHARE := 0.42
const DROP_SHARE := 0.1
const HANDLE_SHARE := 0.13
const HANDLE_WIDTH_SHARE := 0.055
const HANDLE_POINTS := 16
const BAG_COLOUR := Color(0.95, 0.95, 0.95)


func _draw() -> void:
	if rounded:
		draw_card()
	else:
		draw_key()
	var side := minf(size.x, size.y)
	var colour := icon_colour(BAG_COLOUR)
	var middle := size / 2.0 + Vector2(0.0, DROP_SHARE * side)
	var top := middle.y - HEIGHT_SHARE * side / 2.0
	var bottom := middle.y + HEIGHT_SHARE * side / 2.0
	draw_colored_polygon(PackedVector2Array([
		Vector2(middle.x - TOP_SHARE * side / 2.0, top),
		Vector2(middle.x + TOP_SHARE * side / 2.0, top),
		Vector2(middle.x + BOTTOM_SHARE * side / 2.0, bottom),
		Vector2(middle.x - BOTTOM_SHARE * side / 2.0, bottom),
	]), colour)
	draw_arc(Vector2(middle.x, top), HANDLE_SHARE * side, PI, TAU, HANDLE_POINTS, colour,
			HANDLE_WIDTH_SHARE * side)
