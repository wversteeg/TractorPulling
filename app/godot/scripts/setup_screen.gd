# Just before a pull (or a practice pull), the pit board: how to set the
# tractor up for today's track. On the left the track's card (its grip,
# how firm it is, the crew chief's tip, and the lane as the crew walked it,
# LaneMap: the hard and weak spots they found, rougher the fewer pulls
# they have seen) with where the sled starts across the lane, from full
# left to full right (the crew's own choice marked); on the right the
# player's tractor (Showroom) with the weights where they hang, the hitch's
# hole and the rear tires' footprint (SetupMarks), and under it the three
# settings:
#
# - the weights move from the carrier behind the rear wheels to the front
#   bracket a weight at a time (BALLAST_STEP_KG), shown in kg rear then
#   front, as the slider runs (more on the rear axle grips harder but lifts
#   the nose sooner);
# - the rear tires' pressure from soft (a bigger footprint for soft tracks)
#   to hard (lugs that bite on firm ones);
# - an adjustable pulling hitch from its lowest hole to its top one, a hole
#   at a time (higher puts more of the sled's pull on the rear tires, but
#   lifts the nose sooner).
#
# The weights' and the hitch's sliders go in steps, each marked.
#
# Where the engine wears, its health (WearBar) under the tractor: the
# likelier a pull breaks it, the redder.
#
# Where the engine has settings (garage parts: an adjustable fuel pump,
# wastegate, water pump or methanol mixture), "Engine ›" swaps the
# tractor for the engine's
# card, a slider for each: the fuel curve from the low end to the top end,
# the wastegate from open to its lowest cap, the water from the engine's
# own flow to the pump's most, or on methanol, in the water's place, the
# mixture from rich to lean. "Done" there, in the place of "Pull ›", goes
# back to the pit board, as "‹ Back" does.
#
# For a practice pull a strip along the bottom sets how heavy the sled
# is, in the sled operator's steps (show_sled(), event::practice_sled()):
# heavier as for a pull-off, lighter as after a short test pull.
#
# Tapping the lane opens the track screen (TrackScreen): the lane big,
# the ground along the track and the crew's spots listed; its start slider
# is this one's while it is open.
#
# A line names the controls (picked in the settings). TractorPullEvent
# keeps the setting for the season; the run takes it from there.
class_name SetupScreen
extends Control

signal tuning_changed(ballast_position: float, pressure_bar: float, hitch_m: float)
signal engine_changed(fuel_curve: float, wastegate: float, water: float, map: float,
		mixture: float)
signal start_changed(y_m: float)
# A practice pull's sled, this many of the operator's steps from as set.
signal sled_changed(steps: int)
signal pull_requested
signal back_requested
# A practice pull's track: the previous (-1) or next (1) of the choices.
signal track_requested(step: int)

const STAGE := Vector2(1280.0, 720.0)
const BACKGROUND := Color(0.06, 0.07, 0.09, 0.985)
const SLIDER_HEIGHT := 58.0
# The pressure moves in steps of this much [bar].
const PRESSURE_STEP_BAR := 0.05
# The crew chief says to raise a hitch in its lowest hole only with the
# weights at least this far forward (0 rearmost, 1 foremost).
const HITCH_TIP_FROM_BALLAST := 0.5
# The hitch's holes are this far apart [m].
const HITCH_STEP_M := 0.02
# The free weights move one at a time: each weighs this much [kg].
const BALLAST_STEP_KG := 15.0
const SLED_COLOUR := Color(0.85, 0.45, 0.25, 0.9)
# The sled is placed to this much across the lane [m].
const START_STEP_M := 0.1
const START_COLOUR := Color(0.42, 0.77, 0.42, 0.9)
const WEIGHT_COLOUR := Color(0.85, 0.6, 0.2, 0.9)
const TIRE_COLOUR := Color(0.6, 0.6, 0.65, 0.9)
const HITCH_COLOUR := Color(0.35, 0.55, 0.85, 0.9)
const ENGINE_COLOUR := Color(0.88, 0.5, 0.2, 0.9)
# The engine block (GarageArt.draw_icon()), on the button to its card.
const ENGINE_ICON := "engine_torque"
# The button at the top right: on the pit board, and on the engine's screen.
const PULL := "Pull ›"
const DONE := "Done"
# The tractor on the pit board, its right side to the player, turned to
# show its hitch and the weights behind it; the share of its view it fills,
# the floor showing round it [rad, deg].
const TRACTOR_RECT := Rect2(2, 30, 868, 308)
const TRACTOR_SHARE := 0.88
const TRACTOR_AHEAD_RAD := -0.5
const TRACTOR_UP_RAD := 0.16
const TRACTOR_FOV_DEG := 16.0
const ENGINE_BUTTON_AT := Vector2(1052, 366)
# The engine screen's dyno from this far below the torque peak [rpm].
const DYNO_BELOW_PEAK_RPM := 400.0
# The engine's settings move in steps of this much of their range.
# The engine sliders' steps, in what each sets: the torque the fuel curve
# moves [%], the wastegate's cap [bar], the water's flow [g/s]. Each slider
# runs over a share of its range, so its step is these over that range.
const FUEL_CURVE_STEP_PCT := 1.0
const WASTEGATE_STEP_BAR := 0.1
const WATER_STEP_G_S := 1.0
# A slider's step where the range is not known, of its share.
const SHARE_STEP := 0.05
# The mixture moves in steps of this much fuel per kg of air [kg/kg].
const MIXTURE_STEP := 0.01
# The custom map moves in steps of this much more torque [%].
const MAP_STEP_PCT := 1.0
# The engine card's rows: the first's top, each row's height and the
# space from one to the next.
const ENGINE_ROWS_FROM := 50.0
const ENGINE_ROW_HEIGHT := 120.0
const ENGINE_ROW_PITCH := 126.0
# The track card's scales: grip (the track's own, with its clay's
# cohesion) and firmness (the cone index, on a log scale) [kPa].
const GRIP_LOW := 0.7
const GRIP_HIGH := 1.5
const FIRM_LOW_KPA := 500.0
const FIRM_HIGH_KPA := 7000.0

