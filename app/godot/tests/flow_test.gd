# The game's flow, played with simulated fingers on a practice season
# (tests/data: a light sled, so the reference tractor makes full pulls, and
# three rivals): the start screen with the first event, the settings from
# its gear and back, the garage (the start money spent, the prize money
# paid after the event, nothing to buy during it), the setup screen
# (the weights and the tire pressure slid by a finger, kept for the season),
# a practice pull and back, then the event's board filling in with the
# rivals' pulls, the player's pulls when they are due, each after the setup
# screen (no "again" there), and their decisions,
# the event's results, the season's standings, and the start screen with the next
# event; then the game launched again: the saved season continued, at the
# next event with the same standings, tuning and career, and a new season
# with the career carried over. Exits
# non-zero if a check fails (scripts/godot_test.sh runs it).
# With a directory after `--` it also saves a screenshot of each screen
# there (that needs a display, or Xvfb, and a renderer).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/flow_test.gd [-- /tmp/shots]
extends SceneTree

const CAREER := "res://tests/data/practice_career.toml"
# How many steps heavier than set the practice sled is asked for, to
# follow it to another track.
const PRACTICE_HEAVIER_STEPS := 2
const LADDER := "res://tests/data/practice_ladder.toml"
const SEED := 2026
# The test garage's start money (tests/data/practice_garage.toml).
const START_MONEY_EUR := 1000
const PULLERS := 4
const TAP_FINGER := 1
const THROTTLE_FINGER := 0
# The pulls run at this many times real time, to keep the test short; the
# session still steps at 1 ms (up to 100 steps a frame).
const TIME_SCALE := 4.0
# Long enough for a pull past the line and the pause before the result, at
# TIME_SCALE; and for a whole event.
const MAX_PULL_FRAMES := 2400
const MAX_EVENT_FRAMES := 20_000
# None there: the default settings, whatever this machine keeps.
const SETTINGS_PATH := "user://flow_test_settings.cfg"
const SAVE_PATH := "user://flow_test_season.toml"
const LOGS_DIR := "user://flow_test_logs"

var _pull: Node
var _failures := 0
var _shots := ""


func _initialize() -> void:
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("career_path", CAREER)
	_pull.set("season_seed", SEED)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SETTINGS_PATH))
	# Low graphics, as on a slow phone: the software renderer CI plays on
	# is too slow for anti-aliasing and shadows within the test's time.
	var low := GameSettings.new()
	low.graphics = Graphics.Level.LOW
	low.write(SETTINGS_PATH)
	_pull.set("settings_path", SETTINGS_PATH)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	_pull.set("save_path", SAVE_PATH)
	_pull.set("guide_path", "")
	_pull.set("logs_dir", LOGS_DIR)
	# Pulls from the start line: the whole turn is turn_test.gd's.
	_pull.set("whole_turn", false)
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_shots = args[0]
	root.add_child(_pull)
	_play.call_deferred()


# A new career: the garage's start money and nothing bought, in the game
# and in the save, at the start of a season.
func _check_new_career(event: TractorPullEvent, start: StartScreen, what: String) -> void:
	var fresh := event.get_garage()
	var nothing_bought := (fresh["upgrades"] as Array).all(
			func(u: Dictionary) -> bool: return int(u["level"]) == 0)
	_expect(start.visible and int(fresh["money_eur"]) == START_MONEY_EUR and nothing_bought
			and int(event.get_season().get("scored", -1)) == 0, "%s: %s" % [what, fresh])
	var saved := FileAccess.get_file_as_string(SAVE_PATH)
	var levels := RegEx.create_from_string("level = (\\d+)").search_all(saved)
	_expect(saved.contains("money_eur = %d\n" % START_MONEY_EUR) and not levels.is_empty()
			and levels.all(func(m: RegExMatch) -> bool: return m.get_string(1) == "0"),
			"%s, saved: %s" % [what, saved])


# More rows than fit: all of them in the list, which shows the newest; a
# table opens at its top.
func _check_board_scrolls(board: BoardScreen) -> void:
	var rows: Array[PackedStringArray] = []
	for i in 30:
		rows.append(PackedStringArray(["Puller %d" % i, "pull", "%d m" % i, ""]))
	board.visible = true
	board.set_rows(rows)
	await _frames(3)
	_expect(board.row_count() == 30 and board.at_end(), "every row, the newest in view")
	board.set_rows(rows, PackedInt32Array(), false)
	await _frames(3)
	_expect(not board.at_end(), "a table opens at its top")
	board.visible = false


# The TEST flag for a test pull; in a pull-off the chequered flag at the
# round's best so far (not a disqualified pull, not another round's).
func _check_officials_flags(venue: VenueView) -> void:
	var log: Array = [
		{"kind": "pull_off", "pull_off_round": 1, "reached_m": 96.5, "disqualified": false},
		{"kind": "pull_off", "pull_off_round": 1, "reached_m": 99.0, "disqualified": true},
		{"kind": "pull_off", "pull_off_round": 2, "reached_m": 98.0, "disqualified": false},
		{"kind": "competition", "pull_off_round": 0, "reached_m": 100.0, "disqualified": false},
	]
	_expect(is_equal_approx(_pull.best_in_pull_off(log, 1), 96.5)
			and _pull.best_in_pull_off(log, 0) < 0.0, "the pull-off round's best")
	venue.show_flags(true, 96.5)
	_expect(venue.test_flag_shown() and is_equal_approx(venue.best_flag_at_m(), 96.5),
			"the TEST flag and the chequered flag at 96.5 m")
	venue.show_flags(false, -1.0)
	_expect(not venue.test_flag_shown() and venue.best_flag_at_m() < 0.0, "no flags")


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _touch(finger: int, at: Vector2, pressed: bool) -> void:
	var event := InputEventScreenTouch.new()
	event.index = finger
	event.position = at
	event.pressed = pressed
	root.push_input(event, true)


func _drag(finger: int, at: Vector2) -> void:
	var event := InputEventScreenDrag.new()
	event.index = finger
	event.position = at
	root.push_input(event, true)


func _tap(control: Control) -> void:
	var at := control.get_global_rect().get_center()
	_touch(TAP_FINGER, at, true)
	_touch(TAP_FINGER, at, false)


# A screenshot named `name`, when asked for.
func _shot(name: String) -> void:
	if _shots.is_empty():
		return
	await _frames(3)
	var path := "%s/%s.png" % [_shots, name]
	root.get_texture().get_image().save_png(path)
	print("saved ", path)


# A finger slides `slider` from its middle to past its start end.
func _slide_to_start(slider: TouchSlider) -> void:
	var rect := slider.get_global_rect()
	_touch(TAP_FINGER, rect.get_center(), true)
	_drag(TAP_FINGER, Vector2(rect.position.x - 20.0, rect.get_center().y))
	_touch(TAP_FINGER, Vector2(rect.position.x - 20.0, rect.get_center().y), false)


# Drags a vertical slider past its bottom end.
func _slide_to_bottom(slider: TouchSlider) -> void:
	var rect := slider.get_global_rect()
	var below := Vector2(rect.get_center().x, rect.end.y + 20.0)
	_touch(TAP_FINGER, rect.get_center(), true)
	_drag(TAP_FINGER, below)
	_touch(TAP_FINGER, below, false)


func _frames(count: int) -> void:
	for i in count:
		await process_frame


# "Pull" on the pit board, and the pull loaded.
func _tap_pull(setup: SetupScreen) -> void:
	_tap(setup.pull_button)
	await _frames(1)
	for loading: LoadingScreen in root.find_children("*", "LoadingScreen", true, false):
		while loading.visible:
			await process_frame
	await _frames(1)


# Sixth gear and the hand throttle slid open, then the frames until the
# result screen shows; false if it never does.
func _drive_to_result(controls: DriveControls, result: ResultScreen) -> bool:
	for i in 6:
		_tap(controls.gear_up)
	var throttle := controls.throttle_slider.get_global_rect()
	var x := throttle.get_center().x
	_touch(THROTTLE_FINGER, Vector2(x, throttle.end.y - 1.0), true)
	_drag(THROTTLE_FINGER, Vector2(x, throttle.position.y - 10.0))
	_touch(THROTTLE_FINGER, Vector2(x, throttle.position.y - 10.0), false)
	for i in MAX_PULL_FRAMES:
		await process_frame
		if result.visible:
			return true
	return false


# The replay keeps the last 2 s of the wait for the flag, the pull and 3 s
# after it, and cuts between its trackside shots down the track.
func _check_replay_recording() -> void:
	var replay := PullReplay.new()
	const DT := 0.1
	for stage: String in ["to_the_sled", "waiting_for_the_flag", "pulling", "parked"]:
		for i in 50 if stage != "pulling" else 100:
			replay.record({"stage": stage, "tractor_x_m": 0.0}, DT)
	_expect(replay.has_pull() and absf(replay.length_s()
			- (PullReplay.BEFORE_FLAG_S + 10.0 + PullReplay.AFTER_END_S)) <= DT + 0.001,
			"the replay from just before the flag to just after the pull: %.1f s"
			% replay.length_s())
	var backed_off := PullReplay.new()
	for stage: String in ["waiting_for_the_flag", "taking_up_slack"]:
		backed_off.record({"stage": stage}, DT)
	_expect(not backed_off.has_pull() and backed_off.length_s() == 0.0,
			"no replay before the flag")
	# On a pull past the line the head-on camera stays ahead of the tractor.
	var far: Vector3 = PullReplay.shot({"stage": "pulling", "tractor_x_m": 118.0}, 100.0,
			9.0)["from"]
	_expect(far.x >= 118.0 + PullReplay.HEAD_ON_AHEAD_M, "head-on ahead of the tractor: %s" % far)
	var names: Array[String] = []
	for x_m: float in [5.0, 40.0, 90.0]:
		names.append(PullReplay.shot({"stage": "pulling", "tractor_x_m": x_m}, 100.0, 9.0)["name"])
	names.append(PullReplay.shot({"stage": "parked", "sled_x_m": 60.0}, 100.0, 9.0)["name"])
	_expect(names == ["launch", "alongside", "head_on", "end"], "the replay's shots: %s" % [names])
	# The last metres before the stop, and the stop, from beside it; the
	# launch zoomed in tight on the wheels, wider as the tractor comes on.
	var finish := PullReplay.shot({"stage": "pulling", "tractor_x_m": 60.0}, 100.0, 9.0, 63.0)
	var stopped := PullReplay.shot({"stage": "parked", "tractor_x_m": 63.0}, 100.0, 9.0, 63.0)
	_expect(finish["name"] == "finish" and stopped["name"] == "finish",
			"the finish shot over the last metres: %s, %s" % [finish["name"], stopped["name"]])
	var start := PullReplay.shot({"stage": "pulling", "tractor_x_m": 0.0}, 100.0, 9.0, 90.0)
	var later := PullReplay.shot({"stage": "pulling", "tractor_x_m": 15.0}, 100.0, 9.0, 90.0)
	_expect(float(start["fov"]) < 25.0 and float(start["fov"]) < float(later["fov"]),
			"the launch zoomed in on the wheels: %.0f°, then %.0f°" % [start["fov"], later["fov"]])


# The result's Replay: the pull again from beside the track, over by
# itself or by "Back", then the result again.
func _check_replay(result: ResultScreen) -> void:
	var overlay: ReplayOverlay = _pull.get("replay_overlay")
	var tractor: Node3D = _pull.get("tractor_view")
	var parked_at := tractor.global_position
	_expect(result.replay_button.visible, "a replay of the pull offered")
	var marks: TrackMarks = _pull.get("track_marks")
	var pulled_marks := marks.point_counts()
	_tap(result.replay_button)
	await _frames(2)
	_expect(marks.point_counts().x < pulled_marks.x / 4,
			"the replay lays the track's marks as it plays: %s of %s"
			% [marks.point_counts(), pulled_marks])
	_expect(_pull.get("screen") == _pull.Screen.REPLAY and overlay.visible
			and not result.visible, "the replay over the result")
	var replay: PullReplay = _pull.get("replay")
	var moved := false
	var shots := {}
	for i in MAX_PULL_FRAMES:
		await process_frame
		if result.visible:
			break
		moved = moved or tractor.global_position.distance_to(parked_at) > 5.0
		var snapshot: Dictionary = _pull.get("_snapshot")
		shots[PullReplay.shot(snapshot, 100.0, 9.0)["name"]] = true
	_expect(result.visible and _pull.get("screen") == _pull.Screen.RESULT,
			"the result again once the replay is over (%.1f s)" % replay.length_s())
	_expect(moved, "the replay shows the tractor pulling, away from its bay")
	_expect(marks.point_counts().x > 0, "the marks laid again: %s" % marks.point_counts())
	_expect(shots.has("launch") and shots.has("alongside"),
			"the replay's trackside shots: %s" % [shots.keys()])
	_expect(tractor.global_position.distance_to(parked_at) < 0.5,
			"back in its bay after the replay")
	var replayed_marks := marks.point_counts()
	_tap(result.replay_button)
	await _frames(5)
	_tap(overlay.back_button)
	await _frames(2)
	_expect(result.visible and not overlay.visible, "Back: the result again")
	_expect(marks.point_counts() == replayed_marks,
			"Back mid-replay: the pull's marks all laid: %s of %s"
			% [marks.point_counts(), replayed_marks])


