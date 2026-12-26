# The pull's data log as a chart (TractorPullRun.get_pull_log()): a page
# of traces against the distance pulled or the time, the left axis for
# one unit and the right for another, the previous pull dashed and dimmed
# under it. Drag a finger along it to read every trace at that point.
class_name LogChart
extends Control

const MARGIN_LEFT := 58.0
const MARGIN_RIGHT := 58.0
const MARGIN_TOP := 60.0
const MARGIN_BOTTOM := 28.0
const LABEL_SIZE := 14
const LEGEND_SIZE := 16
const GRID := Color(0.17, 0.19, 0.24)
const BACKGROUND := Color(0.07, 0.08, 0.1, 0.6)
const CURSOR := Color(0.93, 0.94, 0.96, 0.6)
const DASH := 8.0
const PREVIOUS_ALPHA := 0.45
const GRID_LINES := 4
const KMH_PER_M_S := 3.6
const W_PER_METRIC_HP := 735.49875
const PA_PER_BAR := 100000.0
const PERCENT := 100.0
const ZERO_CELSIUS_K := 273.15

# What each trace shows, from the log's SI channels: its label, colour and
# unit (the axis it is drawn on).
const TRACES := {
	"wheel_kmh": {"label": "Wheels", "colour": GarageArt.ORANGE, "unit": "km/h"},
	"ground_kmh": {"label": "Ground", "colour": GarageArt.BLUE_LIGHT, "unit": "km/h"},
	"slip_pct": {"label": "Slip", "colour": GarageArt.RED, "unit": "%"},
	"engine_hp": {"label": "Engine", "colour": GarageArt.ORANGE, "unit": "hp"},
	"drawbar_hp": {"label": "To the sled", "colour": GarageArt.GREEN, "unit": "hp"},
	"rpm": {"label": "Engine speed", "colour": GarageArt.BLUE_LIGHT, "unit": "rpm"},
	"front_pct": {"label": "Front", "colour": GarageArt.BLUE_LIGHT, "unit": "%"},
	"rear_pct": {"label": "Rear", "colour": GarageArt.ORANGE, "unit": "%"},
	"bar_pct": {"label": "Wheelie bar", "colour": GarageArt.RED, "unit": "%"},
	"pitch_deg": {"label": "Nose", "colour": GarageArt.GREEN, "unit": "°"},
	"throttle_pct": {"label": "Throttle", "colour": GarageArt.GREEN, "unit": "%"},
	"clutch_pct": {"label": "Clutch in", "colour": GarageArt.BLUE_LIGHT, "unit": "%"},
	"boost_bar": {"label": "Boost", "colour": GarageArt.ORANGE, "unit": "bar"},
	"stage_1_bar": {"label": "After stage 1", "colour": GarageArt.BLUE_LIGHT, "unit": "bar"},
	"stage_2_bar": {"label": "Stage 2", "colour": GarageArt.GREEN, "unit": "bar"},
	"unburnt_pct": {"label": "Burn lost", "colour": GarageArt.BLUE_LIGHT, "unit": "%"},
	"charge_c": {"label": "Charge air", "colour": GarageArt.RED, "unit": "°C"},
	"drowned_pct": {"label": "Drowned", "colour": GarageArt.BLUE_LIGHT, "unit": "%"},
	"gear": {"label": "Gear", "colour": GarageArt.ORANGE, "unit": ""},
	"wear_pct": {"label": "Engine wear", "colour": GarageArt.RED, "unit": "% of life"},
}
# The pages: the traces on the left axis, and on the right.
const PAGES := [
	{"name": "Speed", "left": ["wheel_kmh", "ground_kmh"], "right": ["slip_pct"]},
	{"name": "Power", "left": ["engine_hp", "drawbar_hp"], "right": ["rpm"]},
	{"name": "Weight", "left": ["front_pct", "rear_pct", "bar_pct"], "right": ["pitch_deg"]},
	# With turbo stages, the pressure behind each: a trace the log does not
	# hold is left out (left_traces()).
	{"name": "Turbo", "left": ["boost_bar", "stage_1_bar", "stage_2_bar"], "right": ["charge_c"]},
	{"name": "Driver", "left": ["throttle_pct", "clutch_pct"], "right": ["gear"]},
	# The wear the pull has added so far: where it climbs, the revs (or the
	# boost and the heat on the Turbo page) wore the engine. Only for an
	# engine that wears (shown()).
	{"name": "Wear", "left": ["rpm"], "right": ["wear_pct"], "wears": true},
	# The share of the fuel's power the water takes, drowned (white smoke),
	# with the charge air: only for an engine with an adjustable water pump.
	{"name": "Water", "left": ["drowned_pct"], "right": ["charge_c"], "water": true},
	# The power the mixture costs off its best burn, with the heat a lean
	# one lets through: only for an engine with an adjustable mixture.
	{"name": "Mixture", "left": ["unburnt_pct"], "right": ["charge_c"], "mixture": true},
]
const MARK_ALPHA := 0.14
# Each mark of the crew chief's (TractorPullRun.read_log()): its word on
# the chart and its colour.
const MARKS := {
	"bog": {"label": "Bogging", "colour": GarageArt.RED},
	"drowned": {"label": "White smoke", "colour": GarageArt.BLUE_LIGHT},
	"rich": {"label": "Too rich", "colour": GarageArt.BLUE_LIGHT},
	"lean": {"label": "Too lean", "colour": GarageArt.RED},
	"governor": {"label": "At the governor", "colour": GarageArt.ORANGE},
}

