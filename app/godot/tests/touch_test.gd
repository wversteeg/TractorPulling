# The touch controls, played on the pull scene with simulated fingers: the
# hand throttle slid open like a lever and left there, the gear tapped up, a
# button let go when the app loses focus, a thumb steering while the other
# holds the throttle, the steering springing back when the thumb lifts, and
# "again" only on a release over it; then the pro layout, picked in the
# settings (the gear on the start screen) and kept in their file, with its
# clutch and left brake on the left and the right brake on the right and the
# clutch's slipping range marked; then tilt steering, with a simulated
# motion sensor. All in practice pulls, where "again" and "menu" work.
# Checks that the run gets the controls and the tractor pulls
# and steers. Exits non-zero if a check fails (scripts/godot_test.sh runs
# it).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/touch_test.gd
extends SceneTree

const THROTTLE_FINGER := 0
const TAP_FINGER := 1
const DRAG_FINGER := 8
# Negative, as iPhone Safari's touch identifiers can arrive in Godot's web
# build (a large number, cut to 32 bits): a finger is any index, not only
# 0 and up.
const STEERING_FINGER := -1640531527
const STUCK_FINGER := 3
const PULL_FRAMES := 300
# Long enough for the easy layout's assist to press the clutch, change
# gear and let it out again.
const SHIFT_FRAMES := 60
const STEER_FRAMES := 60
const SETTINGS_PATH := "user://touch_test_settings.cfg"
# The reference clutch slips between these pedals (data/clutches).
const CLUTCH_FULL_GRIP := 0.3
const CLUTCH_BITE := 0.7
const G_M_S2 := 9.81

var _pull: Node
var _failures := 0
# The simulated sensor's gravity, in the screen's plane.
var _gravity := Vector3.ZERO


func _initialize() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SETTINGS_PATH))
	# Low graphics, as on a slow phone: the software renderer CI plays on
	# is too slow for anti-aliasing and shadows within the test's time.
	var low := GameSettings.new()
	low.graphics = Graphics.Level.LOW
	low.write(SETTINGS_PATH)
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("settings_path", SETTINGS_PATH)
	# The reference tractor as it is, with its powershift step (the club
	# season's garage starts the player without it).
	_pull.set("career_path", "res://tests/data/practice_career.toml")
	# A new season, whatever this machine has saved, and nothing saved.
	_pull.set("save_path", "")
	_pull.set("guide_path", "")
	# A pull from the start line: the whole turn is turn_test.gd's.
	_pull.set("whole_turn", false)
	root.add_child(_pull)
	_play.call_deferred()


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


# Out of a practice pull: the exit button, then Exit, which in practice
# goes back to the start screen without asking.
func _exit_practice(controls: DriveControls) -> void:
	var exit: ExitScreen = _pull.get("exit_screen")
	_tap(controls.exit_button)
	await _frames(1)
	_expect(exit.visible and not exit.confirming and not controls.visible,
			"the exit menu over the pull")
	_tap(exit.exit_button)
	await _frames(2)


