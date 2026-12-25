# A whole turn in a class whose tractors may not drive back (towed_back in
# its rules), in the pull scene at an event: the scripted driver of
# turn_test.gd pulls and drives clear of the sled, and the pickup tractor
# fetches it. The result comes while the pickup has the tractor, and the way
# back goes on behind it, its standings and its log; the replay holds it;
# at the end the tractor stands in its bay. "Continue" goes on to the event
# at any time.
# Run: godot --headless --fixed-fps 15 --path app/godot --script res://tests/tow_test.gd
extends "res://tests/turn_test.gd"

# How near the hook's hole the pin stays: within the hole, a little out in
# height as both tilt [m].
const PIN_ASIDE_M := 0.03
const PIN_UP_M := 0.06


# A season in which the player's first pull is a competition pull: a test pull
# is not in the standings until it is kept.
const SEED := 1


func _initialize() -> void:
	super()
	_pull.set("season_seed", SEED)


func _career_path() -> String:
	return "res://tests/data/practice_career_towed.toml"


func _play() -> void:
	await _frames(2)
	_pull.set("pro", true)
	_pull.set("driver", _drive)
	var event: TractorPullEvent = _pull.get("event")
	# The rivals before the player, then the player's own pull.
	for i in MAX_FRAMES:
		if event.get_event().get("turn", "") == "player_pull":
			break
		event.advance(5000)
	_pull.call("_start_event_pull")
	await _frames(1)
	var run: TractorPullRun = _pull.get("run")
	var dimensions := run.get_dimensions()
	_chain_m = dimensions["chain_length_m"]
	var bay: Vector3 = _pull.get("venue_view").bays()[0]
	_bay = Vector2(bay.x, -(float(dimensions["lane_width_m"]) / 2.0 + bay.y))
	var pickup: PickupView = _pull.get("pickup_view")
	var tractor: TractorView = _pull.get("tractor_view")
	var cameras: CameraRig = _pull.get("cameras")
	var result: ResultScreen = _pull.get("result_screen")
	var pile: Dictionary = _pull.get("venue_view").pile()

	_expect(bool(run.get_run_setup().get("towed_back", false)), "the class is towed back")
	var waits := _on_track(pickup.tractor)
	_expect(pickup.visible and absf(waits.x - float(pile["x_m"])) < 0.01
			and waits.y < -(float(pile["ridge_m"]) / 2.0 + float(pile["end_m"])),
			"the pickup waits beside the pile: %s" % waits)

	var stages: Array[String] = []
	var called_in_the_pull := false
	var stage := ""
	for frame in MAX_FRAMES:
		await process_frame
		stage = run.get_snapshot()["stage"]
		if stages.is_empty() or stage != stages.back():
			stages.append(stage)
		if stage == "pulling":
			called_in_the_pull = called_in_the_pull or _on_track(pickup.tractor).x < waits.x - 0.1
		if result.visible:
			break
	_expect(stages == ["to_the_sled", "taking_up_slack", "waiting_for_the_flag", "pulling",
			"releasing", "clearing_the_sled", "picked_up"], "to the pickup: %s" % [stages])
	_expect(called_in_the_pull, "the pickup comes as the pull slows down")
	_expect(result.visible and result.standings_button.visible and result.continue_button.visible,
			"the result while the pickup has the tractor")
	_expect(cameras.current_camera() == cameras.get("_tow_camera"), "the way back in view")
	_expect(event.get_standings().any(func(line: Dictionary) -> bool:
			return int(line["puller"]) == 0), "this pull in the standings")

	# The replay holds the tow; back from it, it goes on.
	result.replay_requested.emit()
	await _frames(1)
	var held := run.get_state_hash()
	await _frames(20)
	_expect(run.get_state_hash() == held, "the tow waits for the replay")
	_pull.get("replay_overlay").back_requested.emit()
	await _frames(1)
	_expect(result.visible and cameras.current_camera() == cameras.get("_tow_camera"),
			"back from the replay to the way back")

	# It goes on behind the standings and the log.
	var standings: BoardScreen = _pull.get("standings_board")
	result.standings_requested.emit()
	await _frames(1)
	_expect(standings.visible and not result.visible
			and standings.row_count() == event.get_standings().size(),
			"the standings so far: %d rows" % standings.row_count())
	_expect(standings.status().is_empty(), "this pull counts: %s" % standings.status())
	await _goes_on(run, "the standings")
	standings.first_tapped.emit()
	_expect(result.visible, "back to the result")
	result.log_requested.emit()
	await _goes_on(run, "the log")
	_pull.get("log_screen").back_requested.emit()

	# On the pole, its nose up, all the way to the bay.
	var idling := true
	var furthest := Vector2.ZERO
	var lifted_rad := 0.0
	var front_wheel: Node3D = tractor.get("_front_left")
	var turned := PackedFloat64Array()
	for frame in MAX_FRAMES:
		await process_frame
		var s := run.get_snapshot()
		stage = s["stage"]
		if stage != stages.back():
			stages.append(stage)
		idling = idling and bool(s["engine_running"])
		if stage == "towed_back" and float(s["pickup"]["raised"]) == 1.0:
			lifted_rad = maxf(lifted_rad, float(s["tractor_pitch_rad"]))
			turned.append(front_wheel.rotation.x)
			var off := pickup.pin_position() - tractor.pickup_hook().global_position
			furthest = Vector2(maxf(furthest.x, Vector2(off.x, off.z).length()),
					maxf(furthest.y, absf(off.y)))
		if run.is_over():
			break
	_expect(not turned.is_empty() and turned.count(turned[0]) == turned.size(),
			"the raised front wheels do not turn")
	_expect(stages.slice(-2) == ["towed_back", "parked"], "towed to its bay: %s" % [stages])
	_expect(idling, "the engine idles on to cool down")
	_expect(lifted_rad > 0.05, "its nose raised: %.3f rad" % lifted_rad)
	_expect(furthest.x < PIN_ASIDE_M and furthest.y < PIN_UP_M,
			"the pin in the hook's hole all the way: %s m off" % furthest)
	_expect(_on_track(tractor).distance_to(_bay) < PARKED_WITHIN_M,
			"set down in its bay: %s, the bay %s" % [_on_track(tractor), _bay])
	_expect(result.visible, "the result still up")
	result.continue_requested.emit()
	await _frames(1)
	_expect(_pull.get("board").visible and not result.visible, "on to the event")

	print("tow test: %d failures" % _failures)
	quit(1 if _failures > 0 else 0)


# The tow goes on behind what is shown.
func _goes_on(run: TractorPullRun, behind: String) -> void:
	var before := run.get_state_hash()
	await _frames(5)
	_expect(run.get_state_hash() != before, "the tow goes on behind " + behind)


# Where `node` stands on the track: along it, across it [m].
func _on_track(node: Node3D) -> Vector2:
	return Vector2(-node.global_position.z, -node.global_position.x)
