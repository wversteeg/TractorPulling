# A whole turn through the pull scene: a practice pull in the pro layout,
# driven by a scripted driver (the scene's `driver`) that follows paths by
# pure pursuit, as tests/turn/turn_test.cpp's does. Out of the bay, past
# the sled into the lane, back up to it in reverse, the slack taken up,
# the pull at the green flag, the chain released, and back to the bay
# round the end of the pull and along the return lane. Checks what the
# scene shows at each stage: the rivals in their bays, the officials' flags
# and the signal lights (green while the pull is good, red to stop),
# the chain on or off, the stopping marker, the guidance line, and the
# result screen only once the tractor is back in its bay.
# Run: godot --fixed-fps 15 --path app/godot --script res://tests/turn_test.gd
extends SceneTree

const SETTINGS_PATH := "user://turn_test_settings.cfg"
# The whole turn is about 150 s of the run's time; at 15 fps that is under
# 2500 frames.
const MAX_FRAMES := 6000
const LOOK_AHEAD_M := 4.0
const ARRIVED_M := 1.0
const WHEELBASE_M := 2.4
const MAX_STEER_RAD := deg_to_rad(40.0)
# The pro layout's steering dead zone (data/controls/pro.toml): the
# control is set past it so the wheels take the angle asked.
const DEAD_ZONE := 0.03
const REVERSE := -1
const PARKED_WITHIN_M := 2.0

var _pull: Node
var _failures := 0
var _path: Array[Vector2] = []
var _next := 0
var _ramp := 0.0
var _clutch := 1.0
var _home: Array[Vector2] = []
var _bay := Vector2.ZERO
var _chain_m := 1.15


func _initialize() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SETTINGS_PATH))
	var scene: PackedScene = load("res://scenes/pull.tscn")
	_pull = scene.instantiate()
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("career_path", _career_path())
	_pull.set("save_path", "")
	_pull.set("guide_path", "")
	root.add_child(_pull)
	_play.call_deferred()


# The career pulled in: another for a test on this driver (tow_test.gd).
func _career_path() -> String:
	return "res://tests/data/practice_career.toml"


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _frames(count: int) -> void:
	for i in count:
		await process_frame