func _play() -> void:
	await _frames(2)
	var controls: DriveControls = _pull.get("controls")
	var run: TractorPullRun = _pull.get("run")
	var start: StartScreen = _pull.get("start_screen")
	var setup: SetupScreen = _pull.get("setup_screen")
	# The start screen; "Practice", then the setup screen in the easy layout,
	# and "Pull" starts the pull.
	_expect(start.visible and not controls.visible, "the start screen first")
	_tap(start.practice_button)
	await _frames(2)
	_expect(setup.visible, "the setup screen")
	# A practice pull may be on any track: "›" picks the next, "‹" goes back
	# to the event's own.
	_expect(setup.track_on.visible and setup.track_back.visible, "a practice track to pick")
	var tracks: PackedStringArray = _pull.practice_tracks()
	_tap(setup.track_on)
	await _frames(1)
	_expect(tracks.size() == _pull.track_files().size() - 1,
			"the event's own track offered once, as choice 0: %d of %d"
			% [tracks.size(), _pull.track_files().size()])
	_expect(tracks.size() >= 4 and _pull.get("_practice_track") == 1,
			"the first other track picked: %d of %d" % [_pull.get("_practice_track"), tracks.size()])
	# The loading screen at once, over the pit board; the pull stands still
	# behind it, and a tap or the phone's back does nothing.
	var loading: LoadingScreen = _pull.get("loading_screen")
	var pressure_at := setup.pressure_slider.get_global_rect()
	_touch(DRAG_FINGER, pressure_at.position + pressure_at.size * Vector2(0.2, 0.5), true)
	var pressure := setup.pressure_slider.value
	_tap(setup.pull_button)
	_expect(loading.visible and setup.visible, "loading as Pull is tapped")
	_tap(setup.back_button)
	_drag(DRAG_FINGER, setup.pressure_slider.get_global_rect().get_center())
	_expect(setup.pressure_slider.value == pressure, "a finger still on a slider moves it no more")
	_touch(DRAG_FINGER, setup.pressure_slider.get_global_rect().get_center(), false)
	_expect(_pull.go_back(), "back waits for the pull")
	var stood_still := true
	var loaded_behind := false
	for i in 60:
		await process_frame
		if not loading.visible:
			break
		if _pull.get("screen") == _pull.Screen.PULLING:
			loaded_behind = true
			stood_still = stood_still and float(run.get_snapshot()["time_s"]) == 0.0
	_expect(not loading.visible and loaded_behind and stood_still and controls.visible
			and not (_pull.get("warm_up") as WarmUp).is_busy(),
			"the pull, loaded and warmed up, starts as the loading screen goes")
	await _frames(1)
	var dimensions: Dictionary = run.get_dimensions()
	_expect(String(_pull.get("_title")).ends_with(_pull.track_name_of(tracks[0]))
			and not dimensions.is_empty(), "practice on it: %s" % _pull.get("_title"))
	await _exit_practice(controls)
	_tap(start.practice_button)
	await _frames(2)
	_tap(setup.track_back)
	await _frames(1)
	_expect(_pull.get("_practice_track") == 0, "back to the event's own track")
	await _tap_pull(setup)
	_expect(controls.visible and not setup.visible, "the pull's controls after Pull")
	var throttle := controls.throttle_slider.get_global_rect()
	var steering := controls.steering_slider.get_global_rect()

	# Every control is on the screen, where a thumb can reach it.
	_expect_on_screen([controls.steering_slider, controls.throttle_slider, controls.gear_up,
			controls.gear_down, controls.gear_readout, controls.camera_button,
			controls.restart_button,
			controls.exit_button])
	_expect(run.get_layout() == "easy" and not controls.clutch_slider.visible
			and not controls.brake_left_slider.visible, "the easy layout, without clutch or brakes")
	# No brake hold: on a pulling tractor the clutch is too heavy to hold
	# with the brakes pressed too.
	_expect(not "hold_button" in controls, "no HOLD button")

	# A touch on no control changes nothing.
	_touch(TAP_FINGER, Vector2(640.0, 300.0), true)
	_touch(TAP_FINGER, Vector2(640.0, 300.0), false)
	_expect(controls.throttle() == 0.0 and controls.gear == 0, "a touch off the controls")

	# The gear: down from neutral is reverse, and no further; up from it
	# neutral again, and up stops at the top gear.
	_tap(controls.gear_down)
	_expect(controls.gear == -1, "reverse below neutral: %d" % controls.gear)
	_tap(controls.gear_down)
	_expect(controls.gear == -1, "nothing below reverse")
	_tap(controls.gear_up)
	_expect(controls.gear == 0, "up from reverse: neutral")
	for i in controls.gear_count + 2:
		_tap(controls.gear_up)
	_expect(controls.gear == controls.gear_count, "the top gear is the last")
	# The readout between the buttons shows the gear in and the one asked
	# for; it is not a button.
	_tap(controls.gear_readout)
	_expect(controls.gear == controls.gear_count, "the readout is not a button")
	controls.show_gear(0)
	_expect(controls.gear_readout.text == "N › %d" % controls.gear_count
			and controls.gear_readout.selected, "asked for, waiting: %s" % controls.gear_readout.text)
	for i in controls.gear_count:
		_tap(controls.gear_down)
	_expect(controls.gear == 0, "down to neutral")
	controls.show_gear(0)
	_expect(controls.gear_readout.text == "N" and not controls.gear_readout.selected,
			"in neutral: %s" % controls.gear_readout.text)
	for i in 6:
		_tap(controls.gear_up)
	_expect(controls.gear == 6, "six taps up: 6th gear")

	# A gear button pressed when the app loses focus lets go, so the next
	# finger still works it.
	_touch(STUCK_FINGER, controls.gear_up.get_global_rect().get_center(), true)
	controls.gear_up.notification(Node.NOTIFICATION_APPLICATION_FOCUS_OUT)
	_tap(controls.gear_down)
	_tap(controls.gear_down)
	_expect(controls.gear == 5, "the button works after focus loss: %d" % controls.gear)
	_tap(controls.gear_up)

	# The hand throttle is moved like a lever: a touch in its middle does not
	# open it; sliding from the bottom past the top does, and it stays open
	# when the finger lifts.
	_touch(THROTTLE_FINGER, throttle.get_center(), true)
	_touch(THROTTLE_FINGER, throttle.get_center(), false)
	_expect(controls.throttle() == 0.0, "a touch alone leaves the throttle: %s" % controls.throttle())
	var low := Vector2(throttle.get_center().x, throttle.end.y - 1.0)
	var top := Vector2(throttle.get_center().x, throttle.position.y - 10.0)
	_touch(THROTTLE_FINGER, low, true)
	_drag(THROTTLE_FINGER, throttle.get_center())
	_expect(absf(controls.throttle() - 0.5) < 0.01, "half the slide, half open: %s"
			% controls.throttle())
	_drag(THROTTLE_FINGER, top)
	_touch(THROTTLE_FINGER, top, false)
	_expect(controls.throttle() == 1.0, "the throttle open: %s" % controls.throttle())

	await _frames(PULL_FRAMES)
	var s := run.get_snapshot()
	_expect(s["gear"] == 6, "the run is in 6th: %s" % s["gear"])
	_expect(controls.gear_readout.text == "6" and not controls.gear_readout.selected,
			"the readout shows 6th: %s" % controls.gear_readout.text)
	_expect(float(s["throttle"]) == 1.0, "the run has the throttle open")
	_expect(float(s["tractor_speed_m_s"]) > 0.5, "the tractor pulls: %s m/s" % s["tractor_speed_m_s"])

	# Under way the gearbox goes down only by its powershift: this tractor's
	# (the practice garage's first level) steps one gear down, once. A second
	# "-" is not taken, by the controls or by the run.
	_expect(int(s["lowest_gear"]) == 5, "under way, 5th at the lowest: %s" % s["lowest_gear"])
	_tap(controls.gear_down)
	await _frames(3)
	_expect(controls.gear == 5 and int(run.get_snapshot()["gear"]) == 5,
			"one gear down under load: %d" % int(run.get_snapshot()["gear"]))
	_tap(controls.gear_down)
	await _frames(3)
	_expect(controls.gear == 5 and int(run.get_snapshot()["gear"]) == 5
			and int(run.get_snapshot()["lowest_gear"]) == 5,
			"no second gear down: %d" % int(run.get_snapshot()["gear"]))
	# Out to neutral (the gamepad's X) and "+" again: back into the lowest
	# gear there is, not stuck in neutral below it.
	controls.set_gear(0)
	await _frames(3)
	_expect(controls.gear == 0, "neutral under way: %d" % controls.gear)
	_tap(controls.gear_up)
	await _frames(SHIFT_FRAMES)
	_expect(controls.gear == 5 and int(run.get_snapshot()["gear"]) == 5,
			"up from neutral, back in 5th: %d" % int(run.get_snapshot()["gear"]))

	# Steering with one thumb while the other holds the throttle: full left at
	# the slider's left end, the wheels turning left at the steering rate.
	_touch(THROTTLE_FINGER, throttle.position + Vector2(1.0, 1.0), true)
	_drag(THROTTLE_FINGER, top)
	var left_end := Vector2(steering.position.x - 10.0, steering.get_center().y)
	_touch(STEERING_FINGER, steering.get_center(), true)
	_expect(absf(controls.steering()) < 0.01, "the slider's middle steers straight")
	_drag(STEERING_FINGER, left_end)
	_expect(controls.steering() == 1.0, "the left end steers left: %s" % controls.steering())
	_expect(controls.throttle_slider.is_held(), "the throttle is still held")
	await _frames(STEER_FRAMES)
	s = run.get_snapshot()
	_expect(float(s["steering_rad"]) > 0.0, "the front wheels turn left: %s" % s["steering_rad"])
	_expect(float(s["throttle"]) == 1.0, "the throttle stays open while steering")

	# The thumb lifts: the slider springs back to straight ahead.
	_touch(STEERING_FINGER, left_end, false)
	_expect(controls.steering() == 0.0, "the steering springs back")
	_expect(not controls.steering_slider.is_held(), "the slider is let go")

	# Closing the throttle: dragged to the bottom.
	var bottom := Vector2(throttle.get_center().x, throttle.end.y + 10.0)
	_drag(THROTTLE_FINGER, bottom)
	_touch(THROTTLE_FINGER, bottom, false)
	_expect(controls.throttle() == 0.0, "the throttle closed: %s" % controls.throttle())

	# Again fires only when the finger lifts on it: a touch that slides off
	# leaves the run going.
	var time_s := float(run.get_snapshot()["time_s"])
	var again := controls.restart_button.get_global_rect()
	_touch(TAP_FINGER, again.get_center(), true)
	_touch(TAP_FINGER, again.get_center() + Vector2(0.0, again.size.y), false)
	await _frames(2)
	# The run may have ended (off the lane), but it was not started again.
	_expect(time_s > 1.0 and float(run.get_snapshot()["time_s"]) >= time_s,
			"a touch slid off again does nothing")

	# Again: the pit board first, its Back to the menu; Pull from it
	# starts again, in neutral with the throttle closed.
	_tap(controls.restart_button)
	await _frames(2)
	_expect(setup.visible and setup.back_button.visible and not controls.visible,
			"again: the pit board, with Back")
	await _pull_again()
	s = run.get_snapshot()
	_expect(float(s["time_s"]) < 0.1, "a new run: %s s" % s["time_s"])
	_expect(controls.gear == 0 and controls.throttle() == 0.0, "the controls are reset")

	await _play_pro(controls, run)
	await _play_tilt(controls, run)
	await _check_camera_at_next_launch()

	print("touch test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


# A problem reported from the settings: the build, the device and the
# settings in the message, the career with it where a file can go, and what
# the player is told. The report before leaves no file behind.
func _check_report(settings: SettingsScreen) -> void:
	_tap(settings.page_buttons[SettingsScreen.Page.GAME])
	_expect_on_screen([settings.report_button])
	var sent: Array = []
	var send: Callable = _pull.get("send_report")
	var save_path: String = _pull.get("save_path")
	var outcome := [ProblemReport.Outcome.OPENED]
	_pull.set("send_report", func(title: String, text: String, path: String) -> ProblemReport.Outcome:
		sent.append([title, text, path])
		return outcome[0])
	var career := "user://touch_test_report.toml"
	var file := FileAccess.open(career, FileAccess.WRITE)
	file.store_string("a = 1\n")
	file.close()
	ProblemReport.keep("old", "old.json")
	var ready: bool = _pull.get("_event_ready")
	_pull.set("_event_ready", false)
	_pull.set("save_path", career)
	_pull.set("can_attach", true)
	_tap(settings.report_button)
	await _frames(1)
	var hint: Label = settings.get("_hint")
	_expect(sent.size() == 1 and hint.text == "Your mail app opens. Or write to %s."
			% ProblemReport.ADDRESS, "the report's message opened: %s" % hint.text)
	if not sent.is_empty():
		var text: String = sent[0][1]
		_expect(String(sent[0][0]).contains(BuildInfo.describe()) and text.contains(OS.get_name())
				and text.contains(" controls, ") and text.contains("graphics, "),
				"the build, the device and the settings: %s" % text)
		_expect(FileAccess.get_file_as_string(sent[0][2]) == "a = 1\n"
				and DirAccess.get_files_at(ProblemReport.DIR)
				== PackedStringArray([ProblemReport.CAREER_FILE]), "the career goes with it, alone")
	# The career fails to go with it: sent without, and it says so.
	outcome[0] = ProblemReport.Outcome.NO_FILE
	sent.clear()
	_tap(settings.report_button)
	await _frames(1)
	_expect(sent.size() == 2 and String(sent[1][2]).is_empty()
			and String(sent[1][1]).contains("Career not attached"), "sent without the career")
	_pull.set("can_attach", false)
	outcome[0] = ProblemReport.Outcome.NO_MAIL_APP
	sent.clear()
	_tap(settings.report_button)
	await _frames(1)
	_expect(sent.size() == 1 and String(sent[0][2]).is_empty()
			and not String(sent[0][1]).contains(ProblemReport.CAREER_FILE)
			and hint.text.begins_with("No mail app opened"), "no file, no mail app: %s" % hint.text)
	_expect(ProblemReport.mail_link("a b & c", "x\ny?") == "mailto:%s?subject=a%%20b%%20%%26%%20c&body=x%%0D%%0Ay%%3F"
			% ProblemReport.ADDRESS, "the link: %s" % ProblemReport.mail_link("a b & c", "x\ny?"))
	DirAccess.remove_absolute(career)
	_pull.set("save_path", save_path)
	_pull.set("_event_ready", ready)
	_pull.set("send_report", send)
	_pull.set("can_attach", ProblemReport.can_attach())


# The licences from the settings: every page full of text, the game's own as
# the repository has it, a long page to scroll, and Back to the settings.
func _check_licences(settings: SettingsScreen) -> void:
	var screen: LicencesScreen = _pull.get("licences_screen")
	_tap(settings.page_buttons[SettingsScreen.Page.GAME])
	_expect_on_screen([settings.licences_button, settings.back_button])
	_tap(settings.licences_button)
	await _frames(2)
	_expect(screen.visible and not settings.visible and screen.page == 0,
			"the licences from the settings")
	_expect_on_screen(screen.page_buttons + [screen.back_button])
	var own := FileAccess.get_file_as_string(
			ProjectSettings.globalize_path("res://").path_join("../../LICENSE"))
	_expect(not own.is_empty() and LicencesScreen.sections(0)[0][1] == own.strip_edges(),
			"the game's own licence, as the repository has it")
	for i in LicencesScreen.PAGES.size():
		_tap(screen.page_buttons[i])
		await _frames(2)
		var frames := 0
		while not screen.filled() and frames < 600:
			await process_frame
			frames += 1
		await _frames(2)
		var texts := LicencesScreen.sections(i)
		var shown := "".join((screen.get("_sections") as Node).get_children().map(
				func(l: Label) -> String: return l.text)).replace("\n", "")
		_expect(screen.filled() and texts.all(func(s: PackedStringArray) -> bool:
				return shown.contains((s[0] + s[1]).replace("\n", ""))),
				"page %d whole after %d frames" % [i, frames])
		_expect(screen.page == i and texts.size() >= 2 and texts.all(
				func(s: PackedStringArray) -> bool: return not s[0].is_empty() and s[1].length() > 10),
				"page %d, every licence with its text" % i)
		var scroll: ScrollContainer = screen.get("_scroll")
		_expect(scroll.get_v_scroll_bar().max_value > scroll.size.y
				and scroll.scroll_vertical == 0, "page %d scrolls, from its top" % i)
	# The privacy policy in both languages, section for section.
	var privacy := LicencesScreen.sections(LicencesScreen.PAGES.find("Privacy"))
	Texts.apply("nl")
	var dutch := LicencesScreen.sections(LicencesScreen.PAGES.find("Privacy"))
	Texts.apply(Texts.ENGLISH)
	_expect(privacy.size() == dutch.size() and privacy.size() > 10
			and privacy[0][0] == "Privacy policy of Tractor Pulling"
			and dutch[0][0] == "Privacybeleid van Tractor Pulling",
			"the privacy policy in the player's language")
	# The public page has the same headings, as the shell compares them
	# (scripts/godot_test.sh).
	for section: PackedStringArray in privacy + dutch:
		print("privacy heading: ", section[0])
	var libraries := LicencesScreen.sections(1, true)
	_expect(libraries.size() == LicencesScreen.sections(1, false).size() + 3
			and libraries.back()[1].contains("TERMS AND CONDITIONS FOR USE"),
			"Android's libraries with the Apache licence, in the Android game only")
	var ads := LicencesScreen.sections(1, true, true)
	_expect(ads.size() == libraries.size() + 3
			and ads.all(func(section: PackedStringArray) -> bool: return section[1].length() > 100)
			and ads[4][1].contains("Redistribution"), "the ads' libraries in a game with ads only")
	# Every licence a part of Godot names has its text on the last page.
	var known := Engine.get_license_info()
	for part: Dictionary in Engine.get_copyright_info():
		for piece: Dictionary in part["parts"]:
			for licence: String in String(piece["license"]).replace(" or ", " and ").split(" and "):
				_expect(known.has(licence), "%s's licence has a text: %s" % [part["name"], licence])
	_tap(screen.back_button)
	await _frames(2)
	_expect(settings.visible and not screen.visible, "back to the settings")


# The Haptics menu from the settings: a kind switched off and on again,
# all off, all on, kept in the settings file; Back to the settings.
func _check_haptics_menu(settings: SettingsScreen) -> void:
	var menu: HapticsScreen = _pull.get("haptics_screen")
	var haptics: Haptics = _pull.get("haptics")
	_tap(settings.page_buttons[SettingsScreen.Page.SOUND_AND_PICTURE])
	_expect_on_screen(settings.page_buttons + [
			settings.sound_on_button, settings.sound_off_button, settings.haptics_button])
	_tap(settings.haptics_button)
	await _frames(2)
	_expect(menu.visible and not settings.visible, "the Haptics menu from the settings")
	_expect_on_screen(menu.kind_buttons.values())
	var wheelspin: TouchButton = menu.kind_buttons[Haptics.Kind.WHEELSPIN]
	_expect(wheelspin.selected, "every haptic on to start with")
	_tap(wheelspin)
	_expect(not wheelspin.selected and not haptics.enabled[Haptics.Kind.WHEELSPIN]
			and not bool(GameSettings.read(SETTINGS_PATH).haptics.get("wheelspin", true)),
			"wheelspin off, kept in the settings file")
	_tap(wheelspin)
	_expect(haptics.enabled[Haptics.Kind.WHEELSPIN], "wheelspin on again")
	_tap(menu.all_off_button)
	_expect(haptics.enabled.values().all(func(on: bool) -> bool: return not on)
			and GameSettings.read(SETTINGS_PATH).haptics.values().all(
			func(on: bool) -> bool: return not on), "all off")
	_tap(menu.all_on_button)
	_expect(haptics.enabled.values().all(func(on: bool) -> bool: return on), "all on")
	_expect(GameSettings.read(SETTINGS_PATH).sound and GameSettings.read(SETTINGS_PATH).pro,
			"the other settings kept with the haptics")
	_tap(menu.back_button)
	await _frames(2)
	_expect(settings.visible and not menu.visible, "back to the settings")


# What each kind of haptic gives for a run's snapshots, with a stand-in
# for the phone's vibrator.
func _check_haptics() -> void:
	var felt: Array = []
	var haptics := Haptics.new()
	haptics.vibrate = func(ms: int, strength: float) -> void: felt.append([ms, strength])
	haptics.configure({"clutch_bite_pedal": 0.5, "rated_omega_rad_s": 250.0,
			"take_up_tension_n": 1000.0})
	var base := {"stage": "pulling", "clutch_pedal": 0.8, "gear": 4, "chain_tension_n": 0.0,
			"slip_ratio": 0.0, "engine_running": true, "throttle": 0.0,
			"engine_omega_rad_s": 240.0, "front_axle_load_n": 10000.0}
	# The asked gear the snapshot's, unless given (>= 0).
	var step := func(changes: Dictionary, gear: int = -1, delta: float = 0.02) -> int:
		var s := base.duplicate()
		s.merge(changes, true)
		felt.clear()
		haptics.update(s, gear if gear >= 0 else int(s["gear"]), delta)
		return felt.size()
	step.call({})
	_expect(step.call({"clutch_pedal": 0.3}) == 1, "a tick passing the bite point")
	_expect(step.call({"clutch_pedal": 0.2}) == 0, "nothing past it")
	# The clutch in from here on.
	base["clutch_pedal"] = 0.0
	step.call({})
	_expect(step.call({"gear": 5}) == 1, "a tick for a gear going in")
	base["gear"] = 5
	step.call({})
	_expect(step.call({"slip_ratio": 0.6}) == 1 and step.call({"slip_ratio": 0.6}) == 0,
			"wheelspin buzzes now and then, not every frame")
	_expect(step.call({"throttle": 1.0, "engine_omega_rad_s": 150.0}) == 1,
			"a pulse when the engine lugs")
	_expect(step.call({"throttle": 1.0, "engine_omega_rad_s": 240.0}) == 0,
			"none at its speed")
	step.call({"front_axle_load_n": 0.0}, -1, 0.3)
	_expect(step.call({}) == 1 and float(felt[0][1]) == 1.0, "a thump when the front lands")
	step.call({"stage": "taking_up_slack", "chain_tension_n": 500.0})
	_expect(step.call({"stage": "taking_up_slack", "chain_tension_n": 1500.0}) == 1,
			"the chain coming tight")
	# A gear asked for that does not go in: two short buzzes, once.
	var refused := 0
	for i in 30:
		refused += step.call({}, 2)
	_expect(refused == 2, "a refused gear: two buzzes, %d" % refused)
	# Switched off, a kind is not felt.
	haptics.enabled[Haptics.Kind.WHEELSPIN] = false
	step.call({"slip_ratio": 0.0})
	_expect(step.call({"slip_ratio": 0.9}) == 0, "wheelspin off: nothing")
	# The result: a full pull's three rising buzzes, over the next frames.
	haptics.show_result({"full_pull": true})
	var pattern := 0
	for i in 30:
		pattern += step.call({})
	_expect(pattern == 3, "a full pull: three buzzes, %d" % pattern)
	haptics.show_result({"full_pull": true})
	_expect(step.call({}) == 0, "the result told once")
	# Out of bounds: one long buzz; after a restart a result is told again.
	haptics.restart()
	haptics.show_result({"full_pull": true})
	haptics.restart()
	_expect(step.call({}) == 0, "a restart drops a pattern still to come")
	_expect(haptics.wants_result(), "a restarted pull's result to be told")
	haptics.show_result({"ending": "out_of_bounds"})
	_expect(step.call({}) == 1 and int(felt[0][0]) == Haptics.CHALK_MS, "the chalk line")
	# The easy layout's assist works the clutch: no bite ticks for it.
	haptics.pro = false
	step.call({"clutch_pedal": 0.8})
	_expect(step.call({"clutch_pedal": 0.2}) == 0, "easy layout: no bite tick")


# The exit button in the top right corner, the camera button beside it;
# the exit menu stands the run still, Cancel goes on with it, and the
# settings' Back comes back to the menu.
func _check_exit_menu(controls: DriveControls, run: TractorPullRun) -> void:
	var exit: ExitScreen = _pull.get("exit_screen")
	var settings: SettingsScreen = _pull.get("settings_screen")
	var corner := root.get_visible_rect().end
	var door := controls.exit_button.get_global_rect()
	var camera := controls.camera_button.get_global_rect()
	_expect(door.end.x > corner.x * 0.9 and door.position.y < corner.y * 0.15,
			"the exit button in the top right: %s" % door)
	_expect(camera.end.x <= door.position.x and absf(camera.position.y - door.position.y) < 1.0
			and door.position.x - camera.end.x < door.size.x,
			"the camera button just left of it: %s" % camera)
	_tap(controls.exit_button)
	await _frames(1)
	_expect(exit.visible and exit.settings_button.visible and exit.cancel_button.visible
			and not exit.leave_button.is_visible_in_tree(), "settings, exit and cancel")
	var time := float(run.get_snapshot().get("time_s", 0.0))
	await _frames(5)
	_expect(float(run.get_snapshot().get("time_s", 0.0)) == time, "the run stands still")
	_tap(exit.settings_button)
	await _frames(2)
	_expect(settings.visible and not exit.visible, "the settings from the exit menu")
	_tap(settings.back_button)
	await _frames(2)
	_expect(exit.visible and not settings.visible, "Back: the exit menu again")
	_tap(exit.cancel_button)
	await _frames(5)
	_expect(not exit.visible and controls.visible
			and float(run.get_snapshot().get("time_s", 0.0)) > time, "Cancel: the run goes on")


# The camera button's pick goes into the settings file, by name; the far
# camera without one, or with one unknown. Left in the cab, for
# _check_camera_at_next_launch().
func _check_camera_kept(controls: DriveControls) -> void:
	var cameras: CameraRig = _pull.get("cameras")
	_expect(cameras.view == CameraRig.View.CHASE
			and CameraRig.view_from_name("") == CameraRig.View.CHASE
			and CameraRig.view_from_name("balloon") == CameraRig.View.CHASE, "the far camera first")
	for view: CameraRig.View in [CameraRig.View.CLOSE, CameraRig.View.CAB]:
		_tap(controls.camera_button)
		_expect(cameras.view == view and GameSettings.read(SETTINGS_PATH).view == view,
				"camera %s kept in the settings file" % CameraRig.view_name(view))


# The game closed and started again: the pull is seen from the cab still.
func _check_camera_at_next_launch() -> void:
	_pull.queue_free()
	await process_frame
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	for path: String in ["save_path", "guide_path"]:
		_pull.set(path, "")
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("career_path", "res://tests/data/practice_career.toml")
	_pull.set("whole_turn", false)
	root.add_child(_pull)
	await _frames(2)
	var rig: CameraRig = _pull.get("cameras")
	_expect(rig.cab == null and rig.current_camera() == rig.get("_cameras")[CameraRig.View.CHASE],
			"the cab kept, but no tractor yet: the far camera")
	_tap((_pull.get("start_screen") as StartScreen).practice_button)
	await _frames(2)
	await _tap_pull((_pull.get("setup_screen") as SetupScreen))
	var cameras: CameraRig = _pull.get("cameras")
	_expect(cameras.view == CameraRig.View.CAB and cameras.cab != null and cameras.cab.is_current(),
			"in the cab at the next launch: %s" % CameraRig.view_name(cameras.view))


# Every control in `list` is on the screen, where a thumb can reach it, and
# no two overlap.
func _expect_on_screen(list: Array) -> void:
	var screen := root.get_visible_rect()
	for i in list.size():
		var rect: Rect2 = (list[i] as Control).get_global_rect()
		_expect(rect.has_area() and screen.encloses(rect), "on the screen: %s" % rect)
		for j in range(i + 1, list.size()):
			_expect(not rect.intersects((list[j] as Control).get_global_rect()),
					"controls %d and %d overlap" % [i, j])


# Slides `slider` from just inside one end to past the other: 0 to 1
# (`up`) or 1 to 0.
func _slide(finger: int, slider: TouchSlider, up: bool) -> void:
	var rect := slider.get_global_rect()
	var x := rect.get_center().x
	var low := Vector2(x, rect.end.y - 1.0)
	var high := Vector2(x, rect.position.y + 1.0)
	var past := Vector2(x, rect.position.y - 10.0) if up else Vector2(x, rect.end.y + 10.0)
	_touch(finger, low if up else high, true)
	_drag(finger, past)
	_touch(finger, past, false)


# The pro layout: the layout button switches and starts again; the clutch
# starts pressed and is slipped in with a slide; the brakes brake while held.
func _play_pro(controls: DriveControls, run: TractorPullRun) -> void:
	var start: StartScreen = _pull.get("start_screen")
	var setup: SetupScreen = _pull.get("setup_screen")
	var settings: SettingsScreen = _pull.get("settings_screen")
	await _check_exit_menu(controls, run)
	_check_camera_kept(controls)
	await _exit_practice(controls)
	_expect(start.visible and not controls.visible, "exit: back to the start screen")
	# The gear in the top right corner opens the settings.
	var corner := root.get_visible_rect().end
	var gear := start.settings_button.get_global_rect()
	_expect(gear.end.x > corner.x * 0.9 and gear.position.y < corner.y * 0.1,
			"the gear in the top right: %s" % gear)
	_tap(start.settings_button)
	await _frames(2)
	_expect(settings.visible and not start.visible and settings.easy_button.selected
			and settings.slider_button.selected, "the settings: easy, the slider")
	# The build at the panel's bottom: a development build here, run from
	# the project; an export's file names it.
	_expect(settings.build_label.text == "Development build"
			and not settings.build_label.get_global_rect().intersects(
				settings.back_button.get_global_rect())
			and root.get_visible_rect().encloses(settings.build_label.get_global_rect()),
			"the build at the bottom: %s" % settings.build_label.text)
	_expect(BuildInfo.describe("res://tests/data/build_info.cfg") == "Build 86 · 8206bca",
			"an export's build: %s" % BuildInfo.describe("res://tests/data/build_info.cfg"))
	_expect(BuildInfo.describe("res://tests/data/build_info_pr.cfg") == "Build 86 + PR 87 · e8df148",
			"a pull request's build: %s" % BuildInfo.describe("res://tests/data/build_info_pr.cfg"))
	_tap(settings.pro_button)
	_expect(settings.pro_button.selected and not settings.easy_button.selected, "pro picked")
	_expect(GameSettings.read(SETTINGS_PATH).pro, "pro kept in the settings file")
	# Guidance off, kept in the file, and back on; a file without it reads on.
	_tap(settings.guidance_off_button)
	_expect(settings.guidance_off_button.selected and not GameSettings.read(SETTINGS_PATH).guidance
			and not (_pull.get("hud") as Hud).guidance, "guidance off, kept in the settings file")
	_tap(settings.guidance_on_button)
	_expect(GameSettings.read(SETTINGS_PATH).guidance, "guidance on again")
	var old_file := ConfigFile.new()
	old_file.set_value(GameSettings.SECTION, "pro", true)
	old_file.save("user://touch_test_old_settings.cfg")
	_expect(GameSettings.read("user://touch_test_old_settings.cfg").guidance,
			"a settings file without the guidance reads it on")
	# Debug on: the HUD's debug line, kept in the file, the wheels' surface
	# speed against the ground's; off again. A file without it reads off.
	var hud: Hud = _pull.get("hud")
	_expect(settings.debug_off_button.selected and not hud.debug
			and not GameSettings.read("user://touch_test_old_settings.cfg").debug,
			"debug off at first and in a file without it")
	_expect(root.get_visible_rect().encloses(settings.debug_on_button.get_global_rect())
			and not settings.debug_on_button.get_global_rect().intersects(
				(settings.get("_hint") as Label).get_global_rect()),
			"the debug row on the panel, clear of the hint")
	_tap(settings.debug_on_button)
	_expect(settings.debug_on_button.selected and hud.debug
			and GameSettings.read(SETTINGS_PATH).debug
			and GameSettings.read(SETTINGS_PATH).guidance, "debug on, kept in the settings file")
	# Graphics: as the file has them (low, set up for the test), a file
	# without them at the device's default, and one from before the three
	# levels (high or low) read as high or low.
	var sun: DirectionalLight3D = _pull.get("sun")
	_tap(settings.page_buttons[SettingsScreen.Page.SOUND_AND_PICTURE])
	_expect(settings.graphics_high_button.is_visible_in_tree()
			and not settings.debug_on_button.is_visible_in_tree()
			and settings.page_buttons[SettingsScreen.Page.SOUND_AND_PICTURE].selected,
			"a page of the settings at a time")
	_expect(settings.graphics_low_button.selected and not Art.high_quality
			and root.msaa_3d == Viewport.MSAA_DISABLED and not sun.shadow_enabled
			and root.scaling_3d_scale < 1.0
			and GameSettings.read("user://touch_test_old_settings.cfg").graphics
					== Graphics.default_level(),
			"graphics low as kept: no shadows, no smoothing, a lower resolution; a file "
			+ "without them at the device's default")
	var old := ConfigFile.new()
	old.set_value(GameSettings.GRAPHICS_SECTION, "high", true)
	old.save("user://touch_test_two_levels.cfg")
	var old_high := GameSettings.read("user://touch_test_two_levels.cfg").graphics
	old.set_value(GameSettings.GRAPHICS_SECTION, "high", false)
	old.save("user://touch_test_two_levels.cfg")
	_expect(old_high == Graphics.Level.HIGH
			and GameSettings.read("user://touch_test_two_levels.cfg").graphics
					== Graphics.Level.LOW,
			"a file from before the three levels: high as high, low as low")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://touch_test_two_levels.cfg"))
	_expect(root.get_visible_rect().encloses(settings.graphics_high_button.get_global_rect())
			and not settings.graphics_low_button.get_global_rect().intersects(
				settings.graphics_medium_button.get_global_rect())
			and not settings.graphics_medium_button.get_global_rect().intersects(
				settings.graphics_high_button.get_global_rect()),
			"the graphics row's three buttons on the panel, apart")
	var coat := Art.metal_paint(Color.RED)
	_tap(settings.graphics_medium_button)
	_expect(settings.graphics_medium_button.selected and not Art.high_quality
			and not coat.clearcoat_enabled and root.msaa_3d == Viewport.MSAA_2X
			and sun.shadow_enabled and is_equal_approx(root.scaling_3d_scale, 1.0)
			and Graphics.tires_squash()
			and GameSettings.read(SETTINGS_PATH).graphics == Graphics.Level.MEDIUM,
			"graphics medium: shadows, 2x smoothing, the full resolution, squashed tires, "
			+ "no clear coat, kept in the settings file")
	_tap(settings.graphics_high_button)
	_expect(settings.graphics_high_button.selected and Art.high_quality
			and coat.clearcoat_enabled and root.msaa_3d == Viewport.MSAA_4X
			and GameSettings.read(SETTINGS_PATH).graphics == Graphics.Level.HIGH,
			"graphics high: the clear coat and 4x smoothing on, kept in the settings file")
	_tap(settings.graphics_low_button)
	_expect(not Art.high_quality and not coat.clearcoat_enabled
			and root.msaa_3d == Viewport.MSAA_DISABLED and not Graphics.tires_squash()
			and Graphics.particles(40) == 20
			and GameSettings.read(SETTINGS_PATH).graphics == Graphics.Level.LOW,
			"graphics low again: round tires, half the particles")
	# The tractor built next has the level's particles.
	var view: TractorView = _pull.get("tractor_view")
	view.build((_pull.get("run") as TractorPullRun).get_dimensions())
	var dirt: Array[DirtSpray] = view.get("_dirt")
	_expect(not dirt.is_empty() and dirt[0].clod_amount() == Graphics.particles(DirtSpray.CLODS),
			"the next tractor built throws the low level's dirt: %d" % [
				dirt[0].clod_amount() if not dirt.is_empty() else -1])
	# No fine spray at the low level; all of it from the medium one.
	var low_spray := dirt[0].spray_amount() if not dirt.is_empty() else -1
	var level := Graphics.level
	Graphics.level = Graphics.Level.MEDIUM
	var medium := DirtSpray.new()
	var medium_spray := medium.spray_amount()
	var all_spray := Graphics.particles(DirtSpray.SPRAY)
	medium.free()
	Graphics.level = level
	_expect(low_spray == 0 and medium_spray == all_spray,
			"the fine spray none at low, all at medium: %d, %d" % [low_spray, medium_spray])
	# The practice pull's tractor, both sides' wheels at 10 m/s on the
	# surface, the tractor at 7.5 m/s.
	var dimensions := (_pull.get("run") as TractorPullRun).get_dimensions()
	hud.build(dimensions)
	var wheel_rad_s := 10.0 / float(dimensions["rear_tire_radius_m"])
	var line := hud.debug_text({"rear_left_omega_rad_s": wheel_rad_s,
			"rear_right_omega_rad_s": wheel_rad_s, "tractor_speed_m_s": 7.5, "slip_ratio": 0.25})
	_expect(line.begins_with("wheels  36.0 km/h") and line.contains("ground  27.0 km/h")
			and line.contains("slip  25 %"), "the debug line: %s" % line)
	_tap(settings.page_buttons[SettingsScreen.Page.DRIVING])
	_tap(settings.debug_off_button)
	_expect(not hud.debug and not GameSettings.read(SETTINGS_PATH).debug, "debug off again")
	_tap(settings.page_buttons[SettingsScreen.Page.SOUND_AND_PICTURE])
	# The frame rate: off at first and in a file without it; on, kept in
	# the file, shown just under the exit button at the top right; off again.
	_expect(settings.fps_off_button.selected and hud.fps_shown().is_empty()
			and not GameSettings.read("user://touch_test_old_settings.cfg").fps,
			"no frame rate at first and in a file without it")
	_expect_on_screen([settings.fps_on_button, settings.fps_off_button])
	_tap(settings.fps_on_button)
	hud._process(1.0)
	var exit_rect := (_pull.get("controls") as DriveControls).exit_button.get_global_rect()
	var fps_rect := hud.fps_rect()
	_expect(settings.fps_on_button.selected and hud.show_fps
			and hud.fps_shown().ends_with(" fps") and GameSettings.read(SETTINGS_PATH).fps
			and root.get_visible_rect().encloses(fps_rect)
			and fps_rect.position.y >= exit_rect.end.y
			and fps_rect.position.y < exit_rect.end.y + 2.0 * DriveControls.GAP
			and absf(fps_rect.end.x - exit_rect.end.x) < 1.0,
			"the frame rate on, kept, under the buttons: %s at %s, exit %s"
			% [hud.fps_shown(), fps_rect, exit_rect])
	_expect(Hud.fps_text(59.6) == "60 fps", "the frame rate's text: %s" % Hud.fps_text(59.6))
	_tap(settings.fps_off_button)
	_expect(not hud.show_fps and hud.fps_shown().is_empty()
			and not GameSettings.read(SETTINGS_PATH).fps, "the frame rate off again")
	# The frame rate's cap: 60 at first and in a file without it, or with a
	# rate it does not know; 30 and 120 each at once and kept in the file.
	var odd := ConfigFile.new()
	odd.set_value(GameSettings.GRAPHICS_SECTION, "frame_rate", 0)
	odd.save("user://touch_test_odd_rate.cfg")
	_expect(Engine.max_fps == 60 and settings.frame_rate_buttons[1].selected
			and GameSettings.read("user://touch_test_old_settings.cfg").frame_rate == 60
			and GameSettings.read("user://touch_test_odd_rate.cfg").frame_rate == 60,
			"at most 60 fps at first: %d" % Engine.max_fps)
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://touch_test_odd_rate.cfg"))
	for i: int in [0, 2, 1]:
		var button := settings.frame_rate_buttons[i]
		_expect(root.get_visible_rect().encloses(button.get_global_rect())
				and not button.get_global_rect().intersects(
					settings.fps_on_button.get_global_rect()),
				"the %s fps button on the panel, clear of the row below" % button.text)
		_tap(button)
		_expect(button.selected and Engine.max_fps == Graphics.FRAME_RATES[i]
				and GameSettings.read(SETTINGS_PATH).frame_rate == Graphics.FRAME_RATES[i]
				and settings.frame_rate_buttons.filter(func(b: TouchButton) -> bool:
					return b.selected).size() == 1,
				"at most %d fps, kept: %d" % [Graphics.FRAME_RATES[i], Engine.max_fps])
	# Sound off: the engine falls silent, kept in the file; on again. A
	# file without it reads on.
	var sound: EngineSound = _pull.get("engine_sound")
	_tap(settings.sound_off_button)
	sound.show_snapshot({"engine_running": true, "engine_omega_rad_s": 200.0, "throttle": 1.0})
	_expect(settings.sound_off_button.selected and not GameSettings.read(SETTINGS_PATH).sound
			and not sound.enabled and sound.target_volume() == 0.0,
			"sound off: silent, kept in the settings file")
	_expect(GameSettings.read(SETTINGS_PATH).guidance and GameSettings.read(SETTINGS_PATH).pro,
			"the other settings kept with it")
	_tap(settings.sound_on_button)
	_expect(GameSettings.read(SETTINGS_PATH).sound and sound.enabled, "sound on again")
	_expect(GameSettings.read("user://touch_test_old_settings.cfg").sound,
			"a settings file without the sound reads it on")
	await _check_haptics_menu(settings)
	await _check_licences(settings)
	await _check_report(settings)
	_check_haptics()
	_tap(settings.back_button)
	await _frames(2)
	_expect(start.visible and not settings.visible, "done: back to the start screen")
	_tap(start.practice_button)
	await _frames(2)
	await _tap_pull(setup)
	_expect(run.get_layout() == "pro" and controls.pro, "the pro layout")
	_expect_on_screen([controls.steering_slider, controls.throttle_slider, controls.clutch_slider,
			controls.brake_left_slider, controls.brake_right_slider, controls.gear_up,
			controls.gear_down, controls.gear_readout, controls.camera_button,
			controls.restart_button,
			controls.exit_button])
	_expect(controls.clutch() == 1.0, "the clutch starts pressed")
	# The clutch slider marks where the clutch slips, its line at the bite,
	# where the thumb's middle is for those pedals.
	var clutch := controls.clutch_slider
	_expect(clutch.has_band and is_equal_approx(clutch.band_from, CLUTCH_FULL_GRIP)
			and is_equal_approx(clutch.band_to, CLUTCH_BITE)
			and is_equal_approx(clutch.mark, CLUTCH_BITE), "the clutch's range marked")
	_expect(clutch.position_of(CLUTCH_FULL_GRIP) < clutch.position_of(CLUTCH_BITE)
			and clutch.position_of(CLUTCH_BITE) < clutch.size.y, "the bite above the full grip")
	# Each side's pedals under its own thumb: the clutch and the left brake
	# with the steering on the left, the right brake with the throttle.
	var middle := root.get_visible_rect().get_center().x
	for left: Control in [controls.clutch_slider, controls.brake_left_slider]:
		_expect(left.get_global_rect().end.x < middle, "on the left: %s" % left.label)
	_expect(controls.brake_right_slider.get_global_rect().position.x > middle,
			"the right brake on the right")
	_expect(controls.clutch_slider.colour != controls.throttle_slider.colour
			and controls.brake_left_slider.colour != controls.clutch_slider.colour,
			"the controls look different")

	for i in 6:
		_tap(controls.gear_up)
	_slide(THROTTLE_FINGER, controls.throttle_slider, true)
	await _frames(PULL_FRAMES / 3)
	var s := run.get_snapshot()
	_expect(s["gear"] == 6 and float(s["clutch_pedal"]) == 1.0, "in 6th, the clutch pressed")
	_expect(float(s["tractor_speed_m_s"]) < 0.01, "standing on the pressed clutch")

	# The clutch slid in: down from pressed to released, and left there.
	_slide(TAP_FINGER, controls.clutch_slider, false)
	_expect(controls.clutch() == 0.0, "the clutch released: %s" % controls.clutch())
	await _frames(PULL_FRAMES)
	s = run.get_snapshot()
	_expect(float(s["clutch_pedal"]) == 0.0, "the run has the clutch in")
	_expect(float(s["tractor_speed_m_s"]) > 0.5, "the tractor pulls: %s m/s" % s["tractor_speed_m_s"])

	# One gear down with the clutch in: the gearbox's powershift step.
	_tap(controls.gear_down)
	await _frames(2)
	s = run.get_snapshot()
	_expect(s["gear"] == 5 and float(s["clutch_pedal"]) == 0.0, "5th with the clutch in: %s"
			% s["gear"])
	# Once a pull, and under way never down with the clutch either: a
	# second "-" is not taken.
	_tap(controls.gear_down)
	await _frames(2)
	s = run.get_snapshot()
	_expect(s["gear"] == 5 and controls.gear == 5,
			"a second gear down is refused: %s" % s["gear"])

	# A brake brakes while held and comes off when let go.
	var brake := controls.brake_left_slider.get_global_rect()
	_touch(STEERING_FINGER, Vector2(brake.get_center().x, brake.end.y - 1.0), true)
	_drag(STEERING_FINGER, Vector2(brake.get_center().x, brake.position.y - 10.0))
	_expect(controls.brake_left() == 1.0 and controls.brake_right() == 0.0, "the left brake on")
	_touch(STEERING_FINGER, brake.position, false)
	_expect(controls.brake_left() == 0.0, "the left brake off when let go")
	# Off the pull the pedals are latched: the held brake moves the other
	# slider along, and both come off together.
	_touch(STEERING_FINGER, Vector2(brake.get_center().x, brake.end.y - 1.0), true)
	_drag(STEERING_FINGER, Vector2(brake.get_center().x, brake.get_center().y))
	controls.latch_brakes(true)
	_expect(controls.brake_left() > 0.2
			and controls.brake_right_slider.value == controls.brake_left_slider.value,
			"latched: the right brake follows the left: %s, %s"
			% [controls.brake_left(), controls.brake_right()])
	_touch(STEERING_FINGER, brake.position, false)
	controls.latch_brakes(true)
	_expect(controls.brake_left() == 0.0 and controls.brake_right() == 0.0,
			"latched: both off when let go")

	# Back to easy.
	await _exit_practice(controls)
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.easy_button)
	_tap(settings.back_button)
	await _frames(2)
	_tap(start.practice_button)
	await _frames(2)
	await _tap_pull(setup)
	_expect(run.get_layout() == "easy" and not controls.clutch_slider.visible, "back to easy")


