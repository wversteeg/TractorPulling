# The guide for a new player, on the shipped career: a first launch starts
# it at the dealer, and its cards lead by simulated taps through buying the
# tractor, the event's board, the pit board, a whole turn (turn_test.gd's
# scripted driver, in the easy layout), the results and the season, to the
# garage and the pump's first stage, the second event, steering by tilting
# (a phone's gravity made up), round the garage's parts, and the third event
# in the pro layout, its clutch explained. Then the
# lessons: in the classes with the most parts everything is bought, and
# each part's card must come on the pit board, and the hints that wait for
# their moment in a pull. Checks that each card shows once, in the order the
# player gets there, on the screen, clear of the control it is about; that the run
# waits for a card; that the first event is driven in the easy layout even
# with pro set; and that what was seen is kept, "Skip guide" ends it and the
# settings start it again. With a directory after `--` it also saves a
# screenshot of each card there (that needs a display, or Xvfb).
# Run: godot --headless --fixed-fps 15 --path app/godot --script res://tests/guide_test.gd
extends "res://tests/turn_test.gd"

const SAVE_PATH := "user://guide_test_season.toml"
const GUIDE_PATH := "user://guide_test_guide.cfg"
# The player is no test puller with it: the board, then their pull.
const SEED := 2026
const TAP_FINGER := 1
# The easy layout turns the wheels fully at this share of the steering's
# travel (data/controls/easy.toml).
const STEER_SHARE := 0.6
const PULLING_GEAR := 5
# Fully built, in a gear tall enough to bog the engine.
const BUILT_GEAR := 7
const EXPECTED: Array[String] = ["welcome", "dealer_pick", "dealer_buy", "start_event",
	"event_rivals", "event_pull", "setup_track", "setup_pressure", "setup_gear", "setup_pull",
	"run_steer", "run_gears", "run_gas", "run_past", "run_reverse", "run_slack", "run_flag",
	"hint_go", "hint_steer", "hint_weight", "hint_stop", "run_release", "run_home", "result",
	"event_finished", "event_end", "sponsor", "season", "garage_go", "garage_pump", "pump_dyno",
	"pump_buy", "pump_fitted", "tilt_offer", "lesson_engine_torque", "run_tilt", "tour_go",
	"tour_tires", "tour_weight", "tour_drawbar", "tour_revs", "tour_powershift", "tour_end",
	"third_event", "pro_offer", "pro_clutch", "pro_gears", "pro_brakes", "pro_slack", "pro_flag",
	"hint_pro_go", "pro_release"]
# The events the guide leads through.
const EVENTS := 3
# These may or may not show: they depend on how the pull and the driving go.
const SOMETIMES: Array[String] = ["hint_go", "hint_steer", "hint_weight", "hint_stop", "run_home",
	"run_release", "event_test", "restart", "hint_engine_torque", "hint_pro_go",
	"pro_release"]
const GARAGES := "res://data/garages"
# The career's rungs whose garages the lessons are walked through on: the
# Sport 2.5 t's, the Supersport 4.5 t's, Pro Stock's and Super Stock's.
const LESSON_RUNGS: Array[int] = [0, 6, 8, 10]
const TEST_MONEY_EUR := 10_000_000
# The hints that wait for their moment in the pull, by the rung they are
# pulled for on: the engine bogs, the tractor sits on its wheelie bar.
const HINTS_IN_A_PULL := {
	0: ["hint_load_downshift_gears", "hint_ballast_kg", "hint_hitch_height_m"]}

var _shots := ""
var _card: GuideCard
var _gear := PULLING_GEAR


func _initialize() -> void:
	# The phone's screen, also headless: its window is square there.
	root.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
	var settings := GameSettings.new()
	settings.graphics = Graphics.Level.LOW
	settings.write(SETTINGS_PATH)
	for path: String in [SAVE_PATH, GUIDE_PATH]:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_shots = args[0]
	_launch()
	_play.call_deferred()


func _launch() -> void:
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("season_seed", SEED)
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("save_path", SAVE_PATH)
	_pull.set("guide_path", GUIDE_PATH)
	_pull.set("driver", _drive_easy)
	root.add_child(_pull)
	_card = _pull.get("guide_card")
	# A phone held upright, with the sensor to steer by tilting.
	(_pull.get("controls") as DriveControls).tilt_steering.gravity = func() -> Vector3:
		return Vector3(0.0, -9.81, 0.0)


# turn_test.gd's driver on the easy layout, in the first class's gear.
func _drive_easy(s: Dictionary) -> Array:
	var c := _drive(s)
	c[3] = float(c[3]) * STEER_SHARE
	if s["stage"] in ["waiting_for_the_flag", "pulling"]:
		c[2] = _gear
	return c