var ballast_slider := TouchSlider.new()
var pressure_slider := TouchSlider.new()
var hitch_slider := TouchSlider.new()
var sled_slider := TouchSlider.new()
var start_slider := TouchSlider.new()
var pull_button: TouchButton
var back_button: TouchButton
# The tap area over the lane that opens the track screen.
var lane_button := TouchButton.new()
var track_screen := TrackScreen.new()
# The track's card and the crew chief's tip in it.
var track_card: Panel
var tip_box: Panel
var _stage := Control.new()
var _title: Label
var _track_name: Label
var _track_heading: Label
# For a practice pull: the track to pull on, one of a few.
var track_back: TouchButton
var track_on: TouchButton
var _grip: Label
var _lane := LaneMap.new()
# What the track screen shows: the event's track, its name and the crew's
# report.
var _track: Dictionary = {}
var _track_label := ""
var _crew: Dictionary = {}
var _lane_note: Label
var _start_note: Label
var _sent_start := 0.0
# Where the crew would start the sled [m, to the left].
var _crew_y_m := 0.0
# What the crew chief says: the track's tip, the gear the crew's trials
# liked (0 none) and whether the hitch is in its lowest hole.
var _track_tip := ""
var _crew_gear := 0
var _hitch_low := false
var _grip_bar := ColorRect.new()
var _firm: Label
var _firm_bar := ColorRect.new()
var _tip: Label
# The player's tractor, set up, and its hitch's holes and tires' footprint
# marked on it.
var showroom := Showroom.new(true)
var marks := SetupMarks.new(showroom)
var _look := TractorLook.new()
var _shares: Label
var _weights: Label
var _pressure: Label
var _hitch: Label
var _hitch_panel: Panel
var _controls: Label
var _sled_panel: Panel
var _sled: Label
var _sent_sled := -1.0
var _sent := Vector3(-1.0, -1.0, -1.0)
var engine_bar := WearBar.new()
var _engine_row := Control.new()
var _engine_words: Label
var fuel_curve_slider := TouchSlider.new()
var wastegate_slider := TouchSlider.new()
var water_slider := TouchSlider.new()
# In the water's place on methanol.
var mixture_slider := TouchSlider.new()
var map_slider := TouchSlider.new()
var engine_button: TouchButton
# The engine has settings: its button shows on the pit board.
var _has_engine_settings := false
var _engine_card: Panel
var _dyno := DynoChart.new()
var _dyno_legend: Label
var _gain := DynoGainChart.new()
var _dyno_tiles: Array[Label] = []
# The pit board's panels, hidden under the engine's screen.
var _pit_panels: Array[Control] = []
# The tractor's view, which the engine's card takes the place of.
var _view: Panel
var _fuel_curve: Label
var _wastegate: Label
var _water: Label
# The water's row's title, ends and words, the mixture's on methanol.
var _water_row: Array[Label] = []
var _map: Label
# Under the map's slider: the chance of breaking the engine this event.
var _map_risk: Label
var _sent_engine := PackedFloat64Array()
# The engine sliders' steps, of their shares (engine_steps()).
var _engine_steps := Vector3(SHARE_STEP, SHARE_STEP, SHARE_STEP)


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var background := ColorRect.new()
	background.color = BACKGROUND
	background.mouse_filter = Control.MOUSE_FILTER_IGNORE
	background.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(background)
	_stage.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_stage.set_anchors_preset(Control.PRESET_CENTER)
	_stage.offset_left = -STAGE.x / 2.0
	_stage.offset_right = STAGE.x / 2.0
	_stage.offset_top = -STAGE.y / 2.0
	_stage.offset_bottom = STAGE.y / 2.0
	add_child(_stage)

	make_panel(_stage, Rect2(0, 0, STAGE.x, 64), Color(0.04, 0.05, 0.07, 0.9), 0)
	_title = make_label(_stage, Rect2(BackButton.TITLE_X, 12, 900, 40), 26, GarageArt.TEXT)
	back_button = BackButton.new()
	_stage.add_child(back_button)
	pull_button = make_button(_stage, PULL, Rect2(1100, 8, 156, 48), 26)
	pull_button.primary = true
	pull_button.tapped.connect(_pull_or_done)
	back_button.tapped.connect(_go_back)

	var card := make_panel(_stage, Rect2(28, 84, 330, 560), GarageArt.PANEL, 14)
	track_card = card
	_track_heading = make_label(card, Rect2(16, 10, 300, 20), 13, GarageArt.DIM)
	_track_heading.text = "TODAY'S TRACK"
	_track_name = make_label(card, Rect2(16, 28, 300, 28), 19, GarageArt.TEXT)
	_track_name.clip_text = true
	track_back = make_button(card, "‹", Rect2(226, 8, 44, 44), 26)
	track_on = make_button(card, "›", Rect2(274, 8, 44, 44), 26)
	track_back.tapped.connect(func() -> void: track_requested.emit(-1))
	track_on.tapped.connect(func() -> void: track_requested.emit(1))
	for button: TouchButton in [track_back, track_on]:
		button.visible = false
	_grip = _scale_row(card, 60, "Grip", _grip_bar, GarageArt.GREEN)
	_firm = _scale_row(card, 98, "Firmness", _firm_bar, Color(0.79, 0.75, 0.42))
	tip_box = make_panel(card, Rect2(16, 140, 298, 86), Color(0.16, 0.13, 0.08), 10)
	_tip = make_label(tip_box, Rect2(10, 6, 278, 76), 14, Color(0.91, 0.83, 0.67))
	_tip.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	make_label(card, Rect2(16, 232, 140, 20), 13, GarageArt.DIM).text = "THE LANE"
	_lane_note = make_label(card, Rect2(90, 232, 224, 20), 13, GarageArt.DIM)
	_lane_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_lane.position = Vector2(16, 254)
	_lane.size = Vector2(298, 198)
	card.add_child(_lane)
	var hint := make_panel(card, Rect2(196, 424, 112, 24), Color(0.04, 0.05, 0.07, 0.8), 8)
	var hint_text := make_label(hint, Rect2(0, 2, 112, 20), 13, GarageArt.TEXT)
	hint_text.text = "Tap: bigger ›"
	hint_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	lane_button.invisible = true
	lane_button.fires_on_release = true
	lane_button.position = _lane.position
	lane_button.size = _lane.size
	lane_button.tapped.connect(open_track)
	card.add_child(lane_button)
	start_slider.colour = START_COLOUR
	start_slider.label = "start"
	start_slider.position = Vector2(16, 458)
	start_slider.size = Vector2(298, 52)
	start_slider.custom_minimum_size = start_slider.size
	card.add_child(start_slider)
	_start_note = make_label(card, Rect2(16, 514, 298, 40), 14, GarageArt.TEXT)
	_start_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART

	var view := make_panel(_stage, Rect2(380, 84, 872, 340), GarageArt.PANEL, 14)
	_view = view
	showroom.position = TRACTOR_RECT.position
	showroom.size = TRACTOR_RECT.size
	view.add_child(showroom)
	marks.position = TRACTOR_RECT.position
	marks.size = TRACTOR_RECT.size
	view.add_child(marks)
	_shares = make_label(view, Rect2(18, 10, 836, 22), 15, GarageArt.DIM)
	_controls = make_label(view, Rect2(18, 10, 836, 22), 15, GarageArt.DIM)
	_controls.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_engine_row.position = Vector2(18, 306)
	_engine_row.size = Vector2(400, 26)
	_engine_row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	view.add_child(_engine_row)
	make_label(_engine_row, Rect2(0, 2, 70, 20), 13, GarageArt.DIM).text = "ENGINE"
	engine_bar.position = Vector2(70, 6)
	engine_bar.size = Vector2(150, 12)
	_engine_row.add_child(engine_bar)
	_engine_words = make_label(_engine_row, Rect2(232, 0, 168, 24), 15, GarageArt.TEXT)
	_engine_row.visible = false

	_weights = _setting(Rect2(380, 440, 280, 204), "WEIGHTS", "ballast_kg", ballast_slider,
			WEIGHT_COLOUR, "rear", "front")
	_pressure = _setting(Rect2(676, 440, 280, 204), "REAR TIRES", "rear_tire_grade",
			pressure_slider, TIRE_COLOUR, "soft", "hard")
	_hitch = _setting(Rect2(972, 440, 280, 204), "HITCH", "hitch_height_m", hitch_slider,
			HITCH_COLOUR, "low", "top")
	_hitch_panel = hitch_slider.get_parent() as Panel
	_pit_panels = [card, view, ballast_slider.get_parent() as Control,
			pressure_slider.get_parent() as Control, _hitch_panel]
	_make_engine_card()

	_sled_panel = make_panel(_stage, Rect2(28, 656, 1224, 56), GarageArt.PANEL, 14)
	make_label(_sled_panel, Rect2(16, 6, 120, 20), 13, GarageArt.DIM).text = "PRACTICE SLED"
	_sled = make_label(_sled_panel, Rect2(16, 26, 420, 26), 17, GarageArt.TEXT)
	sled_slider.colour = SLED_COLOUR
	sled_slider.label = "sled"
	sled_slider.position = Vector2(444, 6)
	sled_slider.size = Vector2(764, 44)
	sled_slider.custom_minimum_size = sled_slider.size
	_sled_panel.add_child(sled_slider)
	_sled_panel.visible = false

	track_screen.visible = false
	track_screen.back_requested.connect(close_track)
	add_child(track_screen)