# The result's Log: not on the standard class's tractor (no data logger)
# unless the settings' debug line is on; then the pull's data log, a
# sample every 50 ms, and "Back" to the result. The chart's traces in
# their units.
func _check_log(result: ResultScreen) -> void:
	_expect(not result.log_button.visible, "no data logger on the standard class's tractor")
	_expect(result.save_button.visible and result.save_button.icon == "save",
			"without a data logger, a floppy disk saves the pull")
	await _check_save(result, result.save_button)
	await _check_report(result, result.report_button)
	var hud: Hud = _pull.get("hud")
	hud.debug = true
	_expect(_pull.call("has_data_logger"), "the debug line offers the log")
	hud.debug = false
	_pull.call("_show_log")
	await _frames(2)
	var screen: LogScreen = _pull.get("log_screen")
	_expect(screen.visible and not result.visible, "the log over the result")
	var data: Dictionary = _pull.get("_pull_log")
	var samples := LogChart.sample_count(data)
	var time_s: PackedFloat32Array = data.get("time_s", PackedFloat32Array())
	_expect(samples > 20 and absf(time_s[1] - time_s[0] - 0.05) < 0.001,
			"a sample every 50 ms: %d samples" % samples)
	var wheels := LogChart.values(data, "wheel_kmh")
	var ground := LogChart.values(data, "ground_kmh")
	var spun := false
	for i in samples:
		spun = spun or wheels[i] > ground[i] + 1.0
	_expect(spun, "the wheels turn faster than the ground at times")
	for i in LogChart.PAGES.size():
		if not LogChart.shown(i, data):
			var p: Dictionary = LogChart.PAGES[i]
			_expect(not screen.page_buttons[i].visible and (
					p.get("wears", false) and not bool(data.get("engine_wears", true))
					or p.get("water", false) and not bool(data.get("water_adjustable", true))
					or p.get("mixture", false) and not bool(data.get("mixture_adjustable", true))),
					"the Wear page only for an engine that wears, the Water page for one with a "
					+ "pump, the Mixture page for one with a mixture to set")
			continue
		_tap(screen.page_buttons[i])
		await _frames(1)
		_expect(screen.chart.page == i and screen.page_buttons[i].selected, "the log's page %d" % i)
	_expect(screen.find_children("*", "Label", true, false).any(
			func(l: Label) -> bool: return l.text.begins_with("Crew chief: ")),
			"the crew chief's reading under the chart")
	_expect(data.has("fuel_curve") and data.has("water") and data.has("rated_omega_rad_s"),
			"the log has what the crew chief reads it with")
	var tuned: Dictionary = (_pull.get("event") as TractorPullEvent).get_tuning()
	_expect(float(data["fuel_curve"]) == float(tuned.get("fuel_curve_share", 0.0))
			and float(data["water"]) == float(tuned.get("water_share", 0.0)),
			"the log keeps the settings as set, not whether the engine has them: %s / %s"
			% [data["fuel_curve"], tuned])
	_expect(screen.back_button.get_parent() == screen.save_button.get_parent()
			and screen.back_button.position.x < screen.save_button.position.x
			and screen.back_button.position.y == screen.save_button.position.y
			and screen.save_button.icon == "save" and screen.save_button.text.is_empty()
			and not screen.page_buttons[0].get_parent().is_ancestor_of(screen.back_button),
			"Back in the top left, the save icon in the top right, apart from the pages")
	_tap(screen.axis_button)
	await _frames(1)
	_expect(screen.chart.by_time, "the log against the time")
	_expect(screen.previous_button.visible == screen.chart.has_previous()
			and screen.chart.show_previous and screen.previous_button.selected,
			"the pull before shown, its toggle where there is one")
	screen.set_show_previous(false)
	_expect(not screen.chart.show_previous and not screen.previous_button.selected,
			"the pull before hidden")
	screen.set_show_previous(true)
	await _shot("3_log")
	# With a pull before (this one, as a stand-in): its toggle shows, lit.
	screen.show_log("Pull · with the pull before", data, data)
	await _frames(1)
	_expect(screen.previous_button.visible and screen.previous_button.selected,
			"the Previous toggle where there is a pull before")
	await _shot("3_log_previous")
	await _check_save(screen, screen.save_button)
	await _check_report(screen, screen.report_button)
	await _shot("3_log_report")
	_tap(screen.back_button)
	await _frames(2)
	_expect(result.visible and not screen.visible, "Back: the result again")
	# The traces from the SI channels.
	var one := {"time_s": PackedFloat32Array([0.05]), "pulled_m": PackedFloat32Array([1.0]),
			"wheel_speed_m_s": PackedFloat32Array([20.0]),
			"ground_speed_m_s": PackedFloat32Array([10.0]),
			"slip_ratio": PackedFloat32Array([0.5]), "engine_omega_rad_s": PackedFloat32Array([TAU * 50.0]),
			"engine_power_w": PackedFloat32Array([735.49875 * 1000.0]),
			"drawbar_power_w": PackedFloat32Array([0.0]), "boost_pa": PackedFloat32Array([300000.0]),
			"front_axle_load_n": PackedFloat32Array([1000.0]),
			"rear_axle_load_n": PackedFloat32Array([9000.0]),
			"wheelie_bar_load_n": PackedFloat32Array([0.0]), "pitch_rad": PackedFloat32Array([PI / 36.0]),
			"throttle": PackedFloat32Array([0.8]), "clutch_pedal": PackedFloat32Array([0.25]),
			"pull_wear": PackedFloat32Array([0.012]), "tractor_weight_n": 10000.0}
	var expected := {"wheel_kmh": 72.0, "ground_kmh": 36.0, "slip_pct": 50.0, "rpm": 3000.0,
			"engine_hp": 1000.0, "boost_bar": 3.0, "front_pct": 10.0, "rear_pct": 90.0,
			"pitch_deg": 5.0, "throttle_pct": 80.0, "clutch_pct": 75.0, "wear_pct": 1.2}
	for trace: String in expected:
		var got: float = LogChart.values(one, trace)[0]
		_expect(absf(got - float(expected[trace])) < 0.01 * maxf(1.0, absf(float(expected[trace]))),
				"the log's %s: %f" % [trace, got])
	_check_crew_reading()
	_check_log_store()


# The crew chief's reading (U-35): an engine at its governor all the pull,
# its fuel curve even, gets the top end to try; in words, with the advice
# only where the level advises.
func _check_crew_reading() -> void:
	var pulled := PackedFloat32Array()
	var omega := PackedFloat32Array()
	for m in 81:
		pulled.append(float(m))
		omega.append(300.0)
	var governed := {"pulled_m": pulled, "engine_omega_rad_s": omega, "rated_omega_rad_s": 300.0,
			"fuel_curve_adjustable": true, "fuel_curve": 0.0, "water_adjustable": false,
			"water": 0.0}
	var reading := TractorPullRun.read_log(governed, _pull.get("log_reading_path"))
	var marks: Array = reading.get("marks", [])
	_expect(String(reading.get("error", "?")).is_empty() and marks.size() == 1
			and marks[0]["sight"] == "governor" and marks[0]["advice"] == "top_end",
			"the crew chief reads the governor: %s" % reading)
	var bad := TractorPullRun.read_log(governed, "res://data/crew/missing.toml")
	_expect(String(bad.get("error", "")).contains("missing.toml"),
			"a missing reading file names it: %s" % bad)
	# On methanol: the charge air over the engine's limit all the way.
	var hot := PackedFloat32Array()
	hot.resize(81)
	hot.fill(530.0)
	var rich := PackedFloat32Array()
	rich.resize(81)
	rich.fill(0.99)
	var lean := governed.duplicate(true)
	lean.merge({"rated_omega_rad_s": 350.0, "fuel_curve_adjustable": false, "charge_air_k": hot,
			"drowned_share": rich, "methanol": true, "mixture_adjustable": true, "mixture": 1.0,
			"richer_than_best": false, "heat_limit_k": 508.0, "stages": 3, "stage_1_pa": hot,
			"stage_2_pa": hot}, true)
	var lean_marks: Array = TractorPullRun.read_log(lean, _pull.get("log_reading_path")) \
			.get("marks", [])
	_expect(lean_marks.size() == 1 and lean_marks[0]["sight"] == "lean"
			and lean_marks[0]["advice"] == "richer"
			and LogScreen.crew_words(lean_marks, true).contains("richer mixture"),
			"the crew chief reads a lean mixture: %s" % [lean_marks])
	var mixture_page := LogChart.PAGES.find_custom(
			func(p: Dictionary) -> bool: return p["name"] == "Mixture")
	var turbo_page := LogChart.PAGES.find_custom(
			func(p: Dictionary) -> bool: return p["name"] == "Turbo")
	_expect(LogChart.shown(mixture_page, lean) and not LogChart.shown(mixture_page, governed)
			and LogChart.left_traces(turbo_page, lean).size() == 3
			and LogChart.left_traces(turbo_page, governed).size() == 1,
			"the Mixture page and each stage's pressure only for an engine that has them")
	var words := LogScreen.crew_words([{"sight": "bog", "from_m": 51.2, "to_m": 69.0,
			"advice": "low_end"}], true)
	_expect(words.contains("51 m") and words.contains("low end"), "the bog in words: " + words)
	_expect(not LogScreen.crew_words(marks, false).contains("Try"),
			"no advice at a level that does not advise")
	_expect(LogScreen.crew_words([], true).contains("nothing"), "nothing to change")


# The last log on a track kept between games (LogStore): the same channels
# back, as packed arrays.
func _check_log_store() -> void:
	var data := {"pulled_m": PackedFloat32Array([0.5, 1.5]), "gear": PackedInt32Array([3, 4]),
			"rated_omega_rad_s": 300.0}
	var key := LogStore.key("Class", {"name": "a track"})
	_expect(key != LogStore.key("Class", {"name": "another track"})
			and key != LogStore.key("Other class", {"name": "a track"}),
			"a log's key is its class and track")
	LogStore.store(key, data, LOGS_DIR)
	var back := LogStore.fetch(key, LOGS_DIR)
	_expect(back.get("pulled_m") is PackedFloat32Array and back.get("gear") is PackedInt32Array
			and (back["pulled_m"] as PackedFloat32Array) == data["pulled_m"]
			and float(back.get("rated_omega_rad_s", 0.0)) == 300.0, "a kept log back: %s" % back)
	_expect(LogStore.fetch("none", LOGS_DIR).is_empty(), "no log kept: none")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(LogStore.path_of(key, LOGS_DIR)))


# The log's Save: one JSON file with everything to study the pull again:
# the setup as the run had it, every frame's controls, the result and its
# hash, and the log.
func _check_save(screen: Control, button: TouchButton) -> void:
	_tap(button)
	await _frames(1)
	var label := screen.find_children("*", "Label", true, false)
	var saved := ""
	for l: Label in label:
		if l.text.begins_with("Saved to "):
			saved = l.text.trim_prefix("Saved to ")
	_expect(not saved.is_empty() and FileAccess.file_exists(saved), "the pull saved: %s" % saved)
	if saved.is_empty():
		return
	# On Android the game's own folder is out of the player's reach: only
	# Downloads, and without it the storage permission is asked for.
	_expect(RunSave.folders("/sdcard/Download", true) == PackedStringArray(
			["/sdcard/Download/TractorPulling"]), "Android saves only to Downloads")
	_expect(RunSave.folders("/home/me/Downloads", false) == PackedStringArray(
			["/home/me/Downloads/TractorPulling", RunSave.FALLBACK_DIR]),
			"elsewhere the game's own folder if Downloads fails")
	_expect(RunSave.describe(RunSave.PERMISSION_ASKED).begins_with("Not saved: allow"),
			"the player is asked to allow file access and save again")
	var json := JSON.new()
	_expect(json.parse(FileAccess.get_file_as_string(saved)) == OK, "the save is JSON")
	var data: Dictionary = json.data
	var run: TractorPullRun = _pull.get("run")
	_expect(data.get("format", "") == RunSave.FORMAT and int(data.get("version", 0)) == 1,
			"the save's format: %s %s" % [data.get("format"), data.get("version")])
	_expect(String(data.get("state_hash", "")) == run.get_state_hash() and
			not String(data["state_hash"]).is_empty(), "the save's hash is the run's")
	var setup: Dictionary = data.get("setup", {})
	for part: String in ["tractor", "sled", "ground", "rules", "layout"]:
		_expect(setup.has(part), "the save's setup has the %s" % part)
	var engine: Dictionary = setup.get("tractor", {}).get("engine", {})
	_expect((engine.get("full_load_torque_nm_by_omega_rad_s", {}).get("y", []) as Array).size() >= 2,
			"the save has the engine's torque curve")
	var frames: Dictionary = data.get("frames", {})
	var elapsed: Array = frames.get("elapsed_ns", [])
	_expect(elapsed.size() > 100 and (frames.get("throttle", []) as Array).size() == elapsed.size(),
			"the save has every frame's controls: %d" % elapsed.size())
	var saved_log: Dictionary = data.get("log", {})
	_expect((saved_log.get("time_s", []) as Array).size() == LogChart.sample_count(_pull.get("_pull_log")),
			"the save has the whole log")
	_expect(not String(data.get("context", {}).get("class_name", "")).is_empty(),
			"the save says which class: %s" % data.get("context", {}).get("class_name", ""))
	# Kept with TP_KEEP_SAVE set, to try scripts/run_summary.py on it.
	if not OS.has_environment("TP_KEEP_SAVE"):
		DirAccess.remove_absolute(saved)