var page := 0
# Against the time instead of the distance.
var by_time := false
# Whether the pull before is laid under this one.
var show_previous := true
var _log := {}
var _previous := {}
var _marks: Array = []
# Where the finger is, 0 to 1 across the chart; < 0 for none.
var _cursor := -1.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	resized.connect(queue_redraw)


# `data` the pull's log (TractorPullRun.get_pull_log()), `previous` the one
# before it to lay under it ({} for none), `marks` the crew chief's on it
# (TractorPullRun.read_log()), shaded where they are.
func show_log(data: Dictionary, previous: Dictionary = {}, marks: Array = []) -> void:
	_log = data
	_previous = previous
	_marks = marks
	_cursor = -1.0
	queue_redraw()


func show_page(index: int) -> void:
	page = clampi(index, 0, PAGES.size() - 1)
	queue_redraw()


func set_by_time(on: bool) -> void:
	by_time = on
	queue_redraw()


# Whether page `index` has anything to show for `data`: the Wear page only
# for an engine that wears, the Water page for one with a water pump to set,
# the Mixture page for one with a mixture to set.
static func shown(index: int, data: Dictionary) -> bool:
	var p: Dictionary = PAGES[index]
	return (not p.get("wears", false) or bool(data.get("engine_wears", false))) \
			and (not p.get("water", false) or bool(data.get("water_adjustable", false))) \
			and (not p.get("mixture", false) or bool(data.get("mixture_adjustable", false)))


# A page's traces on the left axis that `data` holds: the pressure behind
# a turbo stage only for an engine with more stages after it.
static func left_traces(index: int, data: Dictionary) -> Array:
	return (PAGES[index]["left"] as Array).filter(func(trace: String) -> bool:
		return not trace.begins_with("stage_") \
				or int(trace.get_slice("_", 1)) < int(data.get("stages", 1)))


# How many samples the log has.
static func sample_count(data: Dictionary) -> int:
	return (data.get("time_s", PackedFloat32Array()) as PackedFloat32Array).size()


# A trace's values from the log's SI channels, in its unit.
static func values(data: Dictionary, trace: String) -> PackedFloat32Array:
	var out := PackedFloat32Array()
	var n := sample_count(data)
	if n == 0:
		return out
	out.resize(n)
	var weight_n := maxf(float(data.get("tractor_weight_n", 1.0)), 1.0)
	for i in n:
		out[i] = _value(data, trace, i, weight_n)
	return out


static func _value(data: Dictionary, trace: String, i: int, weight_n: float) -> float:
	match trace:
		"wheel_kmh":
			return data["wheel_speed_m_s"][i] * KMH_PER_M_S
		"ground_kmh":
			return data["ground_speed_m_s"][i] * KMH_PER_M_S
		"slip_pct":
			return data["slip_ratio"][i] * PERCENT
		"engine_hp":
			return data["engine_power_w"][i] / W_PER_METRIC_HP
		"drawbar_hp":
			return data["drawbar_power_w"][i] / W_PER_METRIC_HP
		"rpm":
			return data["engine_omega_rad_s"][i] * 60.0 / TAU
		"front_pct":
			return data["front_axle_load_n"][i] / weight_n * PERCENT
		"rear_pct":
			return data["rear_axle_load_n"][i] / weight_n * PERCENT
		"bar_pct":
			return data["wheelie_bar_load_n"][i] / weight_n * PERCENT
		"pitch_deg":
			return rad_to_deg(data["pitch_rad"][i])
		"throttle_pct":
			return data["throttle"][i] * PERCENT
		"clutch_pct":
			return (1.0 - data["clutch_pedal"][i]) * PERCENT
		"boost_bar":
			return data["boost_pa"][i] / PA_PER_BAR
		"stage_1_bar", "stage_2_bar":
			var stage_pa: PackedFloat32Array = data.get(trace.replace("_bar", "_pa"),
					PackedFloat32Array())
			return stage_pa[i] / PA_PER_BAR if i < stage_pa.size() else 0.0
		"charge_c":
			var k: float = (data.get("charge_air_k", PackedFloat32Array()) as PackedFloat32Array)[i] \
					if data.has("charge_air_k") else 0.0
			return k - ZERO_CELSIUS_K if k > 0.0 else 0.0
		"drowned_pct", "unburnt_pct":
			return (1.0 - (data["drowned_share"][i] if data.has("drowned_share") else 1.0)) * PERCENT
		"gear":
			return float((data["gear"] as PackedInt32Array)[i])
		"wear_pct":
			return (data["pull_wear"][i] if data.has("pull_wear") else 0.0) * PERCENT
	return 0.0