func _play() -> void:
	await _frames(2)
	_pull.set("pro", true)
	_pull.set("driver", _drive)
	_pull.call("_start_practice")
	await _frames(1)
	var run: TractorPullRun = _pull.get("run")
	var dimensions := run.get_dimensions()
	_chain_m = dimensions["chain_length_m"]
	var lane_m: float = dimensions["lane_width_m"]
	var venue: VenueView = _pull.get("venue_view")
	var bay: Vector3 = venue.bays()[0]
	_bay = Vector2(bay.x, -(lane_m / 2.0 + bay.y))
	var s := run.get_snapshot()
	var parked: Array[TractorView] = _pull.get("parked")
	var flagman: Flagman = _pull.get("flagman")
	var end_flagman: Flagman = _pull.get("end_flagman")
	var marker: MeshInstance3D = _pull.get("hitch_marker")
	var hud: Hud = _pull.get("hud")
	var result: ResultScreen = _pull.get("result_screen")

	# In the bay, the rivals in theirs behind it, the flag red and low.
	_expect(s["stage"] == "to_the_sled"
			and Vector2(s["tractor_x_m"], s["tractor_y_m"]).distance_to(_bay) < 1e-6,
			"starts in its bay: %s" % s)
	_expect(is_equal_approx(float(s["tractor_heading_rad"]), bay.z),
			"turned in its bay as the parking is laid out: %s" % s)
	_expect(parked.size() == VenueView.RIVAL_BAYS
			and parked.all(func(t: TractorView) -> bool: return t.visible),
			"the rivals wait in their bays")
	_expect(flagman.visible and flagman.colour_name() == "red", "the official holds the red flag")
	_expect(marker.visible, "the stopping mark in front of the sled")
	_expect(not bool(s["chain_hooked"]), "the chain off")
	_expect(hud.turn_text(s).begins_with("Drive past the sled"), "told where to go")
	_expect(venue.signal_shown() == "off" and hud.signal_shown() == "off",
			"no signal before the chain is on")
	_check_steer_hint(hud)
	_check_front(hud)
	_check_towed_texts(hud)
	_check_reverse_key(_pull.get("controls"))

	var stages: Array[String] = [s["stage"]]
	var backing_up_told := false
	var told_to_stand := false
	var guide_while_taking_up := true
	var no_guide_pulling := true
	var result_too_soon := false
	var flag_green_pulling := true
	var flag_red_before := true
	var chain_on_while_hooked := true
	var green_while_pulling := true
	var red_to_stop := true
	var told_to_stop := false
	var lamp_green := true
	var lamp_red := true
	var distance_held := true
	var sled: SledView = _pull.get("sled_view")
	var ending_told := false
	var ahead_of_the_tractor := true
	var full_pull_m: float = dimensions["full_pull_line_m"]
	# The turn starts with the sled on its transport wheels, lifted before
	# the pull and down again to drive back.
	var transport_down_at_start := sled.transport > 0.9
	var transport_up_pulling := true
	var transport_down_driving_back := false
	# The berm stays on the track where the sled stopped.
	var berm_view: MeshInstance3D = sled.get_node("Berm")
	var berm_left_at := Vector3.INF
	var berm_stays := true
	for frame in MAX_FRAMES:
		await process_frame
		s = run.get_snapshot()
		var stage: String = s["stage"]
		if stage != stages.back():
			stages.append(stage)
		backing_up_told = backing_up_told or hud.turn_text(s).begins_with("Back up:")
		told_to_stand = told_to_stand or hud.turn_text(s).begins_with("Chain tight")
		if stage == "taking_up_slack":
			guide_while_taking_up = guide_while_taking_up and hud.guide_shown()
		if stage == "pulling":
			no_guide_pulling = no_guide_pulling and not hud.guide_shown()
			transport_up_pulling = transport_up_pulling and sled.transport == 0.0
		if stage in ["to_the_parking", "parked"]:
			transport_down_driving_back = transport_down_driving_back or sled.transport == 1.0
		if stage in ["to_the_sled", "taking_up_slack", "waiting_for_the_flag"]:
			flag_red_before = flag_red_before and flagman.colour_name() == "red"
		if stage == "pulling":
			flag_green_pulling = flag_green_pulling and flagman.colour_name() == "green"
		if stage in ["taking_up_slack", "waiting_for_the_flag", "pulling", "releasing"]:
			chain_on_while_hooked = chain_on_while_hooked and bool(s["chain_hooked"])
		if stage == "pulling":
			green_while_pulling = green_while_pulling and end_flagman.colour_name() == "green" \
					and end_flagman.raised() and venue.signal_shown() == "green" \
					and hud.signal_shown() == "green"
			# Down the track from 80 m, in front of the tractor, past the
			# full-pull line too.
			var official_m := -end_flagman.position.z
			ahead_of_the_tractor = ahead_of_the_tractor and official_m >= 80.0 - 1e-3 \
					and official_m > float(s["tractor_x_m"])
		if stage == "pulling" and float(s["chain_tension_n"]) >= sled.lamp_tension_n:
			lamp_green = lamp_green and sled.lamp_shown() == SledView.LAMP_GREEN
		if stage == "releasing":
			lamp_red = lamp_red and sled.lamp_shown() == SledView.LAMP_RED
		if stage == "to_the_parking" and float(s["sled_speed_m_s"]) < 0.0:
			# The sled drives back: the pull's distance stays on the boards.
			distance_held = distance_held and hud.distance_shown() == run.get_result()["distance_m"]
			if berm_left_at == Vector3.INF:
				berm_left_at = berm_view.global_position
			berm_stays = berm_stays and berm_view.visible \
					and berm_view.global_position.distance_to(berm_left_at) < 0.001
		if stage == "releasing":
			red_to_stop = red_to_stop and flagman.colour_name() == "red" and flagman.raised() \
					and end_flagman.colour_name() == "red" and end_flagman.raised() \
					and venue.signal_shown() == "red" and hud.signal_shown() == "red"
			told_to_stop = told_to_stop or hud.turn_text(s).begins_with("Red flag")
			ending_told = ending_told or not hud.ending_shown().is_empty()
		if stage != "parked" and result.visible:
			result_too_soon = true
		if stage == "parked" and result.visible:
			break

	_expect(stages == ["to_the_sled", "taking_up_slack", "waiting_for_the_flag", "pulling",
			"releasing", "to_the_parking", "parked"], "every stage in order: %s" % [stages])
	_expect(told_to_stand, "told to stand ready for the flag")
	_expect(guide_while_taking_up, "the slack gauge shown while taking up the slack")
	_expect(no_guide_pulling, "no slack gauge in the pull")
	_expect(lamp_green, "the sled's lamp green while the chain pulls")
	_expect(lamp_red, "the sled's lamp red once the pull is over")
	_expect(berm_stays and berm_left_at != Vector3.INF
			and sled.global_position.distance_to(berm_left_at) > 20.0,
			"the berm left where the sled stopped: %s, the sled at %s"
			% [berm_left_at, sled.global_position])
	_expect(distance_held, "the pull's distance held while the sled drives back")
	_expect(ending_told, "told why the pull ended")
	_expect(hud.ending_shown().is_empty(), "the ending's line gone by the time the tractor is back")
	_expect(backing_up_told, "told how far to back up")
	_expect(flag_red_before and flag_green_pulling, "red before the pull, green in it")
	_expect(chain_on_while_hooked, "the chain on from hooking to releasing")
	_expect(transport_down_at_start and transport_up_pulling and transport_down_driving_back,
			"the transport wheels: down at the start (%s), up in the pull (%s), down to drive back (%s)"
			% [transport_down_at_start, transport_up_pulling, transport_down_driving_back])
	_expect(green_while_pulling, "both officials green, the lights green, in the pull")
	_expect(ahead_of_the_tractor, "the official down the track walks ahead of the tractor")
	_check_end_flagman(full_pull_m)
	_expect(red_to_stop, "both officials red, the lights red, once the pull is over")
	_expect(told_to_stop, "told to stop after the pull")
	_expect(venue.signal_shown() == "off", "the light off once parked")
	_expect(not result_too_soon, "no result before the tractor is back in its bay")
	_expect(result.visible, "the result once parked")
	_expect(run.get_result().get("ending", "") != "out_of_bounds"
			and float(run.get_result().get("distance_m", 0.0)) > 20.0,
			"a pull, the lines not counted on the way: %s" % run.get_result())
	_expect(Vector2(s["tractor_x_m"], s["tractor_y_m"]).distance_to(_bay) < PARKED_WITHIN_M,
			"back in its bay: %s" % s)
	_expect(not bool(s["chain_hooked"]) and not marker.visible, "the chain off again")
	print("turn test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


# The official down the track: ahead of a tractor past the full-pull line
# until it stops; there while the sled drives back and the tractor is
# near; once the sled is back and the tractor gone, walking back to his
# place, and there before the next pull.
func _check_end_flagman(full_pull_m: float) -> void:
	var at := func(s: Dictionary, now_m: float, delta: float = 0.1) -> float:
		return _pull.end_flagman_at(s, now_m, 80.0, 9.0, delta)
	var past: float = at.call({"stage": "pulling", "tractor_x_m": full_pull_m + 3.0}, 80.0)
	_expect(past > full_pull_m + 3.0, "ahead of the tractor past the line: %.1f m" % past)
	var back: float = at.call({"stage": "pulling", "tractor_x_m": 5.0}, past, 1.0)
	_expect(back < past and back > past - 2.0,
			"a new pull before he is back: still walking back, %.1f m" % back)
	var held: float = at.call({"stage": "releasing", "tractor_x_m": full_pull_m}, past)
	_expect(held == past, "standing in front of the stopping tractor: %.1f m" % held)
	var waiting: float = at.call({"stage": "to_the_parking", "tractor_x_m": full_pull_m,
			"tractor_y_m": 0.0, "sled_back": true}, past)
	_expect(waiting == past, "there while the tractor is still near him")
	waiting = at.call({"stage": "to_the_parking", "tractor_x_m": 20.0, "tractor_y_m": 0.0,
			"sled_back": false}, past)
	_expect(waiting == past, "there until the sled is back")
	var walking: float = at.call({"stage": "to_the_parking", "tractor_x_m": 20.0,
			"tractor_y_m": 0.0, "sled_back": true}, past, 1.0)
	_expect(walking < past and walking > past - 2.0, "walking back once the sled is back and the"
			+ " tractor gone: %.1f m" % walking)
	var home: float = at.call({"stage": "parked", "tractor_x_m": 0.0, "tractor_y_m": 8.0,
			"sled_back": true}, 81.0, 10.0)
	_expect(home == 80.0, "back at his place: %.1f m" % home)


# Told to drive clear of the sled, then to stop for the pickup.
func _check_towed_texts(hud: Hud) -> void:
	_expect(hud.turn_text({"stage": "clearing_the_sled", "clear_to_go_m": 7.2})
			== "Drive on, clear of the sled: 8 m", "told how far to drive clear")
	_expect(hud.turn_text({"stage": "clearing_the_sled", "clear_to_go_m": 0.0})
			.begins_with("Stop"), "then to stop")
	var too_close := {"stage": "clearing_the_sled", "make_room_m": 7.2,
			"tractor_heading_rad": 0.0, "engine_running": true}
	_expect(hud.turn_text(too_close) == "Back off for the pickup: 8 m · steer left",
			"too close to the pile: %s" % hud.turn_text(too_close))
	too_close["tractor_heading_rad"] = -1.0
	_expect(hud.turn_text(too_close) == "Back off for the pickup: 8 m", "the nose turned enough")
	too_close["tractor_heading_rad"] = 3.0
	_expect(hud.turn_text(too_close).begins_with("Back to the track"), "past the pile")
	too_close["engine_running"] = false
	_expect(hud.turn_text(too_close).contains("officials"), "pushed back with a broken engine")
	_expect(not hud.turn_text({"stage": "picked_up"}).is_empty()
			and not hud.turn_text({"stage": "towed_back"}).is_empty(), "told it is towed back")


# The front as the HUD shows it: down, yellow, what its tires carry; up,
# green, how high the nose is (degrees, and the share of the way to the
# wheelie bar, which the run's dimensions give); on the bar, red.
func _check_front(hud: Hud) -> void:
	var bar_rad: float = hud.get("_bar_pitch_rad")
	_expect(bar_rad > 0.1 and bar_rad < 0.53, "the wheelie bar touches down at %.2f rad" % bar_rad)
	var front_n: float = hud.get("_front_n")
	var pitch_rad: float = hud.get("_pitch_rad")
	hud.set("_front_n", 1000.0)
	hud.set("_pitch_rad", 0.0)
	_expect(hud.front_state() == Hud.Front.DOWN and hud.front_text().begins_with("front")
			and hud.call("_front_colour") == Hud.FRONT_DOWN_COLOUR, "the front down: %s" % hud.front_text())
	hud.set("_front_n", 0.0)
	_expect(hud.front_state() == Hud.Front.DOWN, "a front just unloaded, still level, not up yet")
	hud.set("_pitch_rad", bar_rad / 2.0)
	_expect(hud.front_state() == Hud.Front.UP and is_equal_approx(hud.nose_share(), 0.5)
			and hud.front_text().contains("50 %")
			and hud.call("_front_colour") == Hud.FRONT_UP_COLOUR, "the nose up: %s" % hud.front_text())
	hud.set("_pitch_rad", bar_rad)
	_expect(hud.front_state() == Hud.Front.BAR and hud.front_text().begins_with("ON THE BAR")
			and hud.call("_front_colour") == Hud.FRONT_BAR_COLOUR, "on the bar: %s" % hud.front_text())
	hud.set("_front_n", front_n)
	hud.set("_pitch_rad", pitch_rad)


# Backing up, the tail goes the way the wheel is turned: a hitch left of
# the sled's line (across > 0) wants the wheel to the right.
func _check_steer_hint(hud: Hud) -> void:
	var backing := {"stage": "to_the_sled", "hitch_along_m": 2.0,
			"hitch_to_hook_m": _chain_m + 1.0, "hitch_across_m": 0.5}
	_expect(hud.turn_text(backing).ends_with("steer right"), "left of the line: steer right")
	backing["hitch_across_m"] = -0.5
	_expect(hud.turn_text(backing).ends_with("steer left"), "right of the line: steer left")
	backing["hitch_across_m"] = 0.05
	_expect(not hud.turn_text(backing).contains("steer"), "on the line: no steering hint")
	# Taking up the slack: how far still to creep, into the ready band.
	var taut_within: float = hud.get("_taut_within_m")
	var creeping := {"stage": "taking_up_slack", "chain_slack_m": taut_within + 0.85}
	_expect(hud.turn_text(creeping) == "Creep forward: 0.85 m", "how far to creep: %s"
			% hud.turn_text(creeping))
	# Waiting for the flag with the chain short of tight: told to creep on.
	var waiting := {"stage": "waiting_for_the_flag", "flag_progress": 0.0,
			"chain_slack_m": taut_within + 0.1}
	_expect(hud.turn_text(waiting).begins_with("Creep forward"), "a short chain: creep forward")
	waiting["chain_slack_m"] = 0.5 * taut_within
	_expect(hud.turn_text(waiting).begins_with("Chain tight"), "a tight chain: stand ready")
	# After the pull, gas in reverse backs off to release the chain: not a
	# red flag to stop.
	var releasing := {"stage": "releasing", "gear": -1, "tractor_speed_m_s": -0.5,
			"throttle": 0.6}
	_expect(hud.turn_text(releasing).begins_with("Back off in R"), "reversing: back off")
	releasing["gear"] = 3
	releasing["tractor_speed_m_s"] = 0.5
	_expect(hud.turn_text(releasing).begins_with("Red flag: stop!"), "rolling on: stop")
	hud.guidance = false
	hud.show_snapshot({"stage": "releasing", "gear": -1, "tractor_speed_m_s": 0.0,
			"throttle": 0.0, "engine_omega_rad_s": 80.0, "sled_x_m": 46.0, "pulled_m": 50.0, "pushdown": 0.0,
			"front_axle_load_n": 1000.0, "clutch_pedal": 1.0}, "", false)
	_expect(hud.get("_turn").text.is_empty(), "no guidance when it is turned off")
	hud.guidance = true


# The keyboard's minus key: reverse from neutral only, as the touch "-".
func _check_reverse_key(controls: DriveControls) -> void:
	var minus := InputEventKey.new()
	minus.keycode = KEY_MINUS
	minus.pressed = true
	controls.set_gear(3)
	controls._unhandled_input(minus)
	_expect(controls.gear == 3, "minus does not jump from a gear into R: %d" % controls.gear)
	controls.set_gear(0)
	controls._unhandled_input(minus)
	_expect(controls.gear == REVERSE, "minus from N selects R: %d" % controls.gear)
	controls.set_gear(0)


# The scripted driver: [throttle, clutch_pedal, gear, steering, brake_left,
# brake_right] for the snapshot `s`.
func _drive(s: Dictionary) -> Array:
	var stage: String = s["stage"]
	var at := Vector2(s["tractor_x_m"], s["tractor_y_m"])
	var speed: float = s["tractor_speed_m_s"]
	var gear: int = s["gear"]
	match stage:
		"to_the_sled":
			if _path.is_empty() and gear != REVERSE:
				# Out of the bay towards the lane, down the track beside it
				# past the sled, and into the lane.
				_follow_path([Vector2(_bay.x, _bay.y + 3.0), Vector2(_bay.x + 6.0, -9.0),
						Vector2(8.0, -8.0), Vector2(14.0, -3.0), Vector2(19.0, 0.0),
						Vector2(24.0, 0.0)])
			if gear != REVERSE:
				if at.x < 23.0:
					return _follow(s, 3, false, 0.6)
				return _stop(REVERSE if absf(speed) < 0.01 else 0)
			if float(s["hitch_along_m"]) < 0.75 * _chain_m:
				return _stop(REVERSE)
			_follow_path([Vector2(at.x - 30.0, 0.0)])
			return _follow(s, REVERSE, true, 0.6)
		"taking_up_slack":
			# Creep in 1st until the chain is tight.
			_clutch = maxf(_clutch - 0.4 / 15.0, 0.55)
			return [0.3, _clutch, 1, 0.0, 0.0, 0.0]
		"waiting_for_the_flag":
			# Stand ready in 6th, the clutch pressed.
			_clutch = 1.0
			return [0.0, 1.0, 6, 0.0, 0.0, 0.0]
		"pulling":
			# Full throttle, the clutch let in, along the lane's middle.
			_clutch = maxf(_clutch - 0.5 / 15.0, 0.0)
			_follow_path([Vector2(at.x + 15.0, 0.0)])
			return [1.0, _clutch, 6, _steering(s, false), 0.0, 0.0]
		"releasing":
			if gear != REVERSE:
				return _stop(REVERSE if absf(speed) < 0.01 else 0)
			if float(s["hitch_to_hook_m"]) < _chain_m - 0.6:
				return _stop(REVERSE)
			_follow_path([Vector2(at.x - 10.0, at.y)])
			return _follow(s, REVERSE, true, 0.6)
		"clearing_the_sled":
			# On down the lane until stopped clear of the sled.
			if gear != 3 and absf(speed) > 0.01:
				return _stop(0)
			_follow_path([Vector2(at.x + 15.0, at.y)])
			return _follow(s, 3, false, 0.6)
		"to_the_parking":
			if _home.is_empty():
				# Round to the right at the end of the pull, back along the
				# return lane to the bay.
				var x0 := at.x
				for i in 9:
					var a := PI * i / 8.0
					_home.append(Vector2(x0 + 3.0 + 5.0 * sin(a), -5.0 + 5.0 * cos(a)))
				_home.append(Vector2(x0, -9.0))
				_home.append(Vector2(_bay.x + 6.0, -9.0))
				_home.append(_bay)
				_follow_path(_home)
			if gear != 3 and absf(speed) > 0.01:
				return _stop(0)
			if at.distance_to(_bay) < 0.5 * PARKED_WITHIN_M:
				return _stop(0)
			return _follow(s, 3, false, 0.6)
	return _stop(0)


# A new path to follow, from its start.
func _follow_path(path: Array[Vector2]) -> void:
	_path = path
	_next = 0


# Pure pursuit: the wheels towards a point LOOK_AHEAD_M along the path,
# the clutch let in over a second, at `throttle`.
func _follow(s: Dictionary, gear: int, reverse: bool, throttle: float) -> Array:
	_ramp = minf(_ramp + 1.0 / 15.0, 1.0)
	return [throttle, 1.0 - _ramp, gear, _steering(s, reverse), 0.0, 0.0]


# The steering control towards the path, forwards or in reverse.
func _steering(s: Dictionary, reverse: bool) -> float:
	var at := Vector2(s["tractor_x_m"], s["tractor_y_m"])
	var heading := float(s["tractor_heading_rad"]) + (PI if reverse else 0.0)
	while _next + 1 < _path.size() and at.distance_to(_path[_next]) < LOOK_AHEAD_M:
		_next += 1
	var target := _path[_next]
	var alpha := wrapf(atan2(target.y - at.y, target.x - at.x) - heading, -PI, PI)
	var wheels := atan(2.0 * WHEELBASE_M * sin(alpha) / LOOK_AHEAD_M)
	if reverse:
		wheels = -wheels
	var share := clampf(wheels / MAX_STEER_RAD, -1.0, 1.0)
	return signf(share) * (DEAD_ZONE + absf(share) * (1.0 - DEAD_ZONE)) if share != 0.0 else 0.0


# Clutch pressed, both brakes on, in `gear`.
func _stop(gear: int) -> Array:
	_ramp = 0.0
	_clutch = 1.0
	return [0.0, 1.0, gear, 0.0, 1.0, 1.0]