# The track screen over the pit board, its start slider where this one is.
# The pit board's own controls are hidden under it, so a tap meant for the
# track screen does not reach them.
func open_track() -> void:
	release_buttons()
	release_sliders()
	track_screen.show_track(_track, _track_label, _crew, start_slider)
	track_screen.show_start(start_y_m())
	track_screen.visible = true
	_stage.visible = false


# The page over the pit board: "engine", "track", or "" for the board.
func page() -> String:
	return "track" if track_screen.visible else ("engine" if _engine_card.visible else "")


func close_track() -> void:
	track_screen.release_buttons()
	track_screen.release_sliders()
	track_screen.visible = false
	_stage.visible = true


# `title` names the pull to come; `tuning` is TractorPullEvent.get_tuning();
# `pro` and `tilt` the controls that will drive (`tilt` only where the
# phone can steer by tilting); `track` the event's track
# (TractorPullEvent.get_event()["track"]: grip, cone_index_kpa, tip),
# `track_name` its name and `crew` what the crew found walking the lane
# (TractorPullEvent.get_crew_report()).
func show_setup(title: String, tuning: Dictionary, pro: bool, tilt: bool,
		track: Dictionary = {}, track_name: String = "", crew: Dictionary = {}) -> void:
	close_track()
	show_engine_card(false)
	_sled_panel.visible = false
	_track_heading.text = "TODAY'S TRACK"
	_track_name.size.x = 300.0
	for button: TouchButton in [track_back, track_on]:
		button.visible = false
	_title.text = title
	_track = track
	_track_label = track_name
	_crew = crew
	ballast_slider.visible = tuning.get("ballast", false)
	pressure_slider.visible = tuning.get("pressure", false)
	pressure_slider.start_value = tuning.get("min_bar", 0.0)
	pressure_slider.end_value = tuning.get("max_bar", 1.0)
	var hitch: bool = tuning.get("hitch", false)
	hitch_slider.visible = hitch
	_hitch_panel.modulate.a = 1.0 if hitch else 0.45
	hitch_slider.start_value = tuning.get("min_hitch_m", 0.0)
	hitch_slider.end_value = tuning.get("max_hitch_m", 1.0)
	ballast_slider.value = tuning.get("ballast_position", 0.0)
	pressure_slider.value = tuning.get("pressure_bar", 0.0)
	hitch_slider.value = tuning.get("hitch_m", 0.0)
	# As the tuning has them: weights set between two steps go to the
	# nearest, and the tuning hears of it.
	_sent = Vector3(ballast_slider.value, pressure_slider.value, _hitch_m())
	ballast_slider.set_ticks(ballast_steps(float(tuning.get("ballast_kg", 0.0))))
	hitch_slider.set_ticks(hitch_holes(hitch_slider.start_value, hitch_slider.end_value))
	for slider: TouchSlider in [ballast_slider, pressure_slider, hitch_slider]:
		slider.queue_redraw()
	_show_engine_settings(tuning)
	_show_track(track, track_name)
	_show_crew(crew)
	show_values(tuning)
	if pro:
		_controls.text = "Controls: pro, tilt steering" if tilt else "Controls: pro, slider steering"
	else:
		_controls.text = "Controls: easy, tilt steering" if tilt \
				else "Controls: easy, slider steering"


# The engine's health before the pull (TractorPullEvent.get_event()'s
# engine_wear), shown only where it wears.
func show_engine(wear: float, wears: bool) -> void:
	_engine_row.visible = wears
	engine_bar.wear = wear
	_engine_words.text = WearBar.words(wear)