func _play() -> void:
	Engine.time_scale = TIME_SCALE
	await _frames(2)
	var run: TractorPullRun = _pull.get("run")
	var event: TractorPullEvent = _pull.get("event")
	var controls: DriveControls = _pull.get("controls")
	var start: StartScreen = _pull.get("start_screen")
	var board: BoardScreen = _pull.get("board")
	var result: ResultScreen = _pull.get("result_screen")
	var hud: Hud = _pull.get("hud")
	var setup: SetupScreen = _pull.get("setup_screen")

	_check_replay_recording()
	await _check_public_settings()
	# How a pull reads: a full pull as the event judges it; a test pull
	# that moved the line to 110 m counts its distance.
	_expect(EventTexts.reach({"disqualified": false, "full_pull": true, "reached_m": 101.0,
			"full_pull_m": 100.0}) == "FULL PULL", "a full pull")
	_expect(EventTexts.reach({"disqualified": false, "full_pull": false, "reached_m": 104.0,
			"full_pull_m": 110.0}) == "104.00 m", "a test pull that moved the line")
	_expect(EventTexts.reach({"disqualified": false, "full_pull": false, "reached_m": 95.5,
			"full_pull_m": 100.0}) == "95.50 m", "a pull short of the line")
	# The standings show each pull-off round, and say "full pull" only for
	# one.
	var two_rounds := EventTexts.standing_row({"place": 1, "name": "Henk", "disqualified": false,
			"full_pull": false, "distance_m": 96.0, "pull_off_rounds": 2,
			"pull_off_distances_m": PackedFloat64Array([120.0, 98.5]), "points": 20})
	_expect(two_rounds[2] == "96.00 m, pull-off 1: 120.00 m, pull-off 2: 98.50 m",
			"both pull-offs in the standings: %s" % two_rounds[2])
	_expect(two_rounds[3] == "20 points", "the place's points in the results: %s" % two_rounds[3])
	# Who left the event: DNS before hooking on, DNF after; in the pull-off
	# after the main round's result.
	var dns := EventTexts.standing_row({"place": 4, "name": "Jan", "disqualified": false,
			"full_pull": false, "distance_m": 0.0, "withdrawn": true, "did_not_start": true,
			"points": 0})
	var dnf := EventTexts.standing_row({"place": 4, "name": "Jan", "disqualified": false,
			"full_pull": false, "distance_m": 0.0, "withdrawn": true, "points": 14})
	var left_pull_off := EventTexts.standing_row({"place": 3, "name": "Jan",
			"disqualified": false, "full_pull": true, "distance_m": 100.0, "withdrawn": true,
			"made_pull_off": true, "points": 15})
	_expect(dns[2] == "DNS" and dns[3] == "0 points" and dnf[2] == "DNF"
			and left_pull_off[2] == "full pull, pull-off DNF",
			"leaving in the standings: %s, %s, %s" % [dns[2], dnf[2], left_pull_off[2]])
	_expect(EventTexts.log_row({"puller": 0, "name": "You", "kind": "competition",
			"pull_off_round": 0, "reached_m": 0.0, "disqualified": false, "full_pull": false,
			"withdrew": true})[2] == "left the event", "leaving on the board")
	_expect(EventTexts.season_prize(2250, 1).ends_with(" for the title.")
			and EventTexts.season_prize(1060, 8).ends_with(" for your 8th place.")
			and EventTexts.season_prize(0, 3) == "",
			"the season prize's words: %s, %s" % [EventTexts.season_prize(2250, 1),
			EventTexts.season_prize(1060, 8)])
	_expect(Texts.ordinal(1) == "1st" and Texts.ordinal(2) == "2nd"
			and Texts.ordinal(12) == "12th" and Texts.ordinal(23) == "23rd",
			"places in words")
	# The board's bold rows: the main round's best four as they count (a
	# re-pull replaces the test pull) and the best of the pull-off under way.
	var log := [
		{"puller": 1, "kind": "test", "reached_m": 99.0, "disqualified": false},
		{"puller": 2, "kind": "competition", "reached_m": 85.0, "disqualified": false},
		{"deciding": 1, "keep": false},
		{"puller": 3, "kind": "competition", "reached_m": 92.0, "disqualified": false},
		{"puller": 4, "kind": "competition", "reached_m": 70.0, "disqualified": false},
		{"puller": 5, "kind": "competition", "reached_m": 88.0, "disqualified": true},
		{"puller": 6, "kind": "competition", "reached_m": 81.0, "disqualified": false},
		{"puller": 1, "kind": "repull", "reached_m": 90.0, "disqualified": false},
		{"puller": 3, "kind": "pull_off", "pull_off_round": 1, "reached_m": 91.0,
				"disqualified": false},
		{"puller": 1, "kind": "pull_off", "pull_off_round": 1, "reached_m": 93.5,
				"disqualified": false},
	]
	# The boards list every puller, however many: fifteen, the player 12th.
	var field: Array = []
	for i in 15:
		var puller := 0 if i == 11 else i + 1
		field.append({"place": i + 1, "puller": puller, "name": "P%d" % puller,
				"disqualified": false, "full_pull": false, "distance_m": 99.0 - i,
				"pull_off_rounds": 0, "points": 15 - i, "wins": 0})
	_expect(EventTexts.standing_rows(field).size() == 15
			and EventTexts.season_rows(field).size() == 15
			and EventTexts.player_rows(field) == PackedInt32Array([11]),
			"every puller on the boards, the player's row marked")
	field[0]["pull_off_distances_m"] = PackedFloat64Array([91.0, 93.5])
	var short := EventTexts.short_standing_rows(field)
	_expect(short.size() == 15 and short[0] == PackedStringArray(["1.", "P1", "93.50 m"])
			and short[1] == PackedStringArray(["2.", "P2", "98.00 m"]),
			"in short, each puller's last pull: %s" % [short.slice(0, 2)])
	var bold := EventTexts.leading_rows(log, 4)
	bold.sort()
	_expect(bold == PackedInt32Array([1, 3, 6, 7, 9]), "the bold rows: %s" % bold)
	# A guest: marked by name, no points, and in bold only past the
	# competitors' last pull-off place.
	var guest := EventTexts.standing_row({"place": 1, "name": "Rik", "guest": true,
			"disqualified": false, "full_pull": false, "distance_m": 96.0, "points": 0})
	_expect(guest[1] == "Rik (guest)" and guest[3] == "guest", "a guest's row: %s" % guest)
	var with_guests := [
		{"puller": 0, "kind": "test", "reached_m": 95.0, "disqualified": false},
		{"puller": 1, "kind": "competition", "reached_m": 94.0, "disqualified": false},
		{"puller": 5, "kind": "competition", "reached_m": 99.0, "disqualified": false,
				"guest": true},
		{"puller": 2, "kind": "competition", "reached_m": 93.0, "disqualified": false},
		{"puller": 6, "kind": "competition", "reached_m": 91.0, "disqualified": false,
				"guest": true},
		{"puller": 3, "kind": "competition", "reached_m": 92.0, "disqualified": false},
		{"puller": 4, "kind": "competition", "reached_m": 80.0, "disqualified": false},
	]
	var bold_guests := EventTexts.leading_rows(with_guests, 4)
	bold_guests.sort()
	_expect(bold_guests == PackedInt32Array([0, 1, 2, 3, 5]),
			"the competitors' four and the guest past them: %s" % bold_guests)

	# The start screen: the season's first event, started behind it.
	var info := event.get_event()
	_expect(start.visible and not hud.visible and not controls.visible, "the start screen")
	_expect(info.get("index", -1) == 0 and info.get("count", 0) == 2
			and info.get("pullers", 0) == PULLERS, "the first event: %s" % info)
	_expect(info.get("name", "") == "Practice, watered start", "its name: %s" % info)
	await _shot("1_start")
	# The development keys belong to a pull: R (pull again) does nothing here.
	var r := InputEventKey.new()
	r.keycode = KEY_R
	r.pressed = true
	root.push_input(r, true)
	await _frames(2)
	_expect(start.visible and not controls.visible, "R on the start screen does nothing")

	# The settings, from the gear, and back.
	var settings: SettingsScreen = _pull.get("settings_screen")
	_tap(start.settings_button)
	await _frames(2)
	_expect(settings.visible and settings.easy_button.selected and settings.slider_button.selected,
			"the settings, as default")
	await _shot("1a_settings")
	_tap(settings.back_button)
	await _frames(2)
	_expect(start.visible and not settings.visible, "back from the settings")

	# The garage: the workshop shows a pin for the powershift and one for
	# the pump choice. The powershift's screen buys its second level once
	# with the start money; then it is at its top. Then the spare pump,
	# which is fitted, taken off and fitted again for nothing.
	var garage: GarageScreen = _pull.get("garage_screen")
	_tap(start.garage_button)
	await _frames(2)
	var stock := event.get_garage()
	_expect(garage.visible and garage.view == GarageScreen.View.WORKSHOP
			and int(stock["money_eur"]) == START_MONEY_EUR and stock["can_buy"]
			and garage.upgrade_pins.size() == 1 and garage.choice_pins.size() == 1
			and garage.upgrade_pins[0].affordable and garage.back_button.visible,
			"the workshop: %s" % stock)
	await _shot("1c_garage")
	_tap(garage.upgrade_pins[0])
	await _frames(2)
	_expect(garage.view == GarageScreen.View.UPGRADE and garage.buy_button.visible
			and not garage.buy_button.disabled and garage.back_button.visible,
			"the powershift's screen")
	await _shot("1c_garage_part")
	_tap(garage.buy_button)
	await _frames(2)
	var bought := event.get_garage()
	var powershift: Dictionary = bought["upgrades"][0]
	_expect(int(bought["money_eur"]) == 400 and int(powershift["level"]) == 1
			and not bought["fully_upgraded"] and not garage.buy_button.visible
			and garage.view == GarageScreen.View.UPGRADE,
			"bought the powershift: %s" % bought)
	_expect(event.buy_upgrade(0) == "top level", "nothing more to buy")
	_tap(garage.back_button)
	await _frames(2)
	_expect(garage.view == GarageScreen.View.WORKSHOP and garage.upgrade_pins[0].complete,
			"back in the workshop, the powershift complete")
	await _check_garage_choice(event, garage)
	await _check_garage_engine(event, garage)
	await _check_board_scrolls(_pull.get("board"))
	_check_officials_flags(_pull.get("venue_view"))
	garage.show_garage(event.get_garage())
	_tap(garage.back_button)
	await _frames(2)
	_tap(garage.back_button)
	await _frames(2)
	_expect(start.visible and not garage.visible, "back from the garage")

	# The setup screen first: the tractor as built (its hitch set per pull
	# from its lowest hole, 0.40 m, to its own drawbar's 0.50 m, in the top
	# hole; its weights halfway, to the nearest 15 kg weight), then the
	# weights slid to the rear and the tires softened, which the season
	# keeps. "Back" returns to the start screen.
	_tap(start.practice_button)
	await _frames(2)
	var built := event.get_tuning()
	var free_kg := float(built["ballast_kg"])
	var halfway := float(built["ballast_position"])
	_expect(setup.visible and setup.ballast_slider.visible and setup.pressure_slider.visible
			and setup.hitch_slider.visible and is_equal_approx(float(built["hitch_m"]), 0.5)
			and absf(halfway - 0.5) * free_kg <= SetupScreen.BALLAST_STEP_KG / 2.0
			and is_equal_approx(halfway, setup.ballast_slider.snapped_value(halfway))
			and is_equal_approx(float(built["pressure_bar"]), 0.8), "set up as built: %s" % built)
	_check_steps(setup, free_kg)
	_slide_to_start(setup.ballast_slider)
	_slide_to_start(setup.pressure_slider)
	await _frames(2)
	var tuned := event.get_tuning()
	_expect(float(tuned["ballast_position"]) == 0.0
			and float(tuned["rear_share"]) > float(built["rear_share"])
			and is_equal_approx(float(tuned["pressure_bar"]), float(tuned["min_bar"])),
			"the weights to the rear, the tires soft: %s" % tuned)
	# The lane as the crew walked it, and the start: the slider's left end
	# puts the sled at full left, as far as the lane allows; then back to
	# the middle.
	var crew := event.get_crew_report()
	var max_y := float(crew.get("max_y_m", 0.0))
	var seen := int(crew.get("pulls_seen", -1))
	_expect(setup.start_slider.visible and max_y > 2.0 and crew.has("spots") and seen >= 0
			and is_equal_approx(float(crew.get("uncertainty", 0.0)), 1.0 / (1.0 + 0.25 * seen)),
			"the crew's report: %s" % crew)
	_slide_to_start(setup.start_slider)
	await _frames(2)
	var left := float(event.get_crew_report().get("start_y_m", 0.0))
	_expect(is_equal_approx(left, clampf(snappedf(max_y, SetupScreen.START_STEP_M), -max_y, max_y)),
			"the sled at full left: %f of %f" % [left, max_y])
	await _shot("1b_setup")
	await _check_track_screen(setup, event)
	setup.start_slider.value = 0.0
	await _frames(2)
	_expect(float(event.get_crew_report().get("start_y_m", 1.0)) == 0.0, "the sled back in the middle")
	_check_hitch_slider(setup)
	_check_crew_tip(setup, event)
	await _check_engine_card(setup, event)
	_tap(setup.back_button)
	await _frames(2)
	_expect(start.visible and not setup.visible, "back to the start screen")

	# A practice pull, with "again" and "menu", and back to the start. The
	# pit board sets the practice sled in the operator's steps: slid to its
	# lightest, the sled is lighter, with fewer knives or a later
	# push-down; heavier, the other way.
	_tap(start.practice_button)
	await _frames(2)
	_expect(setup.visible and setup.ballast_slider.value == 0.0, "the setting kept")
	var sled := event.get_practice_sled()
	_expect(setup.sled_slider.is_visible_in_tree() and int(sled["steps"]) == 0
			and int(sled["lightest"]) < 0 and int(sled["heaviest"]) > 0
			and setup.sled_slider.ticks.size() == int(sled["heaviest"]) - int(sled["lightest"]) + 1,
			"the practice sled as its operator set it, in steps: %s" % sled)
	_slide_to_start(setup.sled_slider)
	await _frames(2)
	var light := event.get_practice_sled()
	_expect(light["steps"] == light["lightest"] and float(light["kg"]) <= float(sled["kg"])
			and (int(light["knives"]) < int(sled["knives"])
			or float(light["pushdown_m"]) > float(sled["pushdown_m"])
			or float(light["pushdown_m"]) < 0.0),
			"the practice sled at its lightest: %s" % light)
	event.set_practice_sled(PRACTICE_HEAVIER_STEPS)
	var heavy := event.get_practice_sled()
	_expect(heavy["steps"] == PRACTICE_HEAVIER_STEPS and float(heavy["kg"]) >= float(sled["kg"])
			and int(heavy["knives"]) >= int(sled["knives"]),
			"two steps heavier: %s" % heavy)
	# The same steps on another track's sled; kept until the next event.
	var other_path: String = (_pull.call("practice_tracks") as PackedStringArray)[0]
	var other := event.get_practice_sled(other_path)
	_expect(int(other["steps"]) == mini(PRACTICE_HEAVIER_STEPS, int(other["heaviest"])),
			"as many steps heavier on another track's sled: %s" % other)
	_expect(SetupScreen.sled_words({"steps": 0, "kg": 5600.0, "knives": 1, "pushdown_m": 65.0})
			== "As set · 5.60 t · 1 knife · push-down 65 m"
			and SetupScreen.sled_words({"steps": 8, "kg": 9600.0, "knives": 9,
					"knife_depth_m": 0.06, "pushdown_m": 0.0})
			== "+8 steps · 9.60 t · 9 knives 6 cm deep · push-down 0 m"
			and SetupScreen.sled_words({"steps": -1, "kg": 5100.0, "knives": 0, "pushdown_m": -1.0})
			== "-1 step · 5.10 t · 0 knives · no push-down", "the sled in words")
	setup.show_sled(event.get_practice_sled())
	await _tap_pull(setup)
	_expect(controls.visible and controls.restart_button.visible and controls.exit_button.visible,
			"practice, with again and exit")
	_tap(controls.exit_button)
	await _frames(1)
	var exit: ExitScreen = _pull.get("exit_screen")
	_expect(exit.visible and exit.withdrawal.is_empty(), "practice: Exit asks nothing")
	_tap(exit.exit_button)
	await _frames(2)
	_expect(start.visible and event.get_event().get("index", -1) == 0,
			"back to the start, the same event")
	# Again after a practice pull: the pit board, the sled's weight on it.
	(_pull.get("result_screen") as ResultScreen).again_requested.emit()
	await _frames(2)
	_expect(setup.visible and setup.sled_slider.is_visible_in_tree(),
			"again: the pit board with the sled's weight")
	_tap(setup.back_button)
	await _frames(2)

	# The event: the board fills in, the player pulls and decides when due.
	_tap(start.event_button)
	await _frames(2)
	_expect(board.visible and not start.visible, "the event's board")
	var my_pulls := 0
	var frames := 0
	while frames < MAX_EVENT_FRAMES:
		var turn: String = event.get_event()["turn"]
		if turn == "finished" or turn == "failed":
			break
		if turn == "player_pull":
			_expect(board.first_button.visible and board.first_button.text == "Pull",
					"the player's turn")
			await _shot("2_board_%d" % my_pulls)
			_tap(board.first_button)
			await _frames(2)
			_expect(setup.visible and setup.pull_button.visible, "the setup before the pull")
			await _tap_pull(setup)
			_expect(controls.visible and not controls.restart_button.visible
					and controls.exit_button.visible, "an event's pull: exit, no again")
			_expect(await _drive_to_result(controls, result), "the pull ends in a result")
			_expect(result.continue_button.visible and not result.again_button.visible,
					"after an event's pull: continue")
			var sound: EngineSound = _pull.get("engine_sound")
			_expect(sound.target_volume() == 0.0,
					"the engine silent behind the result: %f" % sound.target_volume())
			await _shot("3_result_%d" % my_pulls)
			if my_pulls == 0:
				await _check_replay(result)
				await _check_log(result)
			my_pulls += 1
			_tap(result.continue_button)
			await _frames(2)
			_expect(board.visible, "back to the board")
			_expect(not event.get_garage()["can_buy"], "no upgrades during the event")
		elif turn == "player_decision":
			_expect(board.second_button.visible, "keep or pull again")
			await _shot("4_decision")
			_tap(board.first_button)
			await _frames(2)
		else:
			await process_frame
			frames += 1
	_expect(event.get_event()["turn"] == "finished", "the event finished: %s" % event.get_event())
	_expect(my_pulls >= 1, "the player pulled: %d" % my_pulls)
	for entry: Dictionary in event.get_log(0):
		print("  ", " | ".join(EventTexts.log_row(entry)))
	var pullers := {}
	for entry: Dictionary in event.get_log(0):
		pullers[entry.get("puller", entry.get("deciding", -1))] = true
		# A test pull that moves the line to 110 m counts its distance.
		if entry.get("change", "") == "line_extended":
			_expect(not entry["full_pull"] and EventTexts.reach(entry).ends_with(" m"),
					"a test pull past 100 m counts its distance: %s" % entry)
	_expect(pullers.size() == PULLERS, "every puller pulled: %s" % pullers)
	await _frames(2)
	_expect(board.first_button.text == "Results", "the event is over")

	# The event's results, every puller, then the season's standings.
	_tap(board.first_button)
	await _frames(2)
	_expect(board.visible and board.row_count() == PULLERS, "the event's standings")
	# Every place's points, as the championship then counts them.
	var event_points := 0
	for line: Dictionary in event.get_standings():
		event_points += int(line["points"])
	var prize := event.get_event_prize()
	_expect(prize >= 0 and (prize == 0 or board.status().contains("won")),
			"the prize, if any: %d" % prize)
	await _shot("5_event_top")
	_expect(board.first_button.text == "Season", "on to the season")
	_tap(board.first_button)
	await _frames(2)
	var season := event.get_season()
	_expect(season.get("scored", 0) == 1 and not season.get("over", true),
			"the event is scored: %s" % season)
	var points := 0
	for line: Dictionary in event.get_season_standings():
		points += int(line["points"])
	_expect(points > 0 and board.row_count() == PULLERS, "the season's standings")
	_expect(points == event_points,
			"the results' points are the championship's: %d, %d" % [event_points, points])
	_expect(board.first_button.text == "Next event", "on to the next event")
	_expect(int(event.get_garage()["money_eur"]) == 100 + prize and event.get_garage()["can_buy"],
			"the prize paid: %s" % event.get_garage())
	_expect(event.get_season_prize() == 0 and not board.status().contains("season pays"),
			"no season prize before the season is over: %d" % event.get_season_prize())
	await _shot("6_season_top")

	# Next: the start screen with the season's second event.
	_tap(board.first_button)
	await _frames(2)
	info = event.get_event()
	_expect(start.visible and not board.visible, "back to the start screen")
	_expect(info.get("index", -1) == 1 and info.get("name", "") == "Practice, firm loam",
			"the next event: %s" % info)
	var next_sled := event.get_practice_sled()
	_expect(int(next_sled["steps"]) == 0,
			"the practice sled as its operator sets it at the next event: %s" % next_sled)

	await _relaunch(event.get_season_standings(), event.get_tuning(), event.get_garage())
	await _check_move_up()
	await _check_phone_back()
	await _check_event_kept()
	await _check_quitting()
	await _check_leaving()

	print("flow test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


# Tapping the pit board's lane opens the track screen over it, the pit
# board's buttons hidden under it: the lane lengthwise with the crew's
# report, the ground along the track from the start to the full-pull line
# (as prepared: the same grip as the track card's at the start), the
# spots listed, and the start slider where the pit board's is, which moves
# the sled's start (its bottom end full right); "Back" closes it.
func _check_track_screen(setup: SetupScreen, event: TractorPullEvent) -> void:
	var track := setup.track_screen
	var before := float(event.get_crew_report().get("start_y_m", 0.0))
	_tap(setup.lane_button)
	await _frames(2)
	_expect(track.visible and not setup.pull_button.is_visible_in_tree()
			and not setup.lane_button.is_visible_in_tree(), "the track screen over the pit board")
	var ground: Dictionary = event.get_event().get("track", {})
	var profile: Array = ground.get("profile", [])
	var full_m := float(event.get_crew_report().get("full_pull_m", 0.0))
	_expect(profile.size() >= 2 and float(profile[0]["at_m"]) == 0.0
			and float(profile[profile.size() - 1]["at_m"]) == full_m
			and float(profile[0]["grip"]) == float(ground.get("grip", -1.0)),
			"the ground along the track: %d points to %f" % [profile.size(), full_m])
	_expect(track.lane.lengthwise and track.lane.marks
			and track.lane.report.get("spots", []).size()
			== event.get_crew_report().get("spots", []).size(), "the crew's lane, lengthwise")
	_expect(is_equal_approx(track.start_slider.value, setup.start_slider.value)
			and is_equal_approx(setup.start_y_m(), before)
			and track.start_slider.end_value > track.start_slider.start_value,
			"the start where the pit board has it, full left at the top")
	# The ground in words: each stretch apart, by its most different point.
	var ground_along := []
	for i in 41:
		var at_m := 2.5 * i
		var soft := at_m >= 20.0 and at_m <= 30.0
		var firm := at_m >= 80.0
		ground_along.append({"at_m": at_m, "grip": 1.2,
				"cone_index_kpa": 1200.0 if soft else (4000.0 if firm else 2500.0)})
	var words: String = TrackScreen._along_words(ground_along)
	_expect(words == "A patch from about 20 to 30 m: softer; from about 80 m on: firmer.",
			"the ground's stretches in words: %s" % words)
	await _shot("1c_track")
	_slide_to_bottom(track.start_slider)
	await _frames(2)
	var right := float(event.get_crew_report().get("start_y_m", 0.0))
	_expect(right < 0.0 and is_equal_approx(setup.start_y_m(), right),
			"the track screen's start moves the sled: %f" % right)
	_tap(track.back_button)
	await _frames(2)
	_expect(not track.visible and setup.visible and setup.pull_button.is_visible_in_tree(),
			"back to the pit board")


# The weights go a 15 kg weight at a time, all forward the last step, and
# say so in kg; the hitch a hole at a time from its lowest to the top one;
# each step a tick on the slider.
func _check_steps(setup: SetupScreen, free_kg: float) -> void:
	var steps := SetupScreen.ballast_steps(100.0)
	_expect(steps.size() == 8 and steps[0] == 0.0 and is_equal_approx(steps[1], 0.15)
			and steps[7] == 1.0, "100 kg in 15 kg weights: %s" % steps)
	_expect(SetupScreen.ballast_steps(0.0).is_empty(), "no weights, no steps")
	_expect(setup.ballast_slider.ticks == SetupScreen.ballast_steps(free_kg),
			"the weights' slider in steps")
	var holes := SetupScreen.hitch_holes(0.40, 0.50)
	_expect(holes.size() == 6 and is_equal_approx(holes[0], 0.40)
			and is_equal_approx(holes[5], 0.50), "the hitch's holes: %s" % holes)
	_expect(SetupScreen.ballast_words(0.45, 100.0) == "55 kg rear · 45 kg front",
			"the weights in kg: %s" % SetupScreen.ballast_words(0.45, 100.0))
	var slider := setup.ballast_slider
	var was := slider.value
	var near := roundf(0.2 * free_kg / SetupScreen.BALLAST_STEP_KG) * SetupScreen.BALLAST_STEP_KG \
			/ free_kg
	_expect(is_equal_approx(slider.snapped_value(0.2), near), "the weights to the nearest step: %f"
			% slider.snapped_value(0.2))
	slider.value = was


# The hitch's slider sends 0 for the top hole, so that a drawbar bought
# later raises it, and a lower hole as its height (2 cm holes). Checked
# within one frame, then put back: the practice tractor's hitch is fixed.
func _check_hitch_slider(setup: SetupScreen) -> void:
	var slider := setup.hitch_slider
	var was_visible := slider.visible
	var was := [slider.start_value, slider.end_value, slider.value]
	slider.visible = true
	slider.start_value = 0.40
	slider.end_value = 0.50
	slider.value = 0.50
	var top: float = setup.call("_hitch_m")
	slider.value = 0.443
	var lower: float = setup.call("_hitch_m")
	slider.start_value = was[0]
	slider.end_value = was[1]
	slider.value = was[2]
	slider.visible = was_visible
	_expect(top == 0.0 and is_equal_approx(lower, 0.44),
			"the hitch's top hole is 0, a lower hole its height: %f, %f" % [top, lower])


# The crew chief names the gear the crew's trials liked and, with the hitch
# in its lowest hole and the weights halfway, says to raise it; one hole
# up, the weights all back, or a hitch with one hole (nothing bought to
# raise it), the warning goes. Shown for a tractor with a hitch to set,
# then the pit board put back as it was.
# The event's own report names a gear of the class's, once the trials are
# done.
func _check_crew_tip(setup: SetupScreen, event: TractorPullEvent) -> void:
	var tuning := {"hitch": true, "hitch_m": 0.40, "min_hitch_m": 0.40, "max_hitch_m": 0.50,
			"ballast": true, "ballast_position": 0.5}
	setup.show_setup("test", tuning, true, false, {"tip": "A fair track."}, "Test",
			{"gear": 5})
	var low := setup.tip_text()
	tuning["hitch_m"] = 0.42
	setup.show_values(tuning)
	var up := setup.tip_text()
	tuning["hitch_m"] = 0.40
	tuning["ballast_position"] = 0.0
	setup.show_values(tuning)
	var back := setup.tip_text()
	tuning["ballast_position"] = 0.5
	tuning["hitch"] = false
	tuning["max_hitch_m"] = 0.40
	setup.show_values(tuning)
	var one_hole := setup.tip_text()
	var crew := event.get_crew_report()
	setup.show_setup("put back", event.get_tuning(), false, false, {}, "", crew)
	_expect(low.contains("5th gear") and low.contains("Raise the hitch")
			and low.contains("fair track") and up.contains("5th gear")
			and not up.contains("Raise the hitch") and not back.contains("Raise the hitch")
			and not one_hole.contains("Raise the hitch"),
			"the crew chief's tip: %s | %s | %s | %s" % [low, up, back, one_hole])
	var gear := int(crew.get("gear", -1))
	_expect(gear == 0 or (gear >= 1 and gear <= 8), "the crew's gear: %d" % gear)


# The pump choice, from its pin: the spare pump bought (and fitted) with
# the money left, the stock one fitted again for nothing, and the spare one
# again; then everything is bought. The fitted alternative is picked out.
func _check_garage_choice(event: TractorPullEvent, garage: GarageScreen) -> void:
	# The grip's pin in the tires' place when there is no choice of tires
	# (Pro Stock), beside the tire choice when there is.
	var tires := {"choices": [{"slot": "rear_tire"}]}
	_expect(GarageScreen.pin_places({})["rear_tire_grade"] == GarageScreen.PIN_AT["rear_tire"]
			and GarageScreen.pin_places(tires)["rear_tire_grade"]
			== GarageScreen.PIN_AT["rear_tire_grade"],
			"the grip's pin in the tires' place without a choice of tires")
	# Each part's first pin where pin_places() puts it, in the garage shown.
	var places := GarageScreen.pin_places(event.get_garage())
	var placed := true
	var seen := {}
	for pin: PartPin in garage.upgrade_pins:
		if not seen.has(pin.part):
			seen[pin.part] = true
			placed = placed and pin.position == places.get(pin.part, Vector2.INF)
	_expect(placed and not seen.is_empty(), "each part's pin at its place: %s" % seen.keys())
	# The Pro Stock's parts (garages/pro_stock.toml), its engine map among
	# them, each in a place of its own.
	var pro_stock := GarageScreen.pin_places({"choices": [{"slot": "driveline"}]})
	var taken := {}
	for part: String in ["engine_torque", "boost_bar", "rear_tire_grade", "ballast_kg", "coolant_c",
			"fuel_curve_tilt", "wastegate_range", "water_max_kg_s", "hitch_height_m",
			"map_torque_gain", "driveline"]:
		taken[pro_stock[part]] = true
	_expect(taken.size() == 11, "the Pro Stock's pins each in a place of its own")
	# And the Super Stock's (garages/super_stock.toml).
	taken.clear()
	for part: String in ["engine_torque", "boost_bar", "turbo_stages", "rear_tire_grade",
			"ballast_kg", "fuel_curve_tilt", "wastegate_range", "leanest_fuel_per_air",
			"hitch_height_m", "map_torque_gain", "driveline"]:
		taken[pro_stock[part]] = true
	_expect(taken.size() == 11, "the Super Stock's pins each in a place of its own")
	_tap(garage.choice_pins[0])
	await _frames(2)
	var buttons := garage.alternative_buttons
	_expect(garage.view == GarageScreen.View.CHOICE and buttons.size() == 2
			and buttons[0].selected and not buttons[1].selected and not buttons[1].disabled,
			"the pumps on offer")
	_tap(buttons[1])
	await _frames(2)
	buttons = garage.alternative_buttons
	var spare := event.get_garage()
	var pump: Dictionary = spare["choices"][0]
	_expect(int(spare["money_eur"]) == 100 and int(pump["fitted"]) == 1
			and pump["alternatives"][1]["owned"] and spare["fully_upgraded"]
			and buttons[1].selected, "bought the spare pump: %s" % spare)
	await _shot("1d_garage_choice")
	_tap(buttons[0])
	await _frames(2)
	buttons = garage.alternative_buttons
	var stock := event.get_garage()
	_expect(int(stock["money_eur"]) == 100 and int(stock["choices"][0]["fitted"]) == 0
			and buttons[0].selected and buttons[1].text == "Fit · free",
			"the stock pump fitted again")
	_tap(buttons[1])
	await _frames(2)
	_expect(int(event.get_garage()["money_eur"]) == 100
			and int(event.get_garage()["choices"][0]["fitted"]) == 1, "and the spare one")
	_expect(event.buy_alternative(0, 1) == "owned already", "nothing more to buy")
	# The crew chief's advice: none where no alternative suits another
	# (the practice garage); for a final drive that suits the fitted tires,
	# its line, and to buy it first when it is not owned.
	_expect(event.get_garage().get("advice", {}).is_empty()
			and GarageScreen.crew_advice(event.get_garage()) == "", "no advice for the pumps")
	var advice := {"choice": 2, "alternative": 1, "label": "Middle final drive",
			"for": "Puller tires", "owned": false}
	_expect(GarageScreen.crew_advice({"advice": advice})
			== "Crew chief: with the puller tires, fit the middle final drive (buy it first).",
			"the crew chief's advice: %s" % GarageScreen.crew_advice({"advice": advice}))
	advice["owned"] = true
	_expect(GarageScreen.crew_advice({"advice": advice})
			== "Crew chief: with the puller tires, fit the middle final drive.", "advice, owned")


# The pit board's engine card: no "Engine ›" for an engine without
# settings (the practice tractor's); with them (as get_tuning() gives an
# engine whose garage parts are bought), the card over the tractor, a
# slider for each setting the engine has; the fuel curve slid to the low
# end is the season's (kept for the engine even while it lacks the part);
# "Back" to the pit board. The settings in words.
func _check_engine_card(setup: SetupScreen, event: TractorPullEvent) -> void:
	_expect(not setup.engine_button.visible, "no engine settings on the practice tractor")
	var tuning := event.get_tuning()
	_expect(tuning.has("fuel_curve") and not tuning["fuel_curve"] and not tuning["wastegate"]
			and not tuning["water"], "the practice engine has none: %s" % tuning)
	var built := PackedVector2Array([Vector2(1000.0, 400.0), Vector2(2000.0, 900.0),
			Vector2(3000.0, 1100.0)])
	var tilted := PackedVector2Array([Vector2(1000.0, 450.0), Vector2(2000.0, 920.0),
			Vector2(3000.0, 1000.0)])
	tuning.merge({"fuel_curve": true, "fuel_curve_tilt": 0.15, "wastegate": true,
			"full_boost_bar": 3.0, "boost_cap_bar": 3.0, "min_boost_cap_bar": 2.1,
			"engine_dyno": {"as_built": {"points": built, "hp": 1500.0},
					"set": {"points": tilted, "hp": 1360.0}, "peak_rpm": 2500.0,
					"band_from_rpm": 2000.0, "rated_rpm": 3000.0}}, true)
	setup.show_setup("Engine", tuning, false, false)
	await _frames(1)
	_expect(setup.engine_button.visible and not setup.fuel_curve_slider.is_visible_in_tree()
			and setup.engine_button.icon == SetupScreen.ENGINE_ICON and setup.engine_button.primary,
			"Engine ›, with its icon, the tractor shown")
	await _shot("1b_engine_button")
	_tap(setup.engine_button)
	await _frames(2)
	_expect(setup.fuel_curve_slider.is_visible_in_tree()
			and setup.wastegate_slider.is_visible_in_tree() and not setup.water_slider.visible,
			"the engine's card, a slider for each setting it has")
	# 15 % of tilt each way in steps of 1 %: 31 values; the wastegate's
	# 0.9 bar (3 bar less its 30 %) in 0.1 bar: 10.
	var fuel_steps := setup.fuel_curve_slider.ticks
	_expect(fuel_steps.size() == 31 and fuel_steps[0] == -1.0 and fuel_steps[30] == 1.0
			and is_equal_approx(setup.fuel_curve_slider.snapped_value(0.5), 0.4666667)
			and setup.wastegate_slider.ticks.size() == 10,
			"the engine sliders move in fine steps: %d fuel, %d wastegate"
			% [fuel_steps.size(), setup.wastegate_slider.ticks.size()])
	_expect(setup._dyno.is_visible_in_tree() and setup._dyno.curves.size() == 2
			and setup._dyno_legend.text.contains("1360 hp (-140)"),
			"the engine's dyno, as set over as it comes: %s" % setup._dyno_legend.text)
	_expect(setup._dyno.band == Vector2(2500.0, 3000.0) and setup._gain.is_visible_in_tree()
			and setup._gain.gains().size() == 2
			and setup._dyno_tiles[0].text.contains("2000 rpm")
			and setup._dyno_tiles[0].text.contains("(+27)")
			and setup._dyno_tiles[2].text.contains("(-136)"),
			"the band from the peak as set; the gains, and at the band's ends: %s, %s"
			% [setup._dyno_tiles[0].text, setup._dyno_tiles[2].text])
	_expect(not setup._view.is_visible_in_tree() and not setup.ballast_slider.is_visible_in_tree(),
			"the engine's screen over the whole pit board")
	_expect(not setup.engine_button.visible and setup.back_button.is_visible_in_tree(),
			"Back, not Engine ›, on the engine's screen")
	await _shot("1b_engine_dyno")
	_slide_to_start(setup.fuel_curve_slider)
	await _frames(2)
	_expect(float(event.get_tuning()["fuel_curve_share"]) == -1.0
			and event.get_save().contains("fuel_curve = -1"),
			"the fuel curve to the low end, saved: %s" % event.get_tuning())
	await _shot("1b_engine")
	_tap(setup.back_button)
	await _frames(2)
	_expect(setup.visible and not setup.fuel_curve_slider.is_visible_in_tree()
			and setup._view.is_visible_in_tree() and setup.engine_button.visible,
			"Back: the pit board again, one step")
	# "Done" there, where "Pull ›" is on the pit board, goes back too: no pull.
	var pulls := [0]
	var count := func() -> void: pulls[0] += 1
	setup.pull_requested.connect(count)
	_expect(setup.pull_button.text == SetupScreen.PULL, "Pull on the pit board")
	var draws := [0]
	var drawn := func() -> void: draws[0] += 1
	setup.pull_button.draw.connect(drawn)
	_tap(setup.engine_button)
	await _frames(2)
	_expect(setup.pull_button.text == SetupScreen.DONE and draws[0] > 0,
			"Done on the engine's screen, and drawn")
	setup.pull_button.draw.disconnect(drawn)
	_tap(setup.pull_button)
	await _frames(2)
	_expect(pulls[0] == 0 and setup.visible and setup._view.is_visible_in_tree()
			and setup.pull_button.text == SetupScreen.PULL, "Done: the pit board, not the pull")
	setup.pull_requested.disconnect(count)
	# A setting saved off the steps (a pump changed since): the slider goes
	# to the nearest step, and the session hears of it.
	event.set_engine_tuning(0.48, 0.0, 0.0)
	tuning["fuel_curve_share"] = 0.48
	setup.show_setup("Engine", tuning, false, false)
	await _frames(2)
	_expect(is_equal_approx(setup.fuel_curve_slider.value, 7.0 / 15.0)
			and is_equal_approx(float(event.get_tuning()["fuel_curve_share"]), 7.0 / 15.0),
			"an off-step setting goes to the nearest step, sent: %s"
			% event.get_tuning()["fuel_curve_share"])
	event.set_engine_tuning(0.0, 0.0, 0.0)
	# Steps of 1 % of torque, 0.1 bar and 1 g/s, whatever the part's range.
	var steps := SetupScreen.engine_steps({"fuel_curve_tilt": 0.30, "full_boost_bar": 7.0,
			"min_boost_cap_bar": 4.2, "own_water_g_s": 10.0, "max_water_g_s": 45.0})
	_expect(is_equal_approx(steps.x, 1.0 / 30.0) and is_equal_approx(steps.y, 0.1 / 2.8)
			and is_equal_approx(steps.z, 1.0 / 35.0)
			and is_equal_approx(SetupScreen.engine_steps({"fuel_curve_tilt": 0.08}).x, 0.125)
			and SetupScreen.engine_steps({}) == Vector3(0.05, 0.05, 0.05)
			and SetupScreen.steps_between(0.0, 1.0, 0.3) == PackedFloat64Array([0.0, 1.0 / 3.0,
					2.0 / 3.0, 1.0]),
			"the engine sliders' steps: %s" % steps)
	_expect(SetupScreen.fuel_curve_words({"fuel_curve": true, "fuel_curve_share": -1.0,
			"fuel_curve_tilt": 0.15}) == "15 % to the low end"
			and SetupScreen.fuel_curve_words({"fuel_curve": true}) == "Even"
			and SetupScreen.wastegate_words({"wastegate": true, "boost_cap_bar": 2.4,
					"full_boost_bar": 3.0}) == "Capped at 2.4 bar"
			and SetupScreen.wastegate_words({"wastegate": true, "boost_cap_bar": 3.0,
					"full_boost_bar": 3.0}) == "Open, 3.0 bar"
			and SetupScreen.water_words({"water": true, "water_share": 0.5, "water_g_s": 15.0})
					== "15 g/s"
			and SetupScreen.water_words({"water": false, "water_g_s": 10.0}) == "Fixed pump, 10 g/s",
			"the engine's settings in words")
	# The custom map (the Pro Stock garage's): a slider in steps of 1 % more
	# torque, the torque it adds, and the risk this event on it and on the
	# soft map.
	var mapped := tuning.duplicate(true)
	mapped.merge({"map": true, "map_torque_gain": 0.10, "map_share": 0.5, "map_gain_share": 0.05,
			"break_chance": 0.4, "break_chance_soft": 0.05}, true)
	setup.show_setup("Engine", mapped, false, false)
	_tap(setup.engine_button)
	await _frames(2)
	# The words as the card shows them for this engine (the event's own
	# practice engine has no map, and the scene shows its settings again).
	_expect(setup.map_slider.is_visible_in_tree() and setup.map_slider.ticks.size() == 11
			and SetupScreen.map_words(mapped) == "+5 % torque"
			and SetupScreen.map_risk_words(mapped)
					== "Risk of breaking it this event: 40 % (soft map 5 %)",
			"the engine map's slider, its torque and its risk: %d steps, %s, %s"
			% [setup.map_slider.ticks.size(), SetupScreen.map_words(mapped),
			SetupScreen.map_risk_words(mapped)])
	await _shot("1b_engine_map")
	_tap(setup.back_button)
	await _frames(2)
	_expect(SetupScreen.map_words({}) == "Map as it comes"
			and SetupScreen.map_words({"map": true, "map_gain_share": 0.0}) == "Soft, as it comes"
			and SetupScreen.map_risk_words({"map": true, "map_share": 0.0,
					"break_chance_soft": 0.003}) == "Risk of breaking it this event: under 1 %",
			"the engine map in words")
	# On methanol (the Super Stock's) the mixture is in the water's place, in
	# steps of 0.01 kg of fuel per kg of air: 0.30 to 0.20.
	var methanol := tuning.duplicate(true)
	methanol.merge({"methanol": true, "mixture": true, "mixture_share": 0.5, "fuel_per_air": 0.25,
			"own_fuel_per_air": 0.30, "leanest_fuel_per_air": 0.20}, true)
	setup.show_setup("Engine", methanol, false, false)
	_tap(setup.engine_button)
	await _frames(2)
	_expect(setup.mixture_slider.is_visible_in_tree() and not setup.water_slider.visible
			and setup.mixture_slider.ticks.size() == 11
			and setup._water_row[0].text == "MIXTURE"
			and SetupScreen.mixture_words(methanol) == "4.0 : 1"
			and SetupScreen.mixture_words({"methanol": true, "fuel_per_air": 0.30})
					== "Fixed, rich (3.3 : 1)",
			"the mixture's slider in the water's place: %d steps, %s"
			% [setup.mixture_slider.ticks.size(), SetupScreen.mixture_words(methanol)])
	await _shot("1b_engine_mixture")
	_tap(setup.back_button)
	await _frames(2)
	event.set_engine_tuning(0.0, 0.0, 0.0, 0.0)
	setup.show_setup("Engine", event.get_tuning(), false, false)
	await _frames(1)
	_expect(not setup.mixture_slider.visible and setup._water_row[0].text == "WATER",
			"the water's row again for a diesel")


# The engine's health and maintenance: no card where the garage does not
# maintain engines (the practice class); where it does, the card's bar
# and the maintenance view, each stage priced and greyed when it cannot be
# paid, one picked and then done, once between events. The result's engine
# line in words.
func _check_garage_engine(event: TractorPullEvent, garage: GarageScreen) -> void:
	garage.show_garage(event.get_garage())
	garage.show_workshop()
	await _frames(1)
	_expect(not garage.maintenance_button.is_visible_in_tree(), "no maintenance in the practice class")
	var worn := event.get_garage()
	worn["money_eur"] = 1000
	worn["engine"] = {"wears": true, "wear": 0.4, "lasting": 0.2, "can_maintain": true,
			"maintained": false,
			"stages": [{"name": "Oil and filters", "takes_off": 0.5, "cost_eur": 400},
					{"name": "Valves and injectors", "takes_off": 0.65, "cost_eur": 1200}],
			"rebuild_cost_eur": 9000, "new_engine_cost_eur": 18000}
	garage.show_garage(worn)
	await _frames(1)
	_expect(garage.maintenance_button.is_visible_in_tree(), "the engine's card")
	_tap(garage.maintenance_button)
	await _frames(2)
	var stages := garage.stage_buttons
	_expect(garage.view == GarageScreen.View.ENGINE and stages.size() == 2
			and not stages[0].disabled and stages[1].disabled and garage.new_engine_button.disabled,
			"the stages, the dearer ones out of reach")
	_expect(garage.perform_button.disabled, "nothing done before a stage is picked")
	var asked: Array[int] = []
	garage.maintain_requested.connect(func(stage: int) -> void: asked.append(stage))
	_tap(garage.stage_buttons[0])
	await _frames(2)
	_expect(garage.picked_stage == 0 and garage.stage_buttons[0].selected
			and not garage.perform_button.disabled and asked.is_empty(),
			"a tap picks the stage, nothing done yet")
	_expect(is_equal_approx(GarageScreen.maintained_wear(0.4, 0.2, 0.5), 0.3),
			"half the wear above what lasts off")
	await _shot("1e_garage_engine")
	_tap(garage.perform_button)
	await _frames(2)
	_expect(asked == [0], "then done: %s" % [asked])
	# The game's answer to it aside (the practice class has no engine to
	# maintain): the view as a maintained engine leaves it.
	worn["engine"]["maintained"] = true
	garage.show_garage(worn)
	garage.open_engine()
	await _frames(1)
	_expect(garage.stage_buttons.all(func(b: TouchButton) -> bool: return b.disabled)
			and garage.perform_button.disabled and garage.picked_stage == -1,
			"once between events")
	worn["engine"]["maintained"] = false
	worn["engine"]["can_maintain"] = false
	garage.show_garage(worn)
	garage.open_engine()
	await _frames(1)
	_expect(garage.stage_buttons[0].disabled, "no maintenance during an event")
	garage.show_garage(event.get_garage())
	_expect(garage.view == GarageScreen.View.WORKSHOP, "back to the workshop without an engine to maintain")
	_expect(not GarageScreen.shows_engine({"wears": false, "wear": 0.0, "stages": []})
			and GarageScreen.shows_engine(worn["engine"]),
			"the engine's card only for an engine that wears")
	_expect(WearBar.words(0.0) == "Fresh" and WearBar.words(0.9) == "Worn out"
			and WearBar.colour(0.0) == GarageArt.GREEN and WearBar.colour(1.0) == GarageArt.RED,
			"the health in words and colours")
	_expect(ResultScreen.engine_text({"wear_before": 0.05, "wear_after": 0.12, "breakage": ""})
			== "Fresh → Good"
			and ResultScreen.engine_text({"wear_before": 0.5, "wear_after": 0.0,
					"breakage": "piston"}) == "The piston broke: out for the rest of the event, rebuilt after it",
			"the result's engine line")


# A title opened the level above (a save that says so: a season won, and
# the app closed on the season's board): launched again, the career screen
# offers every class and level, the level above picked (the highest open)
# and the class above locked, with no going back (no season to go back
# to); starting there gives the level above's season with the money and
# upgrades carried up. Then the settings' "Start" (for testing a class)
# starts a new career a class up, and the career screen takes the player
# down a class and back up again: each class keeps its own tractor, the
# money one wallet.
func _check_move_up() -> void:
	var saved := FileAccess.get_file_as_string(SAVE_PATH)
	_expect(saved.contains("class = \"Practice\"") and saved.contains("unlocked_level = \"Belofte\""),
			"the save names the class and level: %s" % saved)
	var file := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	file.store_string(saved.replace("unlocked_level = \"Belofte\"", "unlocked_level = \"Promo\""))
	file.close()
	var pull := await _launch(LADDER)
	var start: StartScreen = pull.get("start_screen")
	var event: TractorPullEvent = pull.get("event")
	# No season yet behind the career screen: the career's money.
	var money := int(event.get_career().get("money_eur", -1))
	var careers: CareerScreen = pull.get("career_screen")
	_expect(careers.visible and not start.visible and careers.picked_rung() == 1
			and not careers.back_button.visible and careers.level_buttons.size() == 3
			and not careers.level_buttons[1].disabled and careers.level_buttons[2].disabled,
			"the career screen, the level above picked, the class above locked")
	# What opens a level, from the career's promotion place.
	_expect(CareerScreen.places_words(1) == "1st" and CareerScreen.places_words(2) == "1st or 2nd"
			and CareerScreen.places_words(3) == "1st to 3rd"
			and CareerScreen.places_words(12) == "1st to 12th", "the places that open a level")
	await _shot("8_career")
	_tap(careers.start_button)
	await _frames(2)
	var career := event.get_career()
	_expect(career.get("rung", -1) == 1 and career.get("level_name", "") == "Promo"
			and not career.get("can_move_up", true), "moved up: %s" % career)
	_expect(start.visible and not start.move_up_button.visible
			and int(event.get_season().get("scored", -1)) == 0
			and int(event.get_event().get("index", -1)) == 0, "the level above's first event")
	_expect(money > 0 and int(event.get_garage().get("money_eur", -1)) == money,
			"the career carried up: %s" % event.get_garage())
	_expect(FileAccess.get_file_as_string(SAVE_PATH).contains("level = \"Promo\""),
			"saved on the level above")

	var settings: SettingsScreen = pull.get("settings_screen")
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.page_buttons[SettingsScreen.Page.TESTING])
	_tap(settings.start_button)
	await _frames(1)
	_tap(settings.start_button)
	await _frames(1)
	_expect(settings.start_rung() == 2 and settings.start_button.text == "Start: 3",
			"the settings pick the third rung: %s" % settings.start_button.text)
	await _shot("9_start_at")
	_tap(settings.page_buttons[SettingsScreen.Page.GAME])
	_tap(settings.new_career_button)
	await _frames(1)
	_tap(settings.new_career_button)
	await _frames(2)
	career = event.get_career()
	_expect(career.get("rung", -1) == 2 and career.get("class_name", "") == "Practice, a class up"
			and int(event.get_garage().get("money_eur", -1)) == START_MONEY_EUR,
			"a new career a class up: %s" % career)
	await _check_keep_money(pull)
	await _check_class_round_trip(pull)