# Gravity for a phone rolled `degrees` with its left side down, in the
# screen's plane as Android reports it (up the screen when held upright).
func _tilted(degrees: float) -> Vector3:
	var rad := deg_to_rad(degrees)
	return Vector3(sin(rad), cos(rad), 0.0) * G_M_S2


# Tilt steering, with a simulated sensor: picked in the settings, it hides
# the slider; the phone's angle at Pull is straight ahead (here held
# rolled 20° already), and rolling it further to the left steers left.
func _play_tilt(controls: DriveControls, run: TractorPullRun) -> void:
	var start: StartScreen = _pull.get("start_screen")
	var setup: SetupScreen = _pull.get("setup_screen")
	var settings: SettingsScreen = _pull.get("settings_screen")
	_gravity = _tilted(20.0)
	await _exit_practice(controls)
	# No sensor reports yet as the settings open; then only the accelerometer.
	var read := [Vector3.ZERO, Vector3.ZERO]
	controls.tilt_steering.gravity = func() -> Vector3: return read[0]
	controls.tilt_steering.accelerometer = func() -> Vector3: return read[1]
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.tilt_button)
	await _frames(2)
	var hint: Label = settings.get("_hint")
	_expect(hint.text.contains("no motion sensor"), "no sensor, and it says so: %s" % hint.text)
	read[1] = _tilted(20.0)
	await _frames(2)
	_expect(hint.text.begins_with("Hold the phone"), "the accelerometer will do: %s" % hint.text)
	_expect(controls.tilt_steering.describe().begins_with("Gravity (0.0, 0.0, 0.0), accelerometer ("),
			"both readings for a report: %s" % controls.tilt_steering.describe())
	read[1] = Vector3.ZERO
	_expect(settings.tilt_button.selected and GameSettings.read(SETTINGS_PATH).tilt,
			"tilt picked and kept")
	_tap(settings.back_button)
	await _frames(2)
	_tap(start.practice_button)
	await _frames(2)
	await _tap_pull(setup)
	_expect(not controls.tilt and controls.steering_slider.visible, "no sensor: the slider")
	# It reports once the pull is under way: it takes over, straight ahead.
	read[1] = _tilted(-15.0)
	await _frames(2)
	_expect(controls.tilt and absf(controls.steering()) < 1e-6,
			"a late sensor takes over, straight ahead: %s" % controls.steering())
	# A haptic pulse of a frame hardly steers; a turn of the phone does.
	read[1] = _tilted(75.0)
	await _frames(1)
	read[1] = _tilted(-15.0)
	_expect(absf(controls.steering()) < TiltSteering.shape(20.0),
			"a pulse is smoothed: %s" % controls.steering())
	await _frames(60)
	read[1] = _tilted(-5.0)
	await _frames(60)
	_expect(absf(controls.steering() - TiltSteering.shape(10.0)) < 1e-3,
			"steering by the accelerometer: %s" % controls.steering())
	# Once the tractor has moved, a late sensor leaves the slider there.
	var late := DriveControls.new()
	late.tilt_steering.accelerometer = func() -> Vector3: return read[1]
	late.tilt_steering.gravity = func() -> Vector3: return Vector3.ZERO
	late.set_steering(true)
	late.look_for_tilt(true)
	late.tilt_steering.update(0.0)
	late.look_for_tilt(false)
	_expect(not late.tilt and late.steering_slider.visible, "moved off: the slider stays")
	late.free()
	# From here on with the gravity sensor.
	controls.tilt_steering.gravity = func() -> Vector3: return _gravity
	controls.tilt_steering.centre()
	_expect(controls.tilt and not controls.steering_slider.visible, "tilt: no steering slider")
	_expect(absf(controls.steering()) < 1e-6, "held as at Pull: straight ahead")
	for i in 6:
		_tap(controls.gear_up)
	_slide(THROTTLE_FINGER, controls.throttle_slider, true)
	await _frames(PULL_FRAMES)
	# A tremble of a few degrees stays inside the core's 3 % dead zone.
	_gravity = _tilted(23.0)
	_expect(controls.steering() > 0.0 and controls.steering() < 0.03,
			"3° stays in the dead zone: %s" % controls.steering())
	# Rolled 10° more to the left: gently, well under 10° of the 35° that
	# steer fully.
	_gravity = _tilted(30.0)
	_expect(controls.steering() > 0.0 and controls.steering() < 10.0 / TiltSteering.FULL_TILT_DEG,
			"10° more steers left, gently: %s" % controls.steering())
	_expect(absf(controls.steering() - TiltSteering.shape(10.0)) < 1e-6,
			"10° more steers left: %s" % controls.steering())
	await _frames(STEER_FRAMES)
	_expect(float(run.get_snapshot()["steering_rad"]) > 0.0, "the front wheels turn left: %s"
			% run.get_snapshot()["steering_rad"])
	# Lying flat the roll means nothing: the last steering holds.
	_gravity = Vector3(0.0, 0.0, G_M_S2)
	_expect(absf(controls.steering() - TiltSteering.shape(10.0)) < 1e-6,
			"flat: the steering holds")
	# Past the full tilt to the right: full right.
	_gravity = _tilted(-20.0)
	_expect(TiltSteering.shape(-TiltSteering.FULL_TILT_DEG) == -1.0, "full tilt: full lock")
	_expect(controls.steering() == -1.0, "rolled right past full: %s" % controls.steering())

	# Lying flat at Pull, the first angle it is lifted to is straight ahead.
	_gravity = Vector3(0.0, 0.0, G_M_S2)
	_tap(controls.restart_button)
	await _frames(2)
	await _pull_again()
	_expect(absf(controls.steering()) < 1e-6, "flat at Pull: straight ahead")
	_gravity = _tilted(20.0)
	_expect(absf(controls.steering()) < 1e-6, "lifted to 20°: still straight ahead: %s"
			% controls.steering())
	_gravity = _tilted(30.0)
	_expect(absf(controls.steering() - TiltSteering.shape(10.0)) < 1e-6,
			"then 10° more steers left: %s" % controls.steering())

	# Back to the slider.
	await _exit_practice(controls)
	_tap(start.settings_button)
	await _frames(2)
	_tap(settings.slider_button)
	_tap(settings.back_button)
	await _frames(2)
	_tap(start.practice_button)
	await _frames(2)
	await _tap_pull(setup)
	_expect(not controls.tilt and controls.steering_slider.visible, "back to the slider")


# From the pit board "Again" opened: Pull, a new practice pull.
func _pull_again() -> void:
	await _tap_pull((_pull.get("setup_screen") as SetupScreen))