# The settings in words and on the tractor, from
# TractorPullEvent.get_tuning().
func show_values(tuning: Dictionary) -> void:
	var ballast: bool = tuning.get("ballast", false)
	var share := float(tuning.get("rear_share", 0.0))
	_weights.text = ballast_words(float(tuning.get("ballast_position", 0.0)),
			float(tuning.get("ballast_kg", 0.0))) if ballast else "No weights to move"
	_pressure.text = "%s bar" % Texts.number(tuning.get("pressure_bar", 0.0), 2) \
			if tuning.get("pressure", false) else "Fixed pressure"
	_hitch.text = EventTexts.metres(tuning.get("hitch_m", 0.0)) \
			if tuning.get("hitch", false) else "Fixed hitch"
	var hitch_low: bool = tuning.get("hitch", false) and float(tuning.get("hitch_m", 0.0)) \
			< float(tuning.get("min_hitch_m", 0.0)) + HITCH_STEP_M / 2.0 \
			and float(tuning.get("ballast_position", 0.0)) >= HITCH_TIP_FROM_BALLAST
	if hitch_low != _hitch_low:
		_hitch_low = hitch_low
		_show_tip()
	_fuel_curve.text = fuel_curve_words(tuning)
	_wastegate.text = wastegate_words(tuning)
	_water.text = mixture_words(tuning) if tuning.get("methanol", false) else water_words(tuning)
	_map.text = map_words(tuning)
	_map_risk.text = map_risk_words(tuning)
	_show_dyno(tuning.get("engine_dyno", {}))
	_shares.text = Texts.t("At rest: %d %% on the rear axle, %d %% on the front") % [
			roundi(share * 100.0), roundi((1.0 - share) * 100.0)] if share > 0.0 else ""
	marks.hitch_low_m = float(tuning.get("min_hitch_m", 0.0)) if tuning.get("hitch", false) \
			else 0.0
	marks.hitch_top_m = float(tuning.get("max_hitch_m", 0.5))
	marks.hitch_m = float(tuning.get("hitch_m", 0.5))
	marks.shows_footprint = tuning.get("pressure", false)
	marks.queue_redraw()


# The player's tractor on the pit board, as it pulls: its `dimensions` as
# tuned (TractorPullEvent.get_tractor_dimensions()) and its class's `look`
# in the model and paint bought. Seen from where it fits with its weights
# at either end and its hitch in either end's hole, so the view stands
# still while they move; the few centimetres its tires' pressure lifts it
# fit in what TRACTOR_SHARE leaves. After show_values(), for the holes.
func show_tractor(dimensions: Dictionary, look: TractorLook) -> void:
	if dimensions.is_empty():
		return
	_look = look
	var room := PackedVector3Array()
	var hitch_m: float = dimensions["hitch_height_m"]
	for at_end: bool in [false, true]:
		var set_up := dimensions.duplicate()
		set_up["ballast_position"] = 1.0 if at_end else 0.0
		if marks.hitch_low_m > 0.0:
			hitch_m = marks.hitch_top_m if at_end else marks.hitch_low_m
		set_up["hitch_height_m"] = hitch_m
		showroom.show_tractor(set_up, look)
		room.append_array(showroom.tractor.corners())
	showroom.frame_side(TRACTOR_AHEAD_RAD, TRACTOR_UP_RAD, TRACTOR_FOV_DEG,
			TRACTOR_RECT.size.aspect(), TRACTOR_SHARE, room)
	show_tuned(dimensions)


# The same tractor with a setting moved: its weights, its hitch and how its
# tires stand.
func show_tuned(dimensions: Dictionary) -> void:
	showroom.show_tractor(dimensions, _look)
	marks.queue_redraw()


# A practice pull's sled (TractorPullEvent.get_practice_sled()): the strip
# shown, its slider in the operator's steps from the lightest to the
# heaviest it can be set, at the steps it will be pulled at.
func show_sled(sled: Dictionary) -> void:
	_sled_panel.visible = not sled.is_empty()
	if sled.is_empty():
		return
	sled_slider.start_value = float(sled["lightest"])
	sled_slider.end_value = float(sled["heaviest"])
	sled_slider.value = float(sled["steps"])
	var steps := PackedFloat64Array()
	for step: int in range(int(sled["lightest"]), int(sled["heaviest"]) + 1):
		steps.append(float(step))
	sled_slider.set_ticks(steps)
	_sent_sled = sled_slider.value
	show_sled_words(sled)


# The practice sled in words: its steps from its operator's setting, its
# weight, its knives, how deep they are and where its push-down starts.
func show_sled_words(sled: Dictionary) -> void:
	_sled.text = SetupScreen.sled_words(sled)


static func sled_words(sled: Dictionary) -> String:
	var steps := int(sled.get("steps", 0))
	var which := Texts.t("As set") if steps == 0 else Texts.n("%+d step", "%+d steps", steps)
	var knives := int(sled.get("knives", 0))
	var pushdown := float(sled.get("pushdown_m", -1.0))
	var depth_cm := float(sled.get("knife_depth_m", 0.0)) * 100.0
	return "%s · %s t · %s%s · %s" % [which, Texts.number(float(sled.get("kg", 0.0)) / 1000.0, 2),
			Texts.n("%d knife", "%d knives", knives),
			" " + Texts.t("%.0f cm deep") % depth_cm if knives > 0 and depth_cm > 0.0 else "",
			Texts.t("push-down %d m") % roundi(pushdown) if pushdown >= 0.0
			else Texts.t("no push-down")]


func _process(_delta: float) -> void:
	if not visible:
		return
	if _sled_panel.visible and sled_slider.value != _sent_sled:
		_sent_sled = sled_slider.value
		sled_changed.emit(roundi(_sent_sled))
	if track_screen.visible:
		start_slider.value = track_screen.start_slider.value
	var bar := snappedf(pressure_slider.value, PRESSURE_STEP_BAR)
	var now := Vector3(ballast_slider.value, bar, _hitch_m())
	if now != _sent:
		_sent = now
		tuning_changed.emit(now.x, now.y, now.z)
	# The sliders go only to their steps (steps_between()).
	var engine := _engine_values()
	if _has_engine_settings and engine != _sent_engine:
		_sent_engine = engine
		engine_changed.emit(engine[0], engine[1], engine[2], engine[3], engine[4])
	var start := start_y_m()
	if start != _sent_start:
		_sent_start = start
		_lane.show_start(start)
		track_screen.show_start(start)
		_start_note.text = _start_words(start)
		start_changed.emit(start)


# Where the start slider puts the sled, to the left of the lane's middle,
# in START_STEP_M steps [m].
func start_y_m() -> float:
	return snappedf(start_slider.value, START_STEP_M)