# The phone's back button, as Godot reports it.
func _phone_back() -> void:
	_pull.notification(Node.NOTIFICATION_WM_GO_BACK_REQUEST)
	await _frames(2)


# The phone's back button goes one step back wherever the screen does, opens
# and closes the exit menu in a pull (never ending it), and otherwise leaves
# the game as it is: Godot does not quit on it.
func _check_phone_back() -> void:
	_expect(not quit_on_go_back, "Godot does not quit on the back button")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	var pull := await _launch()
	var event: TractorPullEvent = pull.get("event")
	var start: StartScreen = pull.get("start_screen")
	var board: BoardScreen = pull.get("board")
	var setup: SetupScreen = pull.get("setup_screen")
	var controls: DriveControls = pull.get("controls")
	var exit: ExitScreen = pull.get("exit_screen")
	var settings: SettingsScreen = pull.get("settings_screen")
	var haptics: HapticsScreen = pull.get("haptics_screen")
	var garage: GarageScreen = pull.get("garage_screen")
	_expect(start.visible and not pull.call("go_back"), "no way back from the start screen")
	_tap(start.settings_button)
	await _frames(2)
	settings.haptics_requested.emit()
	await _phone_back()
	_expect(settings.visible and not haptics.visible, "from the vibration to the settings")
	await _phone_back()
	_expect(start.visible and not settings.visible, "from the settings to the start screen")
	_tap(start.garage_button)
	await _frames(2)
	garage.open_upgrade(0)
	await _phone_back()
	_expect(garage.visible and garage.view == GarageScreen.View.WORKSHOP,
			"from a part to the workshop")
	await _phone_back()
	_expect(start.visible, "from the workshop to the start screen")
	_tap(start.event_button)
	await _frames(2)
	var frames := 0
	while event.get_event()["turn"] != "player_pull" and frames < MAX_EVENT_FRAMES:
		await process_frame
		frames += 1
	await _phone_back()
	_expect(board.visible, "the event's board stays")
	_tap(board.first_button)
	await _frames(2)
	setup.open_track()
	await _frames(1)
	_expect(setup.track_screen.visible, "the track over the pit board")
	await _phone_back()
	_expect(setup.visible and not setup.track_screen.visible, "from the track to the pit board")
	await _phone_back()
	_expect(board.visible and not setup.visible, "from the pit board to the event's board")
	_tap(board.first_button)
	await _frames(2)
	await _tap_pull(setup)
	await _phone_back()
	_expect(exit.visible and not exit.confirming and pull.get("_paused"),
			"in a pull: the exit menu, the pull standing still")
	_tap(exit.exit_button)
	await _frames(1)
	await _phone_back()
	_expect(exit.visible and not exit.confirming, "from the question to the menu")
	_tap(exit.settings_button)
	await _frames(2)
	await _phone_back()
	_expect(exit.visible and not settings.visible, "from the settings to the menu over the pull")
	await _phone_back()
	_expect(controls.visible and not exit.visible and not pull.get("_paused")
			and event.get_event()["turn"] == "player_pull", "from the menu on with the pull")


