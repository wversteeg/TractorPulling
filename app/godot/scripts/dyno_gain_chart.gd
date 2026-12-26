# What the engine's settings gain or lose against the engine as it comes,
# at each speed [hp]: green above the zero line, red below, so a tilted
# fuel curve shows as a seesaw. `as_built` and `as_set` are the dyno's points
# (rpm, kW) at the same speeds (TractorPullEvent.get_tuning()'s
# engine_dyno), from `rpm_from`.
class_name DynoGainChart
extends Control

const LEFT := 62.0
const LABEL_SIZE := 12
const GRID := Color(0.17, 0.19, 0.24)
const GAIN := Color(0.42, 0.77, 0.42, 0.85)
const LOSS := Color(0.85, 0.35, 0.3, 0.85)
# The scale at least ± this, so a gain of a few hp stays small [hp].
const MIN_SCALE_HP := 25.0
const SCALE_STEP_HP := 25.0

var as_built := PackedVector2Array()
var as_set := PackedVector2Array()
var rpm_from := 0.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	resized.connect(queue_redraw)


func show_gain(built_points: PackedVector2Array, set_points: PackedVector2Array) -> void:
	as_built = built_points
	as_set = set_points
	queue_redraw()


# The gain at each speed shown, (rpm, hp). The two curves' points pair up
# by index: both are the extension's dyno_curve() from idle to high idle,
# which no setting moves.
func gains() -> PackedVector2Array:
	var out := PackedVector2Array()
	for i in mini(as_built.size(), as_set.size()):
		if as_built[i].x >= rpm_from:
			out.append(Vector2(as_built[i].x, (as_set[i].y - as_built[i].y) * DynoChart.HP_PER_KW))
	return out


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.07, 0.08, 0.1, 0.6))
	var points := gains()
	if points.size() < 2:
		return
	var most := MIN_SCALE_HP
	for p in points:
		most = maxf(most, absf(p.y))
	most = ceilf(most / SCALE_STEP_HP) * SCALE_STEP_HP
	var area := Rect2(Vector2(LEFT, 8.0), size - Vector2(LEFT + 12.0, 16.0))
	var rpm_low := points[0].x
	var rpm_high := points[points.size() - 1].x
	var mid_y := area.position.y + area.size.y / 2.0
	var font := get_theme_default_font()
	for row: Array in [[area.position.y, Texts.t("%+d hp") % roundi(most)], [mid_y, "0"],
			[area.end.y, Texts.t("%+d hp") % -roundi(most)]]:
		var y: float = row[0]
		draw_line(Vector2(area.position.x, y), Vector2(area.end.x, y), GRID, 1.0)
		draw_string(font, Vector2(4.0, y + 4.0), row[1], HORIZONTAL_ALIGNMENT_LEFT, -1,
				LABEL_SIZE, GarageArt.DIM)
	var width := area.size.x / float(points.size())
	for p in points:
		var x := area.position.x + (p.x - rpm_low) / (rpm_high - rpm_low) * (area.size.x - width)
		var h := p.y / most * area.size.y / 2.0
		draw_rect(Rect2(x + 1.0, mid_y - maxf(h, 0.0), width - 2.0, absf(h)),
				GAIN if p.y >= 0.0 else LOSS)