# The weights' slider's steps (0 rearmost to 1 foremost) for `free_kg` of
# free weights: one weight more forward each, all forward the last.
static func ballast_steps(free_kg: float) -> PackedFloat64Array:
	var steps := PackedFloat64Array()
	if free_kg <= 0.0:
		return steps
	var kg := 0.0
	while kg < free_kg - 1e-6:
		steps.append(kg / free_kg)
		kg += BALLAST_STEP_KG
	steps.append(1.0)
	return steps


# The hitch's holes from `low_m` to `top_m`, HITCH_STEP_M apart down from
# the top one, the lowest at `low_m` [m].
static func hitch_holes(low_m: float, top_m: float) -> PackedFloat64Array:
	var holes := PackedFloat64Array()
	var hole := top_m
	while hole > low_m + 1e-6:
		holes.append(hole)
		hole -= HITCH_STEP_M
	holes.append(low_m)
	holes.reverse()
	return holes


# The weights at `position` (0 rearmost, 1 foremost) of `free_kg`, in kg
# at the rear and the front: in the order the tractor and the slider run,
# the rear on the left.
static func ballast_words(position: float, free_kg: float) -> String:
	var front_kg := roundi(clampf(position, 0.0, 1.0) * free_kg)
	return Texts.t("%d kg rear · %d kg front") % [roundi(free_kg) - front_kg, front_kg]


# The hitch's hole the slider is at, from the top one down; 0 for the top
# hole (and a fixed hitch), so that a drawbar bought later raises it.
func _hitch_m() -> float:
	if not hitch_slider.visible:
		return 0.0
	var top := hitch_slider.end_value
	var hole := clampf(top - snappedf(top - hitch_slider.value, HITCH_STEP_M),
			hitch_slider.start_value, top)
	return 0.0 if hole >= top else hole


# The engine's screen over the pit board (`shown`), or the pit board: the
# pit board's panels are hidden under it, so a tap meant for the engine's
# screen does not reach them.
func show_engine_card(shown: bool) -> void:
	release_sliders()
	_engine_card.visible = shown
	for panel: Control in _pit_panels:
		panel.visible = not shown
	engine_button.visible = _has_engine_settings and not shown
	pull_button.text = DONE if shown else PULL


# The pull starts from the pit board only: on the engine's screen the same
# button is "Done", back to the pit board.
func _pull_or_done() -> void:
	if _engine_card.visible:
		show_engine_card(false)
	else:
		pull_requested.emit()


# One step back: from the engine's screen to the pit board, from there to
# the screen before.
func _go_back() -> void:
	if _engine_card.visible:
		show_engine_card(false)
	else:
		back_requested.emit()


# The engine card's sliders and the button that opens it, from
# TractorPullEvent.get_tuning(): only the settings the engine has.
func _show_engine_settings(tuning: Dictionary) -> void:
	var any := false
	var methanol: bool = tuning.get("methanol", false)
	for row: Array in [[fuel_curve_slider, "fuel_curve", "fuel_curve_share"],
			[wastegate_slider, "wastegate", "wastegate_share"],
			[water_slider, "water", "water_share"], [mixture_slider, "mixture", "mixture_share"],
			[map_slider, "map", "map_share"]]:
		var slider: TouchSlider = row[0]
		var has: bool = tuning.get(row[1], false)
		slider.visible = has
		# The water and the mixture share a row: the engine's own decides.
		if slider != (water_slider if methanol else mixture_slider):
			(slider.get_parent() as Control).modulate.a = 1.0 if has else 0.45
		slider.value = float(tuning.get(row[2], 0.0))
		slider.queue_redraw()
		any = any or has
	_show_water_row(methanol)
	_has_engine_settings = any
	show_engine_card(any and _engine_card.visible)
	# Each slider goes only to its steps, so it moves as finely as the part
	# allows. The settings as the session has them count as sent: one saved
	# off the steps goes to the nearest, and _process() sends that once.
	_sent_engine = _engine_values()
	_engine_steps = engine_steps(tuning)
	fuel_curve_slider.set_ticks(steps_between(-1.0, 1.0, _engine_steps.x))
	wastegate_slider.set_ticks(steps_between(0.0, 1.0, _engine_steps.y))
	water_slider.set_ticks(steps_between(0.0, 1.0, _engine_steps.z))
	map_slider.set_ticks(steps_between(0.0, 1.0, map_step(tuning)))
	mixture_slider.set_ticks(steps_between(0.0, 1.0, mixture_step(tuning)))


# The water's row's words, for the water or on methanol for the mixture.
func _show_water_row(methanol: bool) -> void:
	var words := ["MIXTURE", "rich", "lean",
			"Rich cools the engine, leaner burns better; too lean overheats it."] if methanol \
			else ["WATER", "its own", "most",
			"The right flow cools the charge air; too much drowns the engine."]
	for i in _water_row.size():
		_water_row[i].text = words[i]


func _engine_values() -> PackedFloat64Array:
	return PackedFloat64Array([fuel_curve_slider.value, wastegate_slider.value,
			water_slider.value, map_slider.value, mixture_slider.value])


# The mixture's step, of its share: 0.01 kg of fuel per kg of air.
static func mixture_step(tuning: Dictionary) -> float:
	var leanest := float(tuning.get("leanest_fuel_per_air", 0.0))
	return _step_of(MIXTURE_STEP, float(tuning.get("own_fuel_per_air", 0.0)) - leanest
			if leanest > 0.0 else 0.0)


# The custom map's step, of its share: 1 % more torque however much the
# sharpest adds.
static func map_step(tuning: Dictionary) -> float:
	return _step_of(MAP_STEP_PCT, float(tuning.get("map_torque_gain", 0.0)) * 100.0)


# The values from `from` to `to` a whole number of steps of about `step`
# apart, both ends among them: a range that is not a whole number of steps
# still reaches its ends.
static func steps_between(from: float, to: float, step: float) -> PackedFloat64Array:
	var count := maxi(roundi((to - from) / step), 1)
	var out := PackedFloat64Array()
	for i in count + 1:
		out.append(lerpf(from, to, float(i) / float(count)))
	return out


# The engine sliders' steps, of their shares (fuel curve, wastegate,
# water), from TractorPullEvent.get_tuning(): a step of 1 % of torque moved,
# 0.1 bar of cap and 1 g/s of water, however wide the part's range.
static func engine_steps(tuning: Dictionary) -> Vector3:
	# The fuel curve's share runs from -1 to 1, each end the tilt.
	var tilt_pct := float(tuning.get("fuel_curve_tilt", 0.0)) * 100.0
	var cap_range_bar := float(tuning.get("full_boost_bar", 0.0)) \
			- float(tuning.get("min_boost_cap_bar", 0.0))
	var water_range_g_s := float(tuning.get("max_water_g_s", 0.0)) \
			- float(tuning.get("own_water_g_s", 0.0))
	return Vector3(_step_of(FUEL_CURVE_STEP_PCT, tilt_pct),
			_step_of(WASTEGATE_STEP_BAR, cap_range_bar),
			_step_of(WATER_STEP_G_S, water_range_g_s))