# The exit button, top left on the start screen and the event's board and not
# in a pull or a menu: it saves and ends the game, and the next launch goes on
# in the event. A browser's game has none.
func _check_quitting() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	var pull := await _launch()
	var ended := [0]
	pull.set("end_game", func() -> void: ended[0] += 1)
	var start: StartScreen = pull.get("start_screen")
	var board: BoardScreen = pull.get("board")
	var setup: SetupScreen = pull.get("setup_screen")
	var quit_button: ExitButton = pull.get("quit_button")
	var corner := quit_button.get_global_rect()
	var screen := root.get_visible_rect()
	_expect(start.visible and quit_button.is_visible_in_tree()
			and corner.end.x < screen.size.x * 0.1 and corner.end.y < screen.size.y * 0.2
			and screen.encloses(corner), "the exit button top left: %s" % corner)
	_tap(start.settings_button)
	await _frames(2)
	_expect(not quit_button.visible, "none in the settings")
	await _phone_back()
	await _to_players_turn()
	_expect(board.visible and quit_button.visible
			and not corner.intersects(board._panel.get_global_rect()),
			"beside the event's board")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	_tap(quit_button)
	await _frames(2)
	_expect(ended[0] == 1 and FileAccess.file_exists(SAVE_PATH), "saved, and the game ended")
	_tap(board.first_button)
	await _frames(2)
	_expect(not quit_button.visible, "none at the pit board")
	await _tap_pull(setup)
	_expect(not quit_button.visible, "none in a pull")
	pull.set("can_quit", false)
	pull.call("show_start")
	_expect(start.visible and not quit_button.visible, "none in a browser")


