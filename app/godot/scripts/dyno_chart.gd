# The engine on the dynamometer: power against engine speed at full
# throttle, for one or more builds (TractorPullEvent.get_upgrade_dyno(),
# get_choice_dynos()), so a part's screen shows what it adds before it is
# bought. Each curve is {points (rpm, kW), colour, dashed}. The engine
# screen zooms in: its power axis in hp from just under the lowest power in
# the speeds shown (`zoom`), from `rpm_from`, the band the engine works in
# shaded (`band`, rpm from and to).
class_name DynoChart
extends Control

const MARGIN := Vector2(46.0, 24.0)
const LABEL_SIZE := 12
const GRID := Color(0.17, 0.19, 0.24)
const DASH := 9.0
const LABEL_ALL_FROM := 120.0
const RPM_LABEL_ROOM := 48.0
const HP_PER_KW := 1.35962
const BAND := Color(0.88, 0.5, 0.2, 0.08)
const ZOOM_STEP := 100.0

var curves: Array[Dictionary] = []
var zoom := false
var rpm_from := 0.0
var band := Vector2.ZERO


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	resized.connect(queue_redraw)


func show_curves(to_show: Array[Dictionary]) -> void:
	curves = to_show
	queue_redraw()


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.07, 0.08, 0.1, 0.6))
	if curves.is_empty():
		return
	var scale := HP_PER_KW if zoom else 1.0
	var unit := Texts.t("hp") if zoom else "kW"
	var rpm_low := INF
	var rpm_high := -INF
	var kw_high := 1.0
	var kw_low := INF
	for curve in curves:
		for p: Vector2 in curve.get("points", PackedVector2Array()):
			if p.x < rpm_from:
				continue
			rpm_low = minf(rpm_low, p.x)
			rpm_high = maxf(rpm_high, p.x)
			kw_high = maxf(kw_high, p.y * scale)
			kw_low = minf(kw_low, p.y * scale)
	if rpm_high <= rpm_low:
		return
	var round_to := ZOOM_STEP if zoom else 50.0
	kw_high = ceilf(kw_high / round_to) * round_to
	var kw_base := floorf(kw_low / round_to) * round_to if zoom else 0.0
	if kw_high <= kw_base:
		return
	# Room for "1500 hp" on the zoomed axis.
	var left := MARGIN.x + (8.0 if zoom else 0.0)
	var area := Rect2(Vector2(left, 8.0), size - Vector2(left, MARGIN.y) - Vector2(12.0, 8.0))
	var to_px := func(p: Vector2) -> Vector2:
		return Vector2(area.position.x + (p.x - rpm_low) / (rpm_high - rpm_low) * area.size.x,
				area.end.y - (p.y * scale - kw_base) / (kw_high - kw_base) * area.size.y)
	if band.y > band.x:
		var from_x: float = to_px.call(Vector2(maxf(band.x, rpm_low), 0.0)).x
		var to_x: float = to_px.call(Vector2(minf(band.y, rpm_high), 0.0)).x
		draw_rect(Rect2(from_x, area.position.y, to_x - from_x, area.size.y), BAND)
	var font := get_theme_default_font()
	# A short chart (the engine card's) labels every other line.
	var label_every := 1 if area.size.y >= LABEL_ALL_FROM else 2
	for i in 5:
		var y := area.position.y + area.size.y * i / 4.0
		draw_line(Vector2(area.position.x, y), Vector2(area.end.x, y), GRID, 1.0)
		if i % label_every != 0:
			continue
		var kw := kw_base + (kw_high - kw_base) * (4 - i) / 4.0
		draw_string(font, Vector2(4.0, y + 4.0), "%d %s" % [roundi(kw), unit], HORIZONTAL_ALIGNMENT_LEFT,
				-1, LABEL_SIZE, GarageArt.DIM)
	var step := 500.0
	var rpm := ceilf(rpm_low / step) * step
	while rpm <= rpm_high:
		var x: float = to_px.call(Vector2(rpm, 0.0)).x
		draw_line(Vector2(x, area.position.y), Vector2(x, area.end.y), GRID, 1.0)
		# None under the "rpm" at the end.
		if x < area.end.x - RPM_LABEL_ROOM:
			draw_string(font, Vector2(x - 14.0, area.end.y + 16.0), "%d" % roundi(rpm),
					HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
		rpm += step
	draw_string(font, Vector2(area.end.x - 30.0, area.end.y + 16.0), Texts.t("rpm"),
			HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
	for curve in curves:
		var px := PackedVector2Array()
		for p: Vector2 in curve.get("points", PackedVector2Array()):
			if p.x >= rpm_low:
				px.append(to_px.call(p))
		var colour: Color = curve.get("colour", GarageArt.TEXT)
		if curve.get("dashed", false):
			for i in px.size() - 1:
				draw_dashed_line(px[i], px[i + 1], colour, 2.5, DASH, true, true)
		else:
			draw_polyline(px, colour, 3.0, true)