static func _step_of(step: float, whole_range: float) -> float:
	return step / whole_range if whole_range > 0.0 else SHARE_STEP


# The engine screen's dyno (TractorPullEvent.get_tuning()'s engine_dyno):
# the power as set over the engine as it comes (dashed), zoomed to the
# speeds that pull, the band above its torque peak shaded; what the settings gain or
# lose at each speed; and the power at the band's low end, middle and top.
func _show_dyno(dyno: Dictionary) -> void:
	_dyno.visible = not dyno.is_empty()
	_dyno_legend.visible = _dyno.visible
	_gain.visible = _dyno.visible
	for tile: Label in _dyno_tiles:
		(tile.get_parent() as Control).visible = _dyno.visible
	if dyno.is_empty():
		return
	var built: PackedVector2Array = dyno["as_built"]["points"]
	var set: PackedVector2Array = dyno["set"]["points"]
	# The band shaded from the torque peak as set: below it the crew chief
	# reads a bog. The tiles at the band the fuel curve tilts over, as the
	# engine comes, so they stay put as a slider moves.
	var peak_rpm := float(dyno.get("peak_rpm", 0.0))
	var band_from_rpm := float(dyno.get("band_from_rpm", peak_rpm))
	var rated_rpm := float(dyno.get("rated_rpm", 0.0))
	var lowest_rpm := minf(peak_rpm, band_from_rpm)
	_dyno.rpm_from = lowest_rpm - DYNO_BELOW_PEAK_RPM if lowest_rpm > 0.0 else 0.0
	_dyno.band = Vector2(peak_rpm, rated_rpm)
	_gain.rpm_from = _dyno.rpm_from
	_dyno.show_curves([{"points": built, "colour": GarageArt.DIM, "dashed": true},
			{"points": set, "colour": GarageArt.ORANGE_LIGHT}])
	_gain.show_gain(built, set)
	_dyno_legend.text = dyno_words(dyno)
	var names := ["LOW END", "MIDDLE", "TOP END"]
	for i: int in _dyno_tiles.size():
		var rpm := lerpf(band_from_rpm, rated_rpm, i / 2.0)
		_dyno_tiles[i].text = tile_words(names[i], rpm, hp_at(built, rpm), hp_at(set, rpm))


static func dyno_words(dyno: Dictionary) -> String:
	var built := float(dyno["as_built"]["hp"])
	var set := float(dyno["set"]["hp"])
	return Texts.t("DYNO   as set %d hp (%+d)   - - as it comes %d hp") % [roundi(set),
			roundi(set - built), roundi(built)]


static func tile_words(name: String, rpm: float, built_hp: float, set_hp: float) -> String:
	return Texts.t("%s  %d rpm\n%d hp  (%+d)") % [Texts.t(name), roundi(rpm), roundi(set_hp),
			roundi(set_hp - built_hp)]


# A dyno's power at `rpm` [hp], between its points (rpm, kW).
static func hp_at(points: PackedVector2Array, rpm: float) -> float:
	for i in range(1, points.size()):
		if points[i].x >= rpm:
			var a := points[i - 1]
			var b := points[i]
			var t := clampf((rpm - a.x) / maxf(b.x - a.x, 1.0), 0.0, 1.0)
			return lerpf(a.y, b.y, t) * DynoChart.HP_PER_KW
	return points[points.size() - 1].y * DynoChart.HP_PER_KW if not points.is_empty() else 0.0


# The settings in words (TractorPullEvent.get_tuning()).
static func fuel_curve_words(tuning: Dictionary) -> String:
	if not tuning.get("fuel_curve", false):
		return "Fixed fuel curve"
	var share := float(tuning.get("fuel_curve_share", 0.0))
	var moved := roundi(absf(share) * float(tuning.get("fuel_curve_tilt", 0.0)) * 100.0)
	if moved == 0:
		return "Even"
	return (Texts.t("%d %% to the low end") if share < 0.0 else Texts.t("%d %% to the top end")) % moved


static func wastegate_words(tuning: Dictionary) -> String:
	if not tuning.get("wastegate", false):
		return "Fixed wastegate"
	var cap := float(tuning.get("boost_cap_bar", 0.0))
	if cap >= float(tuning.get("full_boost_bar", 0.0)) - 0.005:
		return Texts.t("Open, %s bar") % Texts.number(cap, 1)
	return Texts.t("Capped at %s bar") % Texts.number(cap, 1)


static func water_words(tuning: Dictionary) -> String:
	var flow := roundi(float(tuning.get("water_g_s", 0.0)))
	if not tuning.get("water", false):
		return Texts.t("Fixed pump, %d g/s") % flow
	if float(tuning.get("water_share", 0.0)) <= 0.0:
		return Texts.t("Its own %d g/s") % flow
	return "%d g/s" % flow


# The mixture as kilos of air a kilo of methanol burns in, as the pits say
# it (3.3 rich, 5 lean).
static func mixture_words(tuning: Dictionary) -> String:
	var air := 1.0 / maxf(float(tuning.get("fuel_per_air", 1.0)), 0.01)
	if not tuning.get("mixture", false):
		return Texts.t("Fixed, rich (%s : 1)") % Texts.number(air, 1)
	if float(tuning.get("mixture_share", 0.0)) <= 0.0:
		return Texts.t("Rich, %s : 1") % Texts.number(air, 1)
	return "%s : 1" % Texts.number(air, 1)


static func map_words(tuning: Dictionary) -> String:
	if not tuning.get("map", false):
		return "Map as it comes"
	var gain := roundi(float(tuning.get("map_gain_share", 0.0)) * 100.0)
	return "Soft, as it comes" if gain == 0 else Texts.t("+%d %% torque") % gain


# The chance of breaking the engine in the pulls the player may still pull
# this event (a pull-off while theirs may qualify) at its wear now and the boost as set, on the
# map as set and on the soft one (TractorPullEvent.get_tuning()): rounded
# to whole per cent, under 1 % as "under 1".
static func map_risk_words(tuning: Dictionary) -> String:
	if not tuning.get("map", false):
		return "A sharper map: more power, far more wear and risk."
	var chance := float(tuning.get("break_chance", 0.0))
	var soft := float(tuning.get("break_chance_soft", 0.0))
	if float(tuning.get("map_share", 0.0)) <= 0.0:
		return Texts.t("Risk of breaking it this event: %s") % risk_pct(soft)
	return Texts.t("Risk of breaking it this event: %s (soft map %s)") \
			% [risk_pct(chance), risk_pct(soft)]