# The game closed in the middle of an event: launched again, Continue goes to
# the event's board as it stood, the player's pull in it and nothing asked
# twice, and the event goes on to its end; a pull that was not finished is
# still to be pulled. After the results there is no event under way.
func _check_event_kept() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	var pull := await _launch()
	var event: TractorPullEvent = pull.get("event")
	await _to_players_turn()
	_tap((pull.get("board") as BoardScreen).first_button)
	await _frames(2)
	await _tap_pull((pull.get("setup_screen") as SetupScreen))
	_expect(not event.get_event()["under_way"], "nothing pulled yet")
	_expect(await _drive_to_result(pull.get("controls"), pull.get("result_screen")), "a result")
	var log := event.get_log(0)
	var standings := event.get_standings()
	var turn: String = event.get_event()["turn"]
	_expect(event.get_event()["under_way"] and int(event.get_season()["scored"]) == 0,
			"the first event under way")

	pull = await _launch()
	event = pull.get("event")
	var start: StartScreen = pull.get("start_screen")
	var board: BoardScreen = pull.get("board")
	_expect(start.visible and start.continue_button.visible,
			"the first event's pull is worth continuing")
	var kept := event.get_log(0)
	_expect(kept.slice(0, log.size()) == log, "the event's log as it was:\n%s\n%s" % [kept, log])
	_expect(kept.size() > log.size() or event.get_standings() == standings
			and event.get_event()["turn"] == turn, "and its standings: %s" % [event.get_standings()])
	_tap(start.continue_button)
	await _frames(2)
	_expect(board.visible and not start.visible, "back on the event's board")

	# On to the player's next pull, if there is one: closed in the middle of
	# it, it is due again.
	var frames := 0
	while event.get_event()["turn"] in ["rivals", "player_decision"] and frames < MAX_EVENT_FRAMES:
		if event.get_event()["turn"] == "player_decision":
			_pull.call("_on_board_second")
		await process_frame
		frames += 1
	if event.get_event()["turn"] == "player_pull":
		_tap(board.first_button)
		await _frames(2)
		await _tap_pull((pull.get("setup_screen") as SetupScreen))
		await _frames(30)
		log = event.get_log(0)
		pull = await _launch()
		event = pull.get("event")
		_expect(event.get_event()["turn"] == "player_pull" and event.get_log(0) == log,
				"the pull not finished is due again")
		_tap((pull.get("start_screen") as StartScreen).continue_button)
		await _frames(2)
		event.withdraw(null, true, false)
	frames = 0
	while event.get_event()["turn"] != "finished" and frames < MAX_EVENT_FRAMES:
		await process_frame
		frames += 1
	log = event.get_log(0)
	pull = await _launch()
	event = pull.get("event")
	_expect(event.get_event()["turn"] == "finished" and event.get_log(0) == log,
			"closed before the results: finished, still to score")
	pull.call("_set_screen", pull.Screen.SEASON)
	_expect(int(event.get_season()["scored"]) == 1
			and not FileAccess.get_file_as_string(SAVE_PATH).contains("[started]"),
			"scored: no event under way in the save")

	# One that no longer fits (a rival's trial missing) starts again, the
	# season kept.
	await _launch()
	await _to_players_turn()
	_pull.call("_save_season")
	var saved := FileAccess.get_file_as_string(SAVE_PATH)
	_expect(saved.contains("[started]"), "an event under way in the save")
	var file := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	file.store_string(saved.replace("trials = [", "trials = [1.0, "))
	file.close()
	pull = await _launch()
	event = pull.get("event")
	_expect(event.get_event().is_empty() and int(event.get_season()["scored"]) == 1
			and (pull.get("start_screen") as StartScreen).continue_button.visible,
			"an event that does not fit is dropped, the season kept")