# The x of every sample: the distance or the time.
func _xs(data: Dictionary) -> PackedFloat32Array:
	return data.get("time_s" if by_time else "pulled_m", PackedFloat32Array())


# Where the distance `distance_m` is along the x axis: itself, or by time
# when the pull got there.
func _x_of(distance_m: float) -> float:
	if not by_time:
		return distance_m
	var pulled: PackedFloat32Array = _log.get("pulled_m", PackedFloat32Array())
	var times: PackedFloat32Array = _log.get("time_s", PackedFloat32Array())
	for i in mini(pulled.size(), times.size()):
		if pulled[i] >= distance_m:
			return times[i]
	return times[times.size() - 1] if times.size() > 0 else 0.0


# A line read at the finger: where, and each trace's value; "" without one.
func reading() -> String:
	var n := sample_count(_log)
	if _cursor < 0.0 or n == 0:
		return ""
	var i := _index_at(_cursor)
	var parts: Array[String] = ["%s m, %s s" % [Texts.number(_log["pulled_m"][i], 1),
			Texts.number(_log["time_s"][i], 2)]]
	var p: Dictionary = PAGES[page]
	for trace: String in left_traces(page, _log) + (p["right"] as Array):
		var t: Dictionary = TRACES[trace]
		var v := values(_log, trace)[i]
		parts.append(("%s %s %s" % [Texts.t(t["label"]), Texts.number(v, 0 if absf(v) >= 10.0 else 1),
				Texts.t(t["unit"])]).strip_edges())
	return " · ".join(parts)


# The line over the chart: the reading at the finger, else what is drawn.
func legend_text() -> String:
	var read := reading()
	if not read.is_empty():
		return read
	var names: Array[String] = []
	for trace: String in left_traces(page, _log) + (PAGES[page]["right"] as Array):
		var unit := Texts.t(TRACES[trace]["unit"])
		names.append(Texts.t(TRACES[trace]["label"]) + (" (%s)" % unit if not unit.is_empty() else ""))
	var line := " · ".join(names)
	return Texts.t("%s · dashed: the pull before") % line if show_previous and has_previous() else line


# The room for it [px].
func legend_width() -> float:
	return _area().size.x + MARGIN_RIGHT


func _index_at(across: float) -> int:
	var xs := _xs(_log)
	var low := _x_range().x
	var high := _x_range().y
	var x := low + across * (high - low)
	var best := 0
	for i in xs.size():
		if absf(xs[i] - x) < absf(xs[best] - x):
			best = i
	return best


func _x_range() -> Vector2:
	var high := 1.0
	for data: Dictionary in _shown_logs():
		for x in _xs(data):
			high = maxf(high, x)
	return Vector2(0.0, high)


func set_show_previous(on: bool) -> void:
	show_previous = on
	queue_redraw()


func has_previous() -> bool:
	return sample_count(_previous) > 0


# This pull's log, and the one before where it is shown.
func _shown_logs() -> Array[Dictionary]:
	return [_log, _previous] if show_previous else [_log]


func _area() -> Rect2:
	return Rect2(Vector2(MARGIN_LEFT, MARGIN_TOP),
			size - Vector2(MARGIN_LEFT + MARGIN_RIGHT, MARGIN_TOP + MARGIN_BOTTOM))


func _gui_input(event: InputEvent) -> void:
	var at := Vector2.INF
	if event is InputEventScreenTouch and (event as InputEventScreenTouch).pressed:
		at = (event as InputEventScreenTouch).position
	elif event is InputEventScreenDrag:
		at = (event as InputEventScreenDrag).position
	elif event is InputEventMouseButton and (event as InputEventMouseButton).pressed:
		at = (event as InputEventMouseButton).position
	elif event is InputEventMouseMotion and (event as InputEventMouseMotion).button_mask != 0:
		at = (event as InputEventMouseMotion).position
	if at == Vector2.INF:
		return
	var area := _area()
	_cursor = clampf((at.x - area.position.x) / area.size.x, 0.0, 1.0)
	queue_redraw()
	accept_event()