static func risk_pct(chance: float) -> String:
	return Texts.t("under 1 %") if chance < 0.005 else "%d %%" % roundi(chance * 100.0)


# The engine's screen, over the pit board: the settings down the left, the
# dyno on the right; and the button that opens it.
func _make_engine_card() -> void:
	_engine_card = make_panel(_stage, Rect2(28, 84, 1224, 560), GarageArt.PANEL, 14)
	make_label(_engine_card, Rect2(18, 14, 700, 24), 17, GarageArt.TEXT).text = \
			"ENGINE SETTINGS: set for today's track"
	var about := [
		"The low end pulls through a heavy track, the top end runs a fast one.",
		"A cap on the boost: less power, far less wear.",
		"The right flow cools the charge air; too much drowns the engine.",
		"",
	]
	var rows := [["FUEL CURVE", fuel_curve_slider, -1.0, 1.0, "low end", "top end"],
			["WASTEGATE", wastegate_slider, 0.0, 1.0, "open", "capped"],
			["WATER", water_slider, 0.0, 1.0, "its own", "most"],
			["ENGINE MAP", map_slider, 0.0, 1.0, "soft", "sharpest"]]
	var values: Array[Label] = []
	for i: int in rows.size():
		var row: Array = rows[i]
		var box := make_panel(_engine_card, Rect2(14, ENGINE_ROWS_FROM + ENGINE_ROW_PITCH * i,
				420, ENGINE_ROW_HEIGHT), Color(0.07, 0.08, 0.1, 0.5), 10)
		box.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var title := make_label(box, Rect2(12, 6, 140, 20), 13, GarageArt.DIM)
		title.text = row[0]
		var value := make_label(box, Rect2(130, 2, 278, 30), 20, GarageArt.TEXT)
		value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		values.append(value)
		_add_engine_slider(box, row[1], row[2], row[3])
		var left := make_label(box, Rect2(12, 84, 396, 18), 13, GarageArt.DIM)
		left.text = row[4]
		var right := make_label(box, Rect2(12, 84, 396, 18), 13, GarageArt.DIM)
		right.text = row[5]
		right.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		var words := make_label(box, Rect2(12, 100, 396, 18), 12, GarageArt.DIM)
		words.text = about[i]
		if row[1] == map_slider:
			_map_risk = words
		if row[1] == water_slider:
			_add_engine_slider(box, mixture_slider, 0.0, 1.0)
			mixture_slider.visible = false
			_water_row = [title, left, right, words]
	_fuel_curve = values[0]
	_wastegate = values[1]
	_water = values[2]
	_map = values[3]
	# The engine on the dyno: as it comes, dashed, and as set; under it
	# what the settings gain or lose; then the band's three speeds.
	_dyno_legend = make_label(_engine_card, Rect2(452, 60, 756, 20), 14, GarageArt.TEXT)
	_dyno.zoom = true
	_dyno.position = Vector2(452, 84)
	_dyno.size = Vector2(756, 248)
	_engine_card.add_child(_dyno)
	make_label(_engine_card, Rect2(452, 338, 756, 18), 13, GarageArt.DIM).text = \
			"GAINED OR LOST against the engine as it comes"
	_gain.position = Vector2(452, 358)
	_gain.size = Vector2(756, 104)
	_engine_card.add_child(_gain)
	for i in 3:
		var tile := make_panel(_engine_card, Rect2(452 + 256 * i, 474, 244, 72),
				Color(0.07, 0.08, 0.1, 0.6), 10)
		var words := make_label(tile, Rect2(12, 6, 224, 60), 17, GarageArt.TEXT)
		_dyno_tiles.append(words)
	_engine_card.visible = false
	engine_button = make_button(_stage, "Engine ›", Rect2(ENGINE_BUTTON_AT, Vector2(186, 50)), 22)
	engine_button.icon = ENGINE_ICON
	engine_button.primary = true
	engine_button.visible = false
	engine_button.tapped.connect(func() -> void: show_engine_card(true))


func _add_engine_slider(box: Control, slider: TouchSlider, from: float, to: float) -> void:
	slider.colour = ENGINE_COLOUR
	slider.start_value = from
	slider.end_value = to
	slider.position = Vector2(12, 28)
	slider.size = Vector2(396, SLIDER_HEIGHT)
	slider.custom_minimum_size = slider.size
	box.add_child(slider)


func release_sliders() -> void:
	ballast_slider.release()
	pressure_slider.release()
	hitch_slider.release()
	fuel_curve_slider.release()
	wastegate_slider.release()
	water_slider.release()
	mixture_slider.release()
	map_slider.release()
	sled_slider.release()
	start_slider.release()
	track_screen.release_sliders()


func release_buttons() -> void:
	pull_button.release()
	back_button.release()
	lane_button.release()
	engine_button.release()
	track_screen.release_buttons()


# For a practice pull, the track picked (`track` and `track_name` as
# show_setup() takes them) with "‹" and "›" to pick another; the crew's
# report only for the event's own (`crew`, else {}).
func show_track_choice(track: Dictionary, track_name: String, crew: Dictionary) -> void:
	_track = track
	_track_label = track_name
	_crew = crew
	_track_heading.text = "TRACK"
	_track_name.size.x = 204.0
	for button: TouchButton in [track_back, track_on]:
		button.visible = true
		button.queue_redraw()
	_show_track(track, track_name)
	_show_crew(crew)


func _show_track(track: Dictionary, track_name: String) -> void:
	_track_name.text = track_name
	var grip := float(track.get("grip", 1.0))
	var kpa := float(track.get("cone_index_kpa", 1500.0))
	_grip_bar.size.x = 298.0 * clampf(inverse_lerp(GRIP_LOW, GRIP_HIGH, grip), 0.04, 1.0)
	_firm_bar.size.x = 298.0 * clampf(
			inverse_lerp(log(FIRM_LOW_KPA), log(FIRM_HIGH_KPA), log(maxf(kpa, 1.0))), 0.04, 1.0)
	_grip.text = "low" if grip < 1.0 else ("fair" if grip < 1.2 else
			("high" if grip < 1.33 else "very high"))
	_firm.text = "soft" if kpa < 1000.0 else ("firm" if kpa < 3000.0 else "hard")
	_track_tip = String(track.get("tip", ""))
	_show_tip()