# From the start screen (or its Continue) to the event's board, until the
# player is due.
func _to_players_turn() -> void:
	var start: StartScreen = _pull.get("start_screen")
	if start.continue_button.is_visible_in_tree():
		_tap(start.continue_button)
		await _frames(2)
	_tap(start.event_button)
	await _frames(2)
	var event: TractorPullEvent = _pull.get("event")
	var frames := 0
	while event.get_event()["turn"] != "player_pull" and frames < MAX_EVENT_FRAMES:
		await process_frame
		frames += 1


# Leaving an event in the player's pull: the exit button's menu, Exit asks
# first (hooked on from the start line: a DNF), Stay goes on with the
# pull, Leave goes to the board, where the rivals pull the event to its
# end; the player is last, with the last place's points, and the results
# say DNF.
func _check_leaving() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
	var pull := await _launch()
	var event: TractorPullEvent = pull.get("event")
	var start: StartScreen = pull.get("start_screen")
	var board: BoardScreen = pull.get("board")
	var setup: SetupScreen = pull.get("setup_screen")
	var controls: DriveControls = pull.get("controls")
	var exit: ExitScreen = pull.get("exit_screen")
	_tap(start.event_button)
	await _frames(2)
	var frames := 0
	while event.get_event()["turn"] != "player_pull" and frames < MAX_EVENT_FRAMES:
		await process_frame
		frames += 1
	_tap(board.first_button)
	await _frames(2)
	await _tap_pull(setup)
	_expect(controls.visible and controls.exit_button.visible
			and not controls.restart_button.visible, "an event's pull: exit, no again")
	_tap(controls.exit_button)
	await _frames(1)
	_tap(exit.exit_button)
	await _frames(1)
	_expect(exit.visible and exit.confirming and exit.withdrawal == "dnf"
			and exit.leave_button.is_visible_in_tree(), "Exit asks first: %s" % exit.withdrawal)
	await _shot("10_leave_event")
	_tap(exit.stay_button)
	await _frames(2)
	_expect(not exit.visible and controls.visible, "Stay: back to the pull")
	_tap(controls.exit_button)
	await _frames(1)
	_tap(exit.exit_button)
	await _frames(1)
	_tap(exit.leave_button)
	await _frames(2)
	_expect(board.visible and not controls.visible, "Leave: the event's board")
	frames = 0
	while event.get_event()["turn"] != "finished" and frames < MAX_EVENT_FRAMES:
		_expect(event.get_event()["turn"] != "player_pull", "no more pulls for the player")
		await process_frame
		frames += 1
	var standings := event.get_standings()
	var mine: Dictionary = standings.back()
	_expect(int(mine["puller"]) == 0 and mine["withdrawn"] and not mine["did_not_start"]
			and int(mine["place"]) == PULLERS and int(mine["points"]) > 0,
			"last, a DNF with the last place's points: %s" % mine)
	await _frames(2)
	_tap(board.first_button)
	await _frames(2)
	_expect(board.status().contains("(DNF)"), "the results say so: %s" % board.status())