func _touch(at: Vector2, pressed: bool) -> void:
	var event := InputEventScreenTouch.new()
	event.index = TAP_FINGER
	event.position = at
	event.pressed = pressed
	root.push_input(event, true)


func _tap(control: Control) -> void:
	var at := control.get_global_rect().get_center()
	_touch(at, true)
	_touch(at, false)


func _play() -> void:
	_check_place()
	_check_steps()
	_check_every_part_has_a_lesson()
	await _frames(3)
	var event: TractorPullEvent = _pull.get("event")
	var run: TractorPullRun = _pull.get("run")
	var guide: Guide = _pull.get("guide")
	_expect(guide.on, "a first launch starts the guide")
	_pull.set("pro", true)
	_expect(not _pull.call("drives_pro"), "the first event in the easy layout, with pro set")
	_pull.set("pro", false)
	var shown: Array[String] = []
	var frames := 0
	var set_up := false
	while frames < 4 * EVENTS * MAX_FRAMES and not guide.seen(EXPECTED.back()):
		await process_frame
		frames += 1
		if _pull.get("screen") == _pull.Screen.PULLING and not set_up:
			set_up = true
			var dimensions := run.get_dimensions()
			_chain_m = dimensions["chain_length_m"]
			var bay: Vector3 = _pull.get("venue_view").bays()[0]
			_bay = Vector2(bay.x, -(float(dimensions["lane_width_m"]) / 2.0 + bay.y))
			_path = []
			_home = []
			var scored := int(event.get_season().get("scored", 0))
			var first := scored == 0
			_expect(run.get_layout() == ("pro" if scored == 2 else "easy"),
					"easy until pro was offered: %s in event %d" % [run.get_layout(), scored + 1])
			_expect((_pull.get("controls") as DriveControls).tilt != first,
					"tilting only once it was offered")
		elif _pull.get("screen") != _pull.Screen.PULLING:
			set_up = false
		var id := _card.step_shown()
		if id.is_empty():
			_go_on()
			continue
		if shown.is_empty() or id != shown.back():
			_expect(id not in shown, "each step once: %s again" % id)
			shown.append(id)
			await _check_card(id, run)
			if _card.step_shown() == id and _card.shows_card():
				_answer(id)
	_expect(frames < 4 * EVENTS * MAX_FRAMES, "through the events: at %s" % shown.back())
	var must := EXPECTED.filter(func(id: String) -> bool: return id not in SOMETIMES)
	var got := shown.filter(func(id: String) -> bool: return id not in SOMETIMES)
	_expect(got == must, "every card in order: %s" % [shown])
	print("the guide's cards: ", ", ".join(shown))
	var pump := GarageScreen.upgrade_line(event.get_garage(), "engine_torque")
	_expect(int(pump["level"]) == 1, "the pump's first stage bought")
	_expect(GameSettings.read(SETTINGS_PATH).tilt and GameSettings.read(SETTINGS_PATH).pro,
			"tilt steering and the pro layout kept in the settings")
	await _check_kept_and_skipped()
	await _check_a_career_under_way()
	for rung in LESSON_RUNGS:
		await _check_lessons(rung)
		if HINTS_IN_A_PULL.has(rung):
			await _check_hints(rung, HINTS_IN_A_PULL[rung])
	print("guide test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


# What a card looks like on the screen; over a pull, that the run waits.
func _check_card(id: String, run: TractorPullRun) -> void:
	var step := Guide._find(id)
	await _frames(1)
	if _shots != "":
		await _frames(2)
		root.get_texture().get_image().save_png("%s/%s.png" % [_shots, id])
	if step.get("hint", false):
		var readout := (_pull.get("controls") as DriveControls).gear_readout.get_global_rect()
		_expect(not _card.hint_rect().intersects(readout), "%s clear of the gear: %s, %s"
				% [id, _card.hint_rect(), readout])
		return
	var card := _card.card_rect()
	_expect(root.get_visible_rect().encloses(card), "%s on the screen: %s" % [id, card])
	if step.has("target"):
		var target: Rect2 = _pull.call("_guide_target", step["target"])
		_expect(target.has_area() and not card.intersects(target),
				"%s beside its control: %s, %s" % [id, card, target])
	if step["screen"] == "pulling":
		var before := run.get_state_hash()
		await _frames(3)
		_expect(run.get_state_hash() == before, "the run waits for %s" % id)
		if id == "run_steer":
			await _check_back_over_a_card(id, run)


# The phone's back button over a card in a pull: the exit menu without the
# card, and back again to the card, which the run still waits for.
func _check_back_over_a_card(id: String, run: TractorPullRun) -> void:
	var before := run.get_state_hash()
	var exit: ExitScreen = _pull.get("exit_screen")
	_expect(_pull.call("go_back"), "a step back over a card")
	await _frames(3)
	_expect(exit.visible and not _card.visible, "the exit menu, without the card")
	_pull.call("go_back")
	await _frames(3)
	_expect(not exit.visible and _card.shows_card() and _card.step_shown() == id
			and run.get_state_hash() == before, "the card again, the run waiting for it")


# As the player answers a card: does what it asks, or "Got it".
func _answer(id: String) -> void:
	match id:
		"dealer_buy":
			_tap((_pull.get("dealer_screen") as DealerScreen).action_button)
		"start_event", "third_event":
			_tap((_pull.get("start_screen") as StartScreen).event_button)
		"event_pull", "event_finished", "event_end", "season":
			_tap((_pull.get("board") as BoardScreen).first_button)
		"setup_pull":
			_tap((_pull.get("setup_screen") as SetupScreen).pull_button)
		"result":
			_tap((_pull.get("result_screen") as ResultScreen).continue_button)
		"garage_go", "tour_go":
			_tap((_pull.get("start_screen") as StartScreen).garage_button)
		"garage_pump":
			_tap((_pull.get("garage_screen") as GarageScreen).pin_for("engine_torque"))
		"pump_buy":
			_tap((_pull.get("garage_screen") as GarageScreen).buy_button)
		"pump_fitted":
			_tap((_pull.get("garage_screen") as GarageScreen).back_button)
		_:
			_tap(_card.next_button)


# Without a card (a second pull, a choice): on with the event.
func _go_on() -> void:
	var event: TractorPullEvent = _pull.get("event")
	match _pull.get("screen"):
		_pull.Screen.START:
			_tap((_pull.get("start_screen") as StartScreen).event_button)
		_pull.Screen.GARAGE:
			_tap((_pull.get("garage_screen") as GarageScreen).back_button)
		_pull.Screen.EVENT_END, _pull.Screen.SEASON:
			_tap((_pull.get("board") as BoardScreen).first_button)
		_pull.Screen.EVENT:
			if event.get_event().get("turn", "") in ["player_pull", "player_decision", "finished"]:
				_tap((_pull.get("board") as BoardScreen).first_button)
		_pull.Screen.SETUP:
			_tap((_pull.get("setup_screen") as SetupScreen).pull_button)
		_pull.Screen.RESULT:
			_tap((_pull.get("result_screen") as ResultScreen).continue_button)


# A card goes beside its control, on the screen, wherever that is.
func _check_place() -> void:
	var screen := Vector2(1280.0, 720.0)
	var card := Vector2(460.0, 230.0)
	for target: Rect2 in [Rect2(28, 84, 330, 560), Rect2(1100, 8, 156, 48),
			Rect2(1100, 230, 130, 440), Rect2(48, 542, 480, 130), Rect2(676, 440, 280, 204)]:
		var at := Rect2(GuideCard.place(card, target, screen), card)
		_expect(Rect2(Vector2.ZERO, screen).encloses(at) and not at.intersects(target),
				"a card beside %s: %s" % [target, at])


# The steps on their own: ids of their own, the restart's card, a hint gone
# after its time or once it no longer fits, and no guide without a path.
func _check_steps() -> void:
	var ids := {}
	for step in Guide.STEPS:
		_expect(not ids.has(step["id"]), "a step's id of its own: %s" % step["id"])
		ids[step["id"]] = true
	var guide := Guide.read("")
	guide.begin()
	_expect(not guide.on, "no guide without a path")
	guide.on = true
	_expect(guide.step("restart", {}, 0.1).get("id", "") == "restart", "the restart's card")
	guide.next()
	_expect(guide.step("restart", {}, 0.1).is_empty(), "once")
	# Done without its button: gone for good, but not behind the exit menu.
	var deciding := {"player_decision": true}
	guide.step("event", deciding, 0.1)
	guide.next()
	_expect(guide.step("event", deciding, 0.1).get("id", "") == "event_test", "the choice's card")
	guide.step("", {}, 0.1)
	_expect(guide.step("event", deciding, 0.1).get("id", "") == "event_test",
			"back from a screen without a guide")
	guide.step("event", {"finished": true}, 0.1)
	_expect(guide.seen("event_test") and not guide.seen("event_finished"), "chosen: done")
	guide.step("start", {}, 0.1)
	_expect(not guide.seen("event_finished"), "a card asking for a screen waits for it")
	# Pro is offered to who drives easy; its lessons come to who drives pro.
	var third := {"after_second_event": true, "easy_set": true}
	_expect(guide.step("event", third, 0.1).get("id", "") == "pro_offer" and guide.offer() == "pro",
			"pro offered")
	third["easy_set"] = false
	_expect(guide.step("event", third, 0.1).get("id", "") != "pro_offer", "not to a pro driver")
	var driving := {"to_the_sled": true, "standing": true, "pro": true}
	_expect(guide.step("pulling", driving, 0.1).get("id", "") == "pro_clutch", "the clutch")
	guide.from_the_start = false
	_expect(guide.step("pulling", driving, 0.1).is_empty(), "not in a career under way")
	guide.from_the_start = true
	var pulling := {"pulling": true, "gas_not_open": true}
	_expect(guide.step("pulling", pulling, 0.1).get("id", "") == "hint_go", "told to open the gas")
	pulling["gas_not_open"] = false
	_expect(guide.step("pulling", pulling, 0.1).is_empty() and guide.seen("hint_go"),
			"gone once it is open")
	pulling["past_10_m"] = true
	_expect(guide.step("pulling", pulling, 0.1).get("id", "") == "hint_steer", "the next hint")
	_expect(guide.step("pulling", pulling, Guide.HINT_S).is_empty(), "gone after its time")


# Every part and choice of every garage file has its lesson; and one without
# a setting of its own on the pit board a hint in the pull too.
func _check_every_part_has_a_lesson() -> void:
	var named := RegEx.create_from_string("(?m)^(?:part|slot) = \"(\\w+)\"")
	var found := 0
	for file in DirAccess.get_files_at(GARAGES):
		for line in named.search_all(FileAccess.get_file_as_string(GARAGES.path_join(file))):
			var part := line.get_string(1)
			found += 1
			_expect(not Guide._find(Guide.LESSON + part).is_empty(), "%s: a lesson for %s"
					% [file, part])
			_expect(part in Guide.ENGINE_SETTINGS or not Guide._find("hint_" + part).is_empty(),
					"%s: a hint for %s" % [file, part])
	_expect(found > 50, "the garages' parts read: %d" % found)


# A career from before the guide: none of its steps, but a lesson for what
# is bought from now on, kept, and shown once.
func _check_a_career_under_way() -> void:
	_pull.queue_free()
	await _frames(2)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(GUIDE_PATH))
	# With no save there is none under way: a new player's guide is not spent.
	var none := (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	none.set("settings_path", SETTINGS_PATH)
	none.set("save_path", "")
	none.set("guide_path", GUIDE_PATH)
	root.add_child(none)
	await _frames(2)
	_expect(not (none.get("guide") as Guide).on and not FileAccess.file_exists(GUIDE_PATH),
			"no career under way: not begun")
	none.queue_free()
	await _frames(2)
	_launch()
	await _frames(3)
	var guide: Guide = _pull.get("guide")
	_expect(guide.on and not guide.from_the_start, "a career under way: only the lessons")
	_pull.call("show_start")
	await _frames(2)
	_expect(not _card.visible, "nothing to say there: %s" % _card.step_shown())
	var garage: GarageScreen = _pull.get("garage_screen")
	var event: TractorPullEvent = _pull.get("event")
	event.add_money(TEST_MONEY_EUR)
	_pull.call("_show_garage")
	await _frames(2)
	_expect(not _card.visible, "nor in the garage: %s" % _card.step_shown())
	_tap(garage.pin_for("ballast_kg"))
	_tap(garage.buy_button)
	_expect(Guide.read(GUIDE_PATH)._bought.has("ballast_kg"), "the free weight's lesson kept")
	_pull.call("show_start")
	_pull.call("_show_setup", true)
	await _frames(2)
	_expect(_card.step_shown() == "lesson_ballast_kg", "the free weight's: %s" % _card.step_shown())
	_tap(_card.next_button)
	await _frames(2)
	_expect(not _card.visible, "once: %s" % _card.step_shown())


# The pull alone in the easy layout, the gas open, the weights all back and the hitch as high as
# it goes: the hints that wait for their moment come.
func _check_hints(rung: int, hints: Array) -> void:
	var event: TractorPullEvent = _pull.get("event")
	# Built all the way: the first stages alone do not lift the nose far.
	var upgrades: Array = event.get_garage()["upgrades"]
	for i in upgrades.size():
		while event.buy_upgrade(i).is_empty():
			pass
	var tuning := event.get_tuning()
	event.set_tuning(0.0, float(tuning["pressure_bar"]),
			float(tuning["max_hitch_m"]))
	_gear = BUILT_GEAR
	_pull.set("pro", false)
	_pull.set("whole_turn", false)
	_pull.call("_start_practice")
	var shown: Array[String] = []
	for frame in MAX_FRAMES:
		await process_frame
		var id := _card.step_shown()
		if not id.is_empty() and id not in shown:
			shown.append(id)
		if _pull.get("screen") != _pull.Screen.PULLING:
			break
	for hint: String in hints:
		_expect(hint in shown, "rung %d: %s in the pull, of %s" % [rung, hint, shown])
	print("rung %d's hints: %s" % [rung, ", ".join(shown)])
	_pull.set("whole_turn", true)


# All of rung `rung`'s garage bought: a lesson for each part on the pit
# board, on the screen and clear of what it is about; the engine's settings'
# on their page, which a card leads to.
func _check_lessons(rung: int) -> void:
	_pull.call("_new_season", true, rung, false)
	var event: TractorPullEvent = _pull.get("event")
	var guide: Guide = _pull.get("guide")
	var garage: GarageScreen = _pull.get("garage_screen")
	var setup: SetupScreen = _pull.get("setup_screen")
	guide.begin_lessons()
	event.add_money(TEST_MONEY_EUR)
	_expect(event.buy_tractor(0, 0).is_empty(), "rung %d: its tractor" % rung)
	_pull.call("show_start")
	_pull.call("_show_garage")
	var parts := {}
	var offer := event.get_garage()
	for c in (offer.get("choices", []) as Array).size():
		garage.choice_requested.emit(c, 1)
		parts[offer["choices"][c]["slot"]] = true
	for i in (offer["upgrades"] as Array).size():
		garage.buy_requested.emit(i)
		parts[offer["upgrades"][i]["part"]] = true
	_pull.call("show_start")
	_pull.call("_show_setup", true)
	var shown: Array[String] = []
	for guard in 2 * parts.size() + 4:
		await _frames(2)
		var id := _card.step_shown()
		if id.is_empty():
			if setup.page() != "engine":
				break
			_tap(setup.back_button)
			continue
		_expect(id not in shown, "each lesson once: %s" % id)
		shown.append(id)
		await _check_card(id, _pull.get("run"))
		_tap(setup.engine_button if id == Guide.ENGINE_PAGE else _card.next_button)
	for part: String in parts:
		_expect(Guide.LESSON + part in shown, "rung %d: %s's lesson in %s" % [rung, part, shown])
	print("rung %d's lessons: %s" % [rung, ", ".join(shown)])


# Launched again nothing seen comes back; the settings start it again, and
# "Skip guide" ends it for good.
func _check_kept_and_skipped() -> void:
	_pull.queue_free()
	await _frames(2)
	_launch()
	await _frames(3)
	var guide: Guide = _pull.get("guide")
	_expect(guide.on and guide.seen("welcome") and guide.seen("season"), "what was seen is kept")
	_pull.call("show_start")
	await _frames(2)
	_expect(not _card.visible, "nothing seen shows again: %s" % _card.step_shown())
	_expect(_pull.call("drives_pro"), "the settings' layout after the first event")
	_pull.call("_show_settings")
	await _frames(2)
	var settings: SettingsScreen = _pull.get("settings_screen")
	_expect(settings.guide_on_button.selected, "the guide on in the settings")
	_tap(settings.guide_on_button)
	_expect(guide.on and not guide.seen("welcome"), "On while it is on: from the start")
	_tap(settings.guide_off_button)
	_expect(not guide.on and settings.guide_off_button.selected, "off in the settings")
	if _shots != "":
		await _frames(2)
		root.get_texture().get_image().save_png("%s/settings.png" % _shots)
	_tap(settings.guide_on_button)
	_expect(guide.on and not guide.seen("welcome"), "on again, from the start")
	_pull.call("show_start")
	await _frames(2)
	_expect(_card.step_shown() == "tour_go", "its first card here: %s" % _card.step_shown())
	# A touch on the card stays there; on its button it ends the guide.
	var under := _card.card_rect().position + Vector2(8.0, 8.0)
	_touch(under, true)
	_touch(under, false)
	_expect(_card.visible and _pull.get("screen") == _pull.Screen.START, "a touch on the card")
	_tap(_card.skip_button)
	await _frames(2)
	_expect(not _card.visible and not guide.on and not Guide.read(GUIDE_PATH).on,
			"skipped, and kept so")