# The crew chief's word before the pull: the track's tip, the gear that
# went furthest in the crew's trials with the tractor as it was brought,
# and, with the hitch in its lowest hole and the weights at least halfway,
# to raise it: the lowest hole takes the sled's pull off the rear tires,
# and on a heavy sled they spin out. With the weights further back a low
# hole keeps the nose down and may pay, and the holes above the lowest
# depend on the weights and the track: no tip. A hitch with one hole (the
# farm drawbar, before a higher one is bought) has nothing to raise.
func _show_tip() -> void:
	var words: Array[String] = []
	if not _track_tip.is_empty():
		words.append(Texts.t(_track_tip))
	if _crew_gear > 0:
		words.append(Texts.t("Try %s gear.") % Texts.ordinal(_crew_gear))
	if _hitch_low:
		words.append(Texts.t("Raise the hitch, or the tires spin."))
	_tip.text = Texts.t("Crew chief: \"%s\"") % " ".join(words) if not words.is_empty() else \
			"Set the weights, tires and hitch for the track."


# What the crew chief says now.
func tip_text() -> String:
	return _tip.text


# The lane as the crew found it, and the start slider from full left (its
# left end) to full right, at the player's start; the crew's own line
# marked on it.
func _show_crew(crew: Dictionary) -> void:
	_crew_gear = int(crew.get("gear", 0))
	_show_tip()
	_lane.show_report(crew)
	var max_m := float(crew.get("max_y_m", 0.0))
	start_slider.visible = max_m > 0.0
	start_slider.start_value = max_m
	start_slider.end_value = -max_m
	start_slider.value = float(crew.get("start_y_m", 0.0))
	var suggested := float(crew.get("suggested_y_m", 0.0))
	start_slider.set_band(suggested, suggested, suggested)
	_sent_start = start_y_m()
	_lane.show_start(_sent_start)
	_crew_y_m = suggested
	_start_note.text = _start_words(_sent_start)
	if crew.is_empty():
		_lane_note.text = ""
		return
	var hard := 0
	var weak := 0
	for spot: Dictionary in crew.get("spots", []):
		if spot.get("kind", "") == "hard":
			hard += 1
		else:
			weak += 1
	_lane_note.text = Texts.t("%d hard · %d weak · %s") % [hard, weak, Texts.t(_seen_words(crew))]


# How well the crew knows the lane, from what it has seen.
func _seen_words(crew: Dictionary) -> String:
	if crew.get("pull_off", false):
		return "well known"
	var seen := int(crew.get("pulls_seen", 0))
	return "a rough guess" if seen == 0 else ("well known" if seen >= 8 else "known better")


# Where the player starts the sled, and where the crew would.
func _start_words(y_m: float) -> String:
	if not start_slider.visible:
		return ""
	return Texts.t("Start %s; the crew says %s.") % [_side_words(y_m), _side_words(_crew_y_m)]


func _side_words(y_m: float) -> String:
	if absf(y_m) < START_STEP_M / 2.0:
		return Texts.t("in the middle")
	return (Texts.t("%s m left") if y_m > 0.0 else Texts.t("%s m right")) % Texts.number(absf(y_m), 1)




# A labelled bar on the track card; returns the label for its word.
func _scale_row(card: Panel, y: float, name_text: String, bar: ColorRect, colour: Color) -> Label:
	make_label(card, Rect2(16, y, 150, 22), 15, GarageArt.TEXT).text = name_text
	var word := make_label(card, Rect2(160, y, 154, 22), 15, colour)
	word.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	var track := ColorRect.new()
	track.color = GarageArt.LINE
	track.position = Vector2(16, y + 26)
	track.size = Vector2(298, 8)
	card.add_child(track)
	bar.color = colour
	bar.position = track.position
	bar.size = Vector2(150, 8)
	card.add_child(bar)
	return word


# A setting's panel: its heading and icon, its value in words (returned)
# and the slider with its ends named.
func _setting(rect: Rect2, heading: String, icon: String, slider: TouchSlider, colour: Color,
		start: String, end: String) -> Label:
	var panel := make_panel(_stage, rect, GarageArt.PANEL, 14)
	make_label(panel, Rect2(16, 12, 200, 20), 13, GarageArt.DIM).text = heading
	var art := Control.new()
	art.position = Vector2(rect.size.x - 44, 8)
	art.size = Vector2(30, 30)
	art.mouse_filter = Control.MOUSE_FILTER_IGNORE
	art.draw.connect(func() -> void:
		GarageArt.draw_icon(art, icon, art.size / 2.0, 26.0, colour))
	panel.add_child(art)
	var value := make_label(panel, Rect2(16, 38, rect.size.x - 32, 34), 22, GarageArt.TEXT)
	slider.colour = colour
	slider.position = Vector2(16, 86)
	slider.size = Vector2(rect.size.x - 32, SLIDER_HEIGHT)
	slider.custom_minimum_size = slider.size
	panel.add_child(slider)
	var ends := make_label(panel, Rect2(16, 152, rect.size.x - 32, 22), 13, GarageArt.DIM)
	ends.text = start
	var right := make_label(panel, Rect2(16, 152, rect.size.x - 32, 22), 13, GarageArt.DIM)
	right.text = end
	right.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	return value


# The pit board's panels, text and buttons; the track screen's too.
static func make_panel(parent: Control, rect: Rect2, colour: Color, corner: int) -> Panel:
	var panel := Panel.new()
	var style := StyleBoxFlat.new()
	style.bg_color = colour
	style.border_color = GarageArt.LINE
	style.set_border_width_all(1 if corner > 0 else 0)
	style.set_corner_radius_all(corner)
	panel.add_theme_stylebox_override("panel", style)
	panel.position = rect.position
	panel.size = rect.size
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(panel)
	return panel


static func make_label(parent: Control, rect: Rect2, font_size: int, colour: Color) -> Label:
	var label := Label.new()
	label.position = rect.position
	label.size = rect.size
	label.add_theme_font_size_override("font_size", font_size)
	label.add_theme_color_override("font_color", colour)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(label)
	return label


static func make_button(parent: Control, text: String, rect: Rect2, font_size: int) -> TouchButton:
	var button := TouchButton.new()
	button.text = text
	button.font_size = font_size
	button.fires_on_release = true
	button.rounded = true
	button.position = rect.position
	button.size = rect.size
	parent.add_child(button)
	return button