# A public build gives no money or classes away: its settings have a new
# career only.
func _check_public_settings() -> void:
	_expect(BuildInfo.is_for_testing(true, false) and BuildInfo.is_for_testing(false, true)
			and not BuildInfo.is_for_testing(false, false), "only a release that sells is public")
	for testing: bool in [true, false]:
		var settings := SettingsScreen.new()
		settings.testing = testing
		root.add_child(settings)
		settings.show_settings(false, false, true)
		await _frames(2)
		settings.show_page(SettingsScreen.Page.GAME)
		_expect(settings.new_career_button.is_visible_in_tree(), "a new career in every build")
		_expect(settings.page_buttons[SettingsScreen.Page.TESTING].is_visible_in_tree() == testing,
				"the page for testing in a build for testing only")
		if testing:
			settings.show_page(SettingsScreen.Page.TESTING)
		for button: TouchButton in [settings.start_button, settings.money_button,
				settings.keep_money_button]:
			_expect(button.is_visible_in_tree() == testing, "%s: for testing only" % button.text)
		_expect(settings.start_rung() == 0 and not settings.keeps_money(), "from the start")
		settings.queue_free()
	await _frames(1)


# For testing, a new career may keep the money there is: € 1000 added in
# the settings, "Money: keep", and a new career at the same rung starts
# with it, not the garage's start money; "Money: start" again after.
func _check_keep_money(pull: Node) -> void:
	var event: TractorPullEvent = pull.get("event")
	var start: StartScreen = pull.get("start_screen")
	var settings: SettingsScreen = pull.get("settings_screen")
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.page_buttons[SettingsScreen.Page.TESTING])
	_tap(settings.money_button)
	await _frames(1)
	var money := int(event.get_garage().get("money_eur", -1))
	_expect(money == START_MONEY_EUR + SettingsScreen.TEST_MONEY_EUR, "money added: %d" % money)
	_expect(not settings.keeps_money() and settings.keep_money_button.text == "Money: start",
			"a new career starts with the start money by default")
	_tap(settings.keep_money_button)
	await _frames(1)
	_expect(settings.keeps_money() and settings.keep_money_button.text == "Money: keep",
			"the money kept: %s" % settings.keep_money_button.text)
	_tap(settings.page_buttons[SettingsScreen.Page.GAME])
	_tap(settings.new_career_button)
	await _frames(1)
	_tap(settings.new_career_button)
	await _frames(2)
	var career := event.get_career()
	_expect(career.get("rung", -1) == 2 and int(event.get_garage().get("money_eur", -1)) == money,
			"a new career with the money kept: %s" % event.get_garage().get("money_eur", -1))
	var bought := 0
	for part: Dictionary in event.get_garage()["upgrades"]:
		bought += int(part["level"])
	_expect(bought == 0, "and nothing bought")
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.page_buttons[SettingsScreen.Page.TESTING])
	_tap(settings.keep_money_button)
	await _frames(1)
	_expect(not settings.keeps_money(), "back to the start money")
	_tap(settings.back_button)
	await _frames(2)


# A part bought a class up; the career screen (from a new season) to the
# class below, which has a new tractor of its own, the same money; a part
# bought there; then back up, where the tractor is as it was left, and the
# save keeps the other class's tractor.
func _check_class_round_trip(pull: Node) -> void:
	var event: TractorPullEvent = pull.get("event")
	var careers: CareerScreen = pull.get("career_screen")
	_expect(event.buy_upgrade(0).is_empty(), "a part bought a class up")
	var up := event.get_garage()
	pull.call("_choose_season")
	await _frames(2)
	_expect(careers.visible and careers.picked_rung() == 2 and careers.back_button.visible,
			"the career screen, the highest open picked")
	_tap(careers.level_buttons[0])
	await _frames(1)
	_expect(careers.picked_rung() == 0, "the class below picked")
	_tap(careers.start_button)
	await _frames(2)
	var career := event.get_career()
	var down := event.get_garage()
	_expect(career.get("class_name", "") == "Practice" and int(career.get("rung", -1)) == 0
			and int(career.get("unlocked", -1)) == 2, "down a class, the class above open: %s"
			% career)
	_expect(int(down["money_eur"]) == int(up["money_eur"]), "one wallet: %s" % down)
	var bought := 0
	for part: Dictionary in down["upgrades"]:
		bought += int(part["level"])
	_expect(bought == 0, "the class below's own tractor, new: %s" % down)
	var choices: Array = career.get("choices", [])
	_expect(choices.size() == 3 and String(choices[2]["tractor"]) == "yours"
			and int(choices[2]["stages_bought"]) == 1, "the class above's tractor kept: %s"
			% [choices])
	_expect(FileAccess.get_file_as_string(SAVE_PATH).contains("[[career.tractors]]"),
			"the save keeps the other class's tractor")
	pull.call("_choose_season")
	await _frames(2)
	_tap(careers.start_button)
	await _frames(2)
	_expect(event.get_career().get("rung", -1) == 2 and event.get_garage()["upgrades"]
			== up["upgrades"], "back up, the tractor as it was left: %s" % event.get_garage())


# The pull scene again, as at the next launch, on the same save; with
# another career file if `career` is given.
func _launch(career: String = CAREER) -> Node:
	_pull.queue_free()
	await _frames(2)
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("career_path", career)
	_pull.set("season_seed", SEED + 1)
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("save_path", SAVE_PATH)
	_pull.set("guide_path", "")
	_pull.set("whole_turn", false)
	root.add_child(_pull)
	await _frames(2)
	return _pull


# Launched again after the first event: the start screen offers the saved
# season; Continue picks it up at the second event, with the same
# championship and tuning. Launched once more, New season starts over at
# the first event, and the save is the new season's.
func _relaunch(standings: Array, tuning: Dictionary, garage: Dictionary) -> void:
	_expect(FileAccess.file_exists(SAVE_PATH) and not FileAccess.file_exists(SAVE_PATH + ".tmp"),
			"the season is saved, renamed into place")
	var pull := await _launch()
	var start: StartScreen = pull.get("start_screen")
	var event: TractorPullEvent = pull.get("event")
	_expect(start.visible and start.continue_button.visible and start.new_season_button.visible
			and start.new_career_button.visible
			and not start.practice_button.visible and not start.settings_button.visible,
			"continue, a new season or a new career")
	await _shot("7_continue")
	_tap(start.continue_button)
	await _frames(2)
	var info := event.get_event()
	_expect(start.visible and start.practice_button.visible and info.get("index", -1) == 1,
			"continued at the second event: %s" % info)
	_expect(event.get_season_standings() == standings, "the same championship: %s"
			% [event.get_season_standings()])
	var resumed := event.get_tuning()
	_expect(resumed["ballast_position"] == tuning["ballast_position"]
			and resumed["pressure_bar"] == tuning["pressure_bar"], "the same tuning: %s" % resumed)
	_expect(event.get_garage() == garage, "the same career: %s" % event.get_garage())

	pull = await _launch()
	start = pull.get("start_screen")
	event = pull.get("event")
	# New career on the launch screen asks first; New season then still
	# carries the career over.
	_tap(start.new_career_button)
	await _frames(2)
	_expect(start.continue_button.visible and start.new_career_button.text.begins_with("Sure")
			and event.get_garage()["upgrades"] == garage["upgrades"],
			"a new career at launch asks first")
	_tap(start.new_season_button)
	await _frames(2)
	info = event.get_event()
	_expect(start.visible and info.get("index", -1) == 0
			and int(event.get_season().get("scored", -1)) == 0, "a new season: %s" % info)
	var saved := FileAccess.get_file_as_string(SAVE_PATH)
	_expect(not saved.contains("standings") and saved.contains(str(SEED + 1)),
			"the save is the new season's: %s" % saved)
	_expect(event.get_garage()["money_eur"] == garage["money_eur"]
			and event.get_garage()["upgrades"] == garage["upgrades"],
			"the career carries into the new season: %s" % event.get_garage())

	# The launch choice again: New career on the second tap starts over.
	start.show_choice(event.get_season(), event.get_career())
	_tap(start.new_career_button)
	await _frames(1)
	_tap(start.new_career_button)
	await _frames(2)
	_check_new_career(event, start, "a new career at launch")

	# And from the settings, on the second tap, after buying a part again.
	_expect(event.buy_upgrade(0).is_empty(), "a part bought again")
	var settings: SettingsScreen = pull.get("settings_screen")
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.page_buttons[SettingsScreen.Page.GAME])
	_tap(settings.new_career_button)
	await _frames(2)
	_expect(settings.visible and int(event.get_garage()["upgrades"][0]["level"]) == 1,
			"the first tap only asks")
	_tap(settings.new_career_button)
	await _frames(2)
	_check_new_career(event, start, "a new career from the settings")


# A problem with the pull reported from `screen`: the pull itself goes with
# the message where a file can, else it is saved for the player to attach.
func _check_report(screen: Control, button: TouchButton) -> void:
	var sent: Array = []
	var send: Callable = _pull.get("send_report")
	var outcome := [ProblemReport.Outcome.OPENED]
	_pull.set("send_report", func(title: String, text: String, path: String) -> ProblemReport.Outcome:
		sent.append([title, text, path])
		return outcome[0])
	var said := func() -> String:
		return (screen.get("_saved") as Label).text
	_pull.set("can_attach", true)
	_tap(button)
	await _frames(1)
	_expect(button.visible and button.icon == "mail" and sent.size() == 1, "the envelope: a message")
	if sent.is_empty():
		return
	var path: String = sent[0][2]
	var save: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	_expect(path.begins_with(ProblemReport.DIR) and save is Dictionary
			and (save as Dictionary).get("state_hash", "") == (_pull.get("run") as TractorPullRun)
			.get_state_hash(), "the pull goes with it: %s" % path)
	_expect(String(sent[0][1]).contains("Attached: %s" % path.get_file())
			and String(sent[0][1]).contains(BuildInfo.describe())
			and said.call().contains(ProblemReport.ADDRESS), "what it says: %s" % sent[0][1])
	# Where the file fails to go with it (tried once, then sent without), and
	# where none can: saved, for the player to attach.
	for attach: bool in [true, false]:
		_pull.set("can_attach", attach)
		outcome[0] = ProblemReport.Outcome.NO_FILE if attach else ProblemReport.Outcome.NO_MAIL_APP
		sent.clear()
		_tap(button)
		await _frames(1)
		var words: String = said.call()
		var last: Array = sent.back()
		_expect(sent.size() == (2 if attach else 1) and String(last[2]).is_empty()
				and words.begins_with("Attach ") and words.contains(ProblemReport.ADDRESS),
				"saved, for the player to attach: %s" % words)
		var name := words.trim_prefix("Attach ").get_slice(".json", 0).get_file() + ".json"
		_expect(String(last[1]).contains("attach the file %s" % name), "asked to in the message too")
		var kept := ""
		for dir in RunSave.folders(OS.get_system_dir(OS.SYSTEM_DIR_DOWNLOADS), false):
			if FileAccess.file_exists(dir.path_join(name)):
				kept = dir.path_join(name)
		_expect(not kept.is_empty(), "the file is there: %s" % name)
		if not kept.is_empty():
			DirAccess.remove_absolute(kept)
	_expect(ProblemReport.describe_saved("C:\\Users\\me\\Downloads\\TractorPulling\\a.json", "a.json")
			.begins_with("Attach Downloads/TractorPulling/a.json to"), "its last two folders")
	_expect(ProblemReport.describe_saved("", "a.json").begins_with("The pull could not be saved")
			and ProblemReport.describe_saved(RunSave.PERMISSION_ASKED, "a.json")
			.begins_with("Not sent: allow"), "not saved: what to do")
	_pull.set("send_report", send)
	_pull.set("can_attach", ProblemReport.can_attach())
