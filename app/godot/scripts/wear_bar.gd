# The engine's health as a coloured bar (the owner's choice: no number):
# full and green when fresh, shorter and through yellow to red as it wears.
# The garage, the pit board and the result screen share it.
class_name WearBar
extends Control

const TRACK := Color(0.2, 0.23, 0.28)
const YELLOW := Color(0.93, 0.78, 0.25)
# The lasting wear's line: how far past the bar it reaches, and its width.
const LASTING_OVERHANG := 4.0
const LASTING_WIDTH := 3.0
# The words for the health, by the wear they start at.
const WORDS := [[0.0, "Fresh"], [0.1, "Good"], [0.3, "Worn"], [0.55, "Tired"], [0.8, "Worn out"]]

# 0 (fresh) to 1 (worn out).
var wear := 0.0:
	set(value):
		wear = clampf(value, 0.0, 1.0)
		queue_redraw()
# Where it would be after something (a maintenance stage, a pull): drawn as
# a pale band between the two; < 0 for none.
var preview := -1.0:
	set(value):
		preview = value
		queue_redraw()


# The wear no maintenance takes off any more (the engine's age): a line
# across the bar where it stands; 0 for none.
var lasting := 0.0:
	set(value):
		lasting = clampf(value, 0.0, 1.0)
		queue_redraw()


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE


# Green when fresh, yellow half worn, red worn out.
static func colour(of_wear: float) -> Color:
	var w := clampf(of_wear, 0.0, 1.0)
	if w < 0.5:
		return GarageArt.GREEN.lerp(YELLOW, w / 0.5)
	return YELLOW.lerp(GarageArt.RED, (w - 0.5) / 0.5)


# How the engine is, in a word.
static func words(of_wear: float) -> String:
	var said := String(WORDS[0][1])
	for step: Array in WORDS:
		if of_wear >= float(step[0]):
			said = String(step[1])
	return said


func _draw() -> void:
	var radius := size.y / 2.0
	_bar(Rect2(Vector2.ZERO, size), TRACK, radius)
	var health := 1.0 - wear
	if preview >= 0.0:
		var other := 1.0 - clampf(preview, 0.0, 1.0)
		_bar(Rect2(Vector2.ZERO, Vector2(size.x * maxf(health, other), size.y)),
				Color(colour(minf(wear, preview)), 0.35), radius)
	_bar(Rect2(Vector2.ZERO, Vector2(size.x * health, size.y)), colour(wear), radius)
	if lasting > 0.0:
		var x := size.x * (1.0 - lasting)
		draw_line(Vector2(x, -LASTING_OVERHANG), Vector2(x, size.y + LASTING_OVERHANG),
				GarageArt.TEXT, LASTING_WIDTH)


func _bar(rect: Rect2, fill: Color, radius: float) -> void:
	if rect.size.x <= 0.0:
		return
	var box := StyleBoxFlat.new()
	box.bg_color = fill
	box.set_corner_radius_all(int(minf(radius, rect.size.x / 2.0)))
	draw_style_box(box, rect)