# The highest value of `traces` in either data, rounded up to a tidy step.
func _top(traces: Array) -> float:
	var top := 1.0
	for data: Dictionary in _shown_logs():
		for trace: String in traces:
			for v in values(data, trace):
				top = maxf(top, v)
	var step := pow(10.0, floorf(log(top) / log(10.0)))
	return ceilf(top / step) * step


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), BACKGROUND)
	if sample_count(_log) == 0:
		return
	var area := _area()
	var font := get_theme_default_font()
	var p: Dictionary = PAGES[page]
	var left := left_traces(page, _log)
	var right: Array = p["right"]
	var left_top := _top(left)
	var right_top := _top(right)
	var x_range := _x_range()
	for i in GRID_LINES + 1:
		var y := area.position.y + area.size.y * i / GRID_LINES
		draw_line(Vector2(area.position.x, y), Vector2(area.end.x, y), GRID, 1.0)
		var share := float(GRID_LINES - i) / GRID_LINES
		draw_string(font, Vector2(4.0, y + 5.0), "%.0f" % (left_top * share),
				HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
		draw_string(font, Vector2(area.end.x + 6.0, y + 5.0),
				Texts.number(right_top * share, 0 if right_top >= 10.0 else 1),
				HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
	draw_string(font, Vector2(4.0, area.position.y - 6.0), Texts.t(TRACES[left[0]]["unit"]),
			HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
	draw_string(font, Vector2(area.end.x + 6.0, area.position.y - 6.0),
			Texts.t(TRACES[right[0]]["unit"]), HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
	var x_step := 1.0 if by_time else 10.0
	var x := 0.0
	while x <= x_range.y:
		var px := area.position.x + x / x_range.y * area.size.x
		draw_line(Vector2(px, area.position.y), Vector2(px, area.end.y), GRID, 1.0)
		if int(roundf(x / x_step)) % (5 if by_time else 2) == 0:
			draw_string(font, Vector2(px - 10.0, area.end.y + 18.0), "%d" % roundi(x),
					HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
		x += x_step
	draw_string(font, Vector2(area.end.x - 6.0, area.end.y + 18.0), "s" if by_time else "m",
			HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, GarageArt.DIM)
	# The crew chief's marks, shaded under the traces, a word in each.
	var row := 0
	for mark: Dictionary in _marks:
		var look: Dictionary = MARKS.get(String(mark.get("sight", "")), {})
		if look.is_empty():
			continue
		var from_px := area.position.x + _x_of(float(mark["from_m"])) / x_range.y * area.size.x
		var to_px := area.position.x + _x_of(float(mark["to_m"])) / x_range.y * area.size.x
		var colour: Color = look["colour"]
		draw_rect(Rect2(from_px, area.position.y, maxf(to_px - from_px, 2.0), area.size.y),
				Color(colour, MARK_ALPHA))
		draw_string(font, Vector2(from_px + 4.0, area.position.y + 16.0 + 16.0 * row),
				Texts.t(look["label"]), HORIZONTAL_ALIGNMENT_LEFT, -1, LABEL_SIZE, colour)
		row += 1
	for previous in [true, false]:
		var data: Dictionary = _previous if previous else _log
		if sample_count(data) == 0 or previous and not show_previous:
			continue
		var xs := _xs(data)
		for side: Array in [left, right]:
			var top := left_top if side == left else right_top
			for trace: String in side:
				var colour: Color = TRACES[trace]["colour"]
				var vs := values(data, trace)
				var points := PackedVector2Array()
				for i in vs.size():
					points.append(Vector2(area.position.x + xs[i] / x_range.y * area.size.x,
							area.end.y - clampf(vs[i] / top, 0.0, 1.0) * area.size.y))
				if points.size() < 2:
					continue
				if previous:
					var dim := Color(colour, PREVIOUS_ALPHA)
					for i in points.size() - 1:
						draw_dashed_line(points[i], points[i + 1], dim, 2.0, DASH)
				else:
					draw_polyline(points, colour, 2.5, true)
	draw_string(font, Vector2(area.position.x, 20.0), legend_text(), HORIZONTAL_ALIGNMENT_LEFT,
			legend_width(), LEGEND_SIZE, GarageArt.TEXT)
	if _cursor >= 0.0:
		var cx := area.position.x + _cursor * area.size.x
		draw_line(Vector2(cx, area.position.y), Vector2(cx, area.end.y), CURSOR, 1.5)
	# A colour key under the legend.
	var key_x := area.position.x
	for trace: String in left + right:
		var colour: Color = TRACES[trace]["colour"]
		var label := Texts.t(TRACES[trace]["label"])
		draw_line(Vector2(key_x, 40.0), Vector2(key_x + 18.0, 40.0), colour, 3.0)
		draw_string(font, Vector2(key_x + 22.0, 45.0), label, HORIZONTAL_ALIGNMENT_LEFT, -1,
				LABEL_SIZE - 2, colour)
		key_x += 30.0 + font.get_string_size(label, HORIZONTAL_ALIGNMENT_LEFT, -1,
				LABEL_SIZE - 2).x
