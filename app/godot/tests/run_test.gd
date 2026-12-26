# The extension, without a scene (scripts/godot_test.sh runs it in CI).
#
# First the edges: before setup, a missing file, the pro layout, frames of
# 60 fps and a hitch. Then two scripted runs whose state hashes it prints,
# driven as tp_pull drives them, a step at a time: the easy layout (`tp_pull
# run ... --easy data/controls/easy.toml --stick S --hash`) and the pro one
# with a dumped clutch and a brake (`--pro data/controls/pro.toml --stick S
# --dump --brake-right B --hash`): both steer at S, past the dead zone, so
# the hashes differ if a side drops the layout's steering. The
# script passes the gear, S and B as user arguments, so the two must print
# the same hashes. Exits non-zero if any check fails.
#
#   godot --path app/godot --script res://tests/run_test.gd \
#       -- --gear=4 --stick=0.032 --brake-right=0.1
extends SceneTree

const TRACTOR := "res://data/tractors/farm_stock_light.toml"
const SLED := "res://data/sleds/light_class.toml"
const TRACK := "res://data/tracks/ideal_clay_sand.toml"
const EASY := "res://data/controls/easy.toml"
const PRO := "res://data/controls/pro.toml"
const SEASON := "res://data/seasons/club_season.toml"
const LADDER := "res://tests/data/practice_ladder.toml"
const CAREER := "res://data/careers/tractor_path.toml"
# The Supersport 4.5 t's promo level on the tractor path: its engines wear.
const WEARING_RUNG := 7
# The garage's starting tractor's rear axle share at rest: its weights
# fixed at the back, the 100 kg free to move halfway.
const REAR_SHARE := 0.662

const STEP_NS := 1_000_000
const STEP_S := 0.001
const FRAME_60_FPS_NS := 16_666_667
const HITCH_NS := 10_000_000_000
const MAX_STEPS_PER_FRAME := 100
# tp_pull's script timings: neutral until kPullSelectGear_s, the launch
# (the clutch let in, the steering or the brake) at kPullRevUpEnd_s.
const SELECT_GEAR_S := 0.5
const LAUNCH_S := 3.0
const MAX_STEPS := 200_000

var _failures := 0


func _init() -> void:
	var args := _user_args()
	_check_before_setup()
	_check_a_missing_file()
	_check_frames()
	_check_layouts()
	_check_parking()
	_check_solids()
	_check_pile()
	_check_event()
	_check_career_outlives_a_save()
	_check_career()
	_check_maintenance()
	if not args.has_all(["gear", "stick", "brake-right"]):
		printerr("needs --gear=N --stick=S --brake-right=B after --")
		_failures += 1
	else:
		var gear := int(args["gear"])
		_play("easy", EASY, gear, float(args["stick"]), 0.0)
		_play("pro", PRO, gear, float(args["stick"]), float(args["brake-right"]))
	quit(1 if _failures > 0 else 0)


# The arguments after `--`, as --name=value.
func _user_args() -> Dictionary:
	var args := {}
	for arg: String in OS.get_cmdline_user_args():
		var parts := arg.trim_prefix("--").split("=", true, 1)
		if parts.size() == 2:
			args[parts[0]] = parts[1]
	return args


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _check_before_setup() -> void:
	var run := TractorPullRun.new()
	_expect(run.advance(STEP_NS) == 0, "no steps before setup")
	_expect(run.get_snapshot().is_empty(), "no snapshot before setup")
	_expect(run.get_dimensions().is_empty(), "no dimensions before setup")
	_expect(run.get_layout().is_empty(), "no layout before setup")
	_expect(run.get_state_hash().is_empty(), "no hash before setup")
	_expect(not run.is_finished(), "not finished before setup")
	_expect(run.get_result().is_empty(), "no result before setup")


func _check_a_missing_file() -> void:
	var run := TractorPullRun.new()
	var error := run.setup("res://data/tractors/nope.toml", SLED, TRACK, "")
	_expect(error == "res://data/tractors/nope.toml: cannot open file",
			"a missing file is named: " + error)
	_expect(run.advance(STEP_NS) == 0, "no run after a failed setup")
	_expect(run.get_dimensions().is_empty(), "no dimensions after a failed setup")


# The pro layout (no controls file): 60 fps frames run 16 or 17 steps,
# and a 10 s hitch runs at most 100 and reports the time it dropped.
func _check_frames() -> void:
	var run := TractorPullRun.new()
	var error := run.setup(TRACTOR, SLED, TRACK, "")
	_expect(error.is_empty(), "pro layout setup: " + error)
	run.set_controls(0.0, 1.0, 0, 0.0, 0.0, 0.0)
	_expect(run.advance(FRAME_60_FPS_NS) == 16, "a 60 fps frame runs 16 steps")
	_expect(run.advance(FRAME_60_FPS_NS) == 17, "the next runs 17")
	_expect(run.get_dropped_ns() == 0, "a 60 fps frame drops nothing")
	_expect(run.advance(HITCH_NS) == MAX_STEPS_PER_FRAME, "a hitch runs the most steps a frame may")
	_expect(run.get_dropped_ns() > HITCH_NS - (MAX_STEPS_PER_FRAME + 1) * STEP_NS,
			"a hitch reports the time it dropped")
	var snapshot := run.get_snapshot()
	_expect(snapshot.has("tractor_x_m") and snapshot.has("chain_tension_n"), "the snapshot's keys")
	_expect(snapshot.gear == 0 and snapshot.engine_running, "idling in neutral")
	var dimensions := run.get_dimensions()
	_expect(dimensions.get("wheelbase_m", 0.0) > 0.0 and dimensions.get("chain_length_m", 0.0) > 0.0,
			"the tractor's and sled's dimensions")
	_expect(dimensions.get("gear_count", 0) == 8 and dimensions.get("has_reverse", false),
			"the reference tractor's eight gears and a reverse")
	_expect(snapshot.get("stage", "") == "pulling" and snapshot.get("chain_hooked", false)
			and not run.is_over(), "at the line: hooked, the pull on")
	_expect(dimensions.get("lane_width_m", 0.0) > 0.0
			and dimensions.get("full_pull_line_m", 0.0) <= dimensions.get("track_length_m", 0.0),
			"the track's dimensions")


# The controls file picks the layout; a file of neither is named.
func _check_layouts() -> void:
	var run := TractorPullRun.new()
	for case: Array in [[EASY, "easy"], [PRO, "pro"], ["", "pro"]]:
		var error := run.setup(TRACTOR, SLED, TRACK, case[0])
		_expect(error.is_empty() and run.get_layout() == case[1],
				"%s plays the %s layout: %s" % [case[0], case[1], error])
	var error := run.setup(TRACTOR, SLED, TRACK, TRACK)
	_expect(error.contains("easy, pro"), "a track is no controls file: " + error)


# With a parking, the run is the whole turn: it starts there, the chain off,
# and backs up in reverse; one in the lane is refused, and clearing it goes
# back to the pull alone.
func _check_parking() -> void:
	var run := TractorPullRun.new()
	# 4 m right of the reference track's 12 m lane: y -10 m.
	run.set_parking(-15.0, 4.0)
	var error := run.setup(TRACTOR, SLED, TRACK, "")
	_expect(error.is_empty(), "a turn from the parking: " + error)
	var start := run.get_snapshot()
	_expect(start.get("stage", "") == "to_the_sled" and not start.get("chain_hooked", true)
			and is_equal_approx(float(start["tractor_x_m"]), -15.0)
			and is_equal_approx(float(start["tractor_y_m"]), -10.0)
			and not run.is_over() and not run.is_finished(),
			"from the parking, the chain off: %s" % start)
	run.set_controls(0.4, 1.0, -1, 0.0, 0.0, 0.0)
	for i in 60:
		run.advance(FRAME_60_FPS_NS)
	run.set_controls(0.4, 0.0, -1, 0.0, 0.0, 0.0)
	for i in 180:
		run.advance(FRAME_60_FPS_NS)
	var backed := run.get_snapshot()
	_expect(int(backed["gear"]) == -1 and float(backed["tractor_x_m"]) < -15.5,
			"backs up in reverse: %s m" % backed["tractor_x_m"])
	run.set_parking(0.0, -1.0)
	error = run.setup(TRACTOR, SLED, TRACK, "")
	_expect(error.contains("out of the lane"), "a parking in the lane: " + error)
	run.clear_parking()
	error = run.setup(TRACTOR, SLED, TRACK, "")
	_expect(error.is_empty() and run.get_snapshot().get("stage", "") == "pulling",
			"cleared, the pull alone again: " + error)


# A wall across the way stops the tractor, a parked one too; solids are
# placed before the run starts, and nonsense is refused.
func _check_solids() -> void:
	var run := TractorPullRun.new()
	_expect(not run.set_solids([]).is_empty(), "no solids before a setup")
	run.set_parking(-15.0, 4.0)
	run.setup(TRACTOR, SLED, TRACK, "")
	var wall := {"x_m": -5.0, "y_m": -10.0, "heading_rad": 0.0, "length_m": 1.0, "width_m": 6.0}
	_expect(not run.set_solids([{"x_m": 1.0}]).is_empty(), "a solid without sides is refused")
	var many: Array[Dictionary] = []
	for i in 9:
		many.append(wall)
	_expect(not run.set_solids(many).is_empty(), "too many solids are refused")
	for parked: bool in [false, true]:
		run.setup(TRACTOR, SLED, TRACK, "")
		var error := run.set_solids([] if parked else [wall],
				[Vector3(-4.0, -10.0, 0.0)] if parked else [])
		_expect(error.is_empty(), "solids round the track: " + error)
		var d := run.get_dimensions()
		run.set_controls(0.6, 1.0, 4, 0.0, 0.0, 0.0)
		for i in 60:
			run.advance(FRAME_60_FPS_NS)
		run.set_controls(0.6, 0.4, 4, 0.0, 0.0, 0.0)
		for i in 900:
			run.advance(FRAME_60_FPS_NS)
		var nose_m := float(run.get_snapshot()["tractor_x_m"]) + float(d["wheelbase_m"]) \
				+ float(d["front_tire_radius_m"])
		var stop_m := -4.0 - float(d["rear_tire_radius_m"]) if parked else -5.5
		_expect(absf(nose_m - stop_m) < 0.01, "stops at %.2f m: %.2f m" % [stop_m, nose_m])
	_expect(not run.set_solids([wall]).is_empty(), "no solids once the run has started")


# The pile past the track's end: refused where it cannot stand, and driven
# over from the parking beside the track, raising the tractor.
func _check_pile() -> void:
	var run := TractorPullRun.new()
	var pile := {"x_m": 135.0, "height_m": 2.6, "length_m": 10.0, "ridge_m": 40.0, "end_m": 4.0}
	_expect(not run.set_pile(pile).is_empty(), "no pile before a setup")
	run.set_parking(118.0, 4.0)
	run.setup(TRACTOR, SLED, TRACK, "")
	_expect(not run.set_pile({"height_m": 2.6, "length_m": 1.0, "end_m": 4.0}).is_empty(),
			"a wall is refused")
	var error := run.set_pile(pile)
	_expect(error.is_empty(), "the pile: " + error)
	run.set_controls(1.0, 1.0, 1, 0.0, 0.0, 0.0)
	for i in 60:
		run.advance(FRAME_60_FPS_NS)
	run.set_controls(1.0, 0.4, 1, 0.0, 0.0, 0.0)
	var highest_m := 0.0
	var nose_up_rad := 0.0
	for i in 60 * 40:
		run.advance(FRAME_60_FPS_NS)
		var s := run.get_snapshot()
		highest_m = maxf(highest_m, float(s["rear_ground_m"]))
		nose_up_rad = maxf(nose_up_rad, float(s["tractor_pitch_rad"]))
		if float(s["tractor_x_m"]) > 143.0:
			break
	_expect(float(run.get_snapshot()["tractor_x_m"]) > 143.0,
			"over the pile: at %.1f m" % run.get_snapshot()["tractor_x_m"])
	_expect(highest_m > 2.3 and nose_up_rad > 0.35,
			"up the pile: %.2f m, %.2f rad" % [highest_m, nose_up_rad])


# A season's event (TractorPullEvent): the player and the named rivals,
# the rivals' work in slices until the player is due, the player's pull on
# the event's sled, recorded once, and practice pulls at any time.
func _check_event() -> void:
	var event := TractorPullEvent.new()
	_expect(event.get_season().is_empty() and event.get_event().is_empty(), "no season yet")
	_expect(event.start_event() == "no season", "no event without a season")
	var error := event.start_season(SEASON, 7)
	_expect(error.is_empty(), "the season: " + error)
	var season := event.get_season()
	var names: PackedStringArray = season.get("names", PackedStringArray())
	_expect(season.get("events", 0) == 10 and season.get("index", -1) == 0 and names.size() == 12
			and names[0] == "You" and names[1] == "Henk", "the season: %s" % season)
	error = event.start_event()
	_expect(error.is_empty(), "the first event: " + error)
	var info := event.get_event()
	_expect(info.get("name", "") == "Spring opener, watered start" and info.get("index", -1) == 0
			and info.get("pullers", 0) == 14 and info.get("full_pull_m", 0.0) == 100.0
			and info.get("standard_full_pull_m", 0.0) == 100.0,
			"the event: %s" % info)

	_check_tuning(event)
	var run := TractorPullRun.new()
	_expect(run.setup_practice(event, EASY).is_empty(), "a practice pull at the event")
	_expect(event.record_pull(run).is_empty(), "a practice pull is not the event's")
	var dimensions := run.get_dimensions()
	_expect(float(dimensions.get("pushdown_start_m", 0.0)) > 0.0
			and float(dimensions["pushdown_full_m"]) > float(dimensions["pushdown_start_m"])
			and float(run.get_snapshot()["pushdown"]) == 0.0,
			"the push-down, from where to where: %s" % dimensions)
	var rest_n: float = dimensions.get("front_axle_rest_load_n", 0.0)
	_expect(rest_n > 0.0 and absf(float(run.get_snapshot()["front_axle_load_n"]) - rest_n)
			< 1e-6 * rest_n, "the front tires carry their load at rest: %s" % rest_n)
	_expect(dimensions.get("stall_omega_rad_s", 0.0) > 0.0
			and dimensions.get("rated_omega_rad_s", 0.0) < dimensions.get("high_idle_omega_rad_s", 0.0),
			"the engine's speeds: %s" % dimensions)
	_expect(dimensions.get("track_length_m", 0.0) == 130.0
			and dimensions.get("full_pull_line_m", 0.0) == 100.0,
			"a run past the line until the sled stops: %s" % dimensions)

	var slices := 0
	while event.get_event()["turn"] == "rivals" and slices < 10_000:
		var steps := event.advance(5000)
		_expect(steps <= 5000, "a slice runs at most its steps")
		slices += 1
	info = event.get_event()
	_expect(info["turn"] == "player_pull", "the player's turn: %s" % info)
	_expect(event.advance(5000) == 0, "the rivals wait for the player")
	_expect(not run.setup_event_pull(null, EASY).is_empty(), "no event")
	error = run.setup_event_pull(event, EASY)
	_expect(error.is_empty(), "the player's pull: " + error)
	_expect(event.record_pull(run).is_empty(), "not before the run ends")
	run.set_controls(1.0, 1.0, 6, 0.0, 0.0, 0.0)
	var steps := 0
	while not run.is_finished() and steps < MAX_STEPS:
		run.advance(STEP_NS)
		steps += 1
	var size := event.get_log_size()
	var entry := event.record_pull(run)
	_expect(entry.get("puller", -1) == 0 and entry.get("name", "") == "You"
			and entry.get("kind", "") == info["pull_kind"]
			and entry.get("reached_m", -1.0) == run.get_result()["distance_m"],
			"the player's pull: %s" % entry)
	_expect(event.get_log_size() == size + 1, "in the log")
	_expect(event.record_pull(run).is_empty(), "recorded once")
	if event.get_event()["turn"] != "player_pull":
		_expect(run.setup_event_pull(event, EASY).contains("no pull"),
				"no pull of the player's due")
	_expect(not event.score_event(), "an unfinished event is not scored")
	_check_guests(event)


# A save the season no longer takes (here another season's) still gives
# its career back: the money and upgrades outlive seasons.
func _check_career_outlives_a_save() -> void:
	var event := TractorPullEvent.new()
	_expect(event.start_season(SEASON, 7).is_empty(), "the season")
	_expect(event.buy_upgrade(0).is_empty(), "the start money buys the first upgrade")
	var bought := event.get_garage()
	var save := event.get_save().replace(SEASON, "res://data/seasons/another.toml")
	var later := TractorPullEvent.new()
	_expect(not later.resume_season(SEASON, save).is_empty(), "another season's save is refused")
	_expect(later.get_season().is_empty(), "no season from it")
	_expect(later.start_season(SEASON, 8).is_empty(), "a new season")
	var garage := later.get_garage()
	_expect(garage["money_eur"] == bought["money_eur"] and garage["upgrades"] == bought["upgrades"],
			"the career carried into it: %s" % garage)


# The engine's maintenance (get_garage()'s engine, maintain(), new_engine()):
# a fresh engine needs none; a worn one (as a save keeps it) is maintained
# once, a stage of the player's choice, or replaced, until the player's
# first pull of an event
# (LiveSeason.ThePlayerMaintainsTheirEngineUntilTheirFirstPull: not after).
func _check_maintenance() -> void:
	var event := TractorPullEvent.new()
	_expect(event.load_career(CAREER).is_empty(), "the tractor path")
	_expect(event.new_career_at(WEARING_RUNG, 1).is_empty(), "a career at the Supersport 4.5 t")
	var engine: Dictionary = event.get_garage().get("engine", {})
	_expect(engine.get("wears", false) and float(engine.get("wear", -1.0)) == 0.0
			and (engine.get("stages", []) as Array).size() == 4 and engine.get("can_maintain", false)
			and int(engine.get("rebuild_cost_eur", 0)) > 0
			and int(engine.get("new_engine_cost_eur", 0)) > 0,
			"a fresh engine and the garage's maintenance: %s" % engine)
	_expect(event.maintain(0) == "not worn" and event.new_engine() == "not worn",
			"nothing to do on a fresh engine")
	var garage := event.get_garage()
	var engines: Dictionary = {}
	for choice: Dictionary in garage["choices"]:
		if choice["slot"] == "engine":
			engines = choice
	var fitted := String(engines["alternatives"][int(engines["fitted"])]["label"])
	# The career's engine_wear list (empty: a fresh engine) with the fitted
	# engine worn.
	var save := event.get_save()
	var at := save.find("engine_wear = [\n", save.find("[career]")) + "engine_wear = [\n".length()
	save = save.insert(at, "    { engine = \"%s\", wear = 0.6 },\n" % fitted)
	var resumed := event.resume_career(save)
	_expect(resumed.is_empty(), "a save with a worn engine: %s" % resumed)
	engine = event.get_garage()["engine"]
	_expect(is_equal_approx(float(engine["wear"]), 0.6), "the save's wear: %s" % engine)
	event.add_money(100_000)
	# The start screen starts the event before the garage opens: the
	# engine is maintained until the player's first pull, and the event
	# pulls on from it.
	_expect(event.start_event().is_empty(), "the season's first event")
	var money := int(event.get_garage()["money_eur"])
	var stage: Dictionary = (engine["stages"] as Array)[1]
	_expect(event.get_garage()["engine"]["can_maintain"] and event.maintain(1).is_empty(),
			"the second stage, before the first pull")
	garage = event.get_garage()
	var maintained := 0.6 * (1.0 - float(stage["takes_off"]))
	_expect(is_equal_approx(float(garage["engine"]["wear"]), maintained)
			and int(garage["money_eur"]) == money - int(stage["cost_eur"])
			and is_equal_approx(float(event.get_event().get("engine_wear", -1.0)), maintained),
			"its share off, its cost paid, the event's engine too: %s" % garage["engine"])
	# What even the deepest stage would leave lasts, whichever was done.
	var deepest: Dictionary = (engine["stages"] as Array).back()
	_expect(garage["engine"]["maintained"]
			and is_equal_approx(float(garage["engine"]["lasting"]),
					0.6 * (1.0 - float(deepest["takes_off"]))),
			"what the overhaul would leave lasts: %s" % garage["engine"])
	_expect(event.maintain(0) == "maintained already", "once between events")
	_expect(event.maintain(4) == "no such stage", "no fifth stage")
	_expect(event.new_engine().is_empty() and float(event.get_garage()["engine"]["wear"]) == 0.0
			and float(event.get_event().get("engine_wear", -1.0)) == 0.0,
			"a new engine is fresh, for the event too")
	var info := event.get_event()
	_expect(info.get("engine_wears", false), "the event knows the engine: %s" % info)


# The career (TractorPullEvent.load_career): its rungs (a class at a
# level) and a new career on the first, or on any for testing. The save
# names the player's class and level and the highest open; a save whose
# title opened the rung above lets the player move up between seasons (not
# once the season is under way), with the money and upgrades carried up,
# a level and then a class. A save of a class or level the career no
# longer has is in its first rung or level.
func _check_career() -> void:
	var event := TractorPullEvent.new()
	_expect(event.get_career().is_empty() and event.new_season(7) == "no career"
			and event.move_up(7) == "no career", "no career yet")
	_expect(not event.load_career("res://tests/data/missing.toml").is_empty(), "a missing career")
	var error := event.load_career(LADDER)
	_expect(error.is_empty(), "the career: " + error)
	var career := event.get_career()
	_expect(career.get("name", "") == "Practice ladder"
			and career["rungs"] == PackedStringArray(["Practice · Belofte", "Practice · Promo",
					"Practice, a class up · Belofte"])
			and career["rung"] == 0 and career["class_name"] == "Practice"
			and career["level_name"] == "Belofte" and career["unlocked"] == 0
			and career["next_class"] == "Practice" and career["next_level"] == "Promo"
			and not career["next_is_new_class"] and not career["can_move_up"],
			"on the first rung: %s" % career)
	_expect(event.new_career(7).is_empty() and event.get_season().get("events", 0) == 2,
			"the first rung's season")
	_expect(event.move_up(7) == "nothing above is open", "nothing open to move up to")
	_expect(event.buy_upgrade(0).is_empty(), "a part bought")
	var garage := event.get_garage()
	var save := event.get_save()
	_expect(save.contains("version = 11") and save.contains("class = \"Practice\"")
			and save.contains("level = \"Belofte\"") and save.contains("unlocked = \"Practice\"")
			and save.contains("unlocked_level = \"Belofte\""),
			"the save names the class and level: %s" % save)
	var won := save.replace("unlocked_level = \"Belofte\"", "unlocked_level = \"Promo\"")
	_expect(save.contains("seasons_on_level = 0") and save.contains("title_on_level = false")
			and career["seasons"] == 0 and career["min_seasons"] == 1 and not career["title"],
			"no season yet on the rung: %s" % career)
	var titled := TractorPullEvent.new()
	titled.load_career(LADDER)
	error = titled.resume_career(save.replace("seasons_on_level = 0", "seasons_on_level = 1")
			.replace("title_on_level = false", "title_on_level = true"))
	_expect(error.is_empty() and titled.get_career()["seasons"] == 1 and titled.get_career()["title"]
			and titled.get_save().contains("title_on_level = true"),
			"a season and a title on the rung, saved: %s" % titled.get_career())

	# Once the season is under way, the level waits for the next.
	var during := TractorPullEvent.new()
	during.load_career(LADDER)
	error = during.resume_career(won + "\n[[events]]\nstandings = [\n"
			+ "    { puller = 0, place = 1, disqualified = false },\n"
			+ "    { puller = 1, place = 2, disqualified = false },\n"
			+ "    { puller = 2, place = 3, disqualified = false },\n"
			+ "    { puller = 3, place = 4, disqualified = false },\n]\n")
	_expect(error.is_empty() and during.get_season().get("scored", 0) == 1, "resumed: " + error)
	_expect(not during.get_career()["can_move_up"] and during.move_up(8) == "not during a season"
			and during.get_career()["rung"] == 0, "not during a season: %s" % during.get_career())

	var later := TractorPullEvent.new()
	later.load_career(LADDER)
	error = later.resume_career(won)
	_expect(error.is_empty(), "resumed: " + error)
	career = later.get_career()
	_expect(career["rung"] == 0 and career["unlocked"] == 1 and career["can_move_up"],
			"may move up before the season's first pull: %s" % career)
	error = later.move_up(8)
	_expect(error.is_empty(), "moved up: " + error)
	career = later.get_career()
	_expect(career["rung"] == 1 and career["class_name"] == "Practice"
			and career["level_name"] == "Promo" and career["next_class"] == "Practice, a class up"
			and career["next_is_new_class"] and not career["can_move_up"]
			and later.get_season().get("scored", -1) == 0, "a level up: %s" % career)
	_expect(later.get_garage()["money_eur"] == garage["money_eur"]
			and later.get_garage()["upgrades"] == garage["upgrades"],
			"money and upgrades carried up: %s" % later.get_garage())
	_expect(later.get_save().contains("level = \"Promo\""), "saved a level up")
	_expect(later.move_up(9) == "nothing above is open", "nothing above open")

	# For testing a class: a new career on any rung, nothing above it open.
	_expect(later.new_career_at(2, 10).is_empty() and later.get_career()["rung"] == 2
			and later.get_career()["class_name"] == "Practice, a class up"
			and later.get_career()["next_class"] == "" and not later.get_career()["can_move_up"],
			"a new career a class up: %s" % later.get_career())
	_expect(later.new_career_at(3, 10) == "no such rung" and later.get_career()["rung"] == 2,
			"no rung past the top")
	_expect(later.new_career(10).is_empty() and later.get_career()["rung"] == 0
			and later.get_career()["unlocked"] == 0, "a new career: %s" % later.get_career())

	var renamed := TractorPullEvent.new()
	renamed.load_career(LADDER)
	error = renamed.resume_career(save.replace("class = \"Practice\"", "class = \"Gone\""))
	_expect(error.is_empty() and renamed.get_career()["rung"] == 0
			and renamed.get_garage()["money_eur"] == garage["money_eur"],
			"a class the career no longer has is its first rung: %s" % error)
	_check_upgrades_cross_garages()

	var promo := won.replace("level = \"Belofte\"", "level = \"Promo\"")
	error = renamed.resume_career(promo.replace("level = \"Promo\"", "level = \"Gone\""))
	_expect(error.is_empty() and renamed.get_career()["rung"] == 0,
			"a level the class no longer has is its first: %s" % renamed.get_career())


# Moving up a class takes only the money: the lower class's garage
# (tests/data/practice_garage_low.toml) has the powershift and the
# governor, the upper's the drawbar and the powershift, second. Nothing
# carries from another class, not even the powershift of the same name:
# the new tractor comes as its dealer sells it.
func _check_upgrades_cross_garages() -> void:
	var low := TractorPullEvent.new()
	low.load_career(LADDER)
	_expect(low.new_career(11).is_empty() and low.buy_upgrade(0).is_empty()
			and low.buy_upgrade(1).is_empty(), "the powershift and the governor bought")
	var bought := low.get_garage()
	_expect(bought["upgrades"].size() == 2 and bought["upgrades"][0]["name"] == "Powershift"
			and bought["upgrades"][0]["level"] == 1 and bought["upgrades"][1]["name"] == "Governor"
			and bought["upgrades"][1]["level"] == 1, "the lower garage: %s" % bought)
	var save := low.get_save().replace("\nlevel = \"Belofte\"", "\nlevel = \"Promo\"") \
			.replace("unlocked = \"Practice\"", "unlocked = \"Practice, a class up\"")
	var up := TractorPullEvent.new()
	up.load_career(LADDER)
	var error := up.resume_career(save)
	_expect(error.is_empty() and up.get_career()["rung"] == 1 and up.get_career()["can_move_up"],
			"on promo with the class above open: %s %s" % [error, up.get_career()])
	error = up.move_up(12)
	var garage := up.get_garage()
	_expect(error.is_empty() and up.get_career()["class_name"] == "Practice, a class up",
			"moved up a class: %s" % error)
	_expect(garage["upgrades"].size() == 2 and garage["upgrades"][0]["name"] == "Drawbar"
			and garage["upgrades"][0]["level"] == 0 and garage["upgrades"][1]["name"] == "Powershift"
			and garage["upgrades"][1]["level"] == 0 and garage["money_eur"] == bought["money_eur"],
			"the upper garage as it comes, only the money carried: %s" % garage)
	# The class below's tractor kept, governor and all, for going back.
	var up_save := up.get_save()
	var kept_at := up_save.find("[[career.tractors]]")
	_expect(kept_at > 0 and up_save.find("Governor") > kept_at
			and up_save.substr(kept_at).contains("class = \"Practice\""),
			"the governor left behind, on the class below's tractor: %s" % up_save)


# The player's tuning: as built at first, each setting held to its range,
# and a run set up after it is on the tuned tractor. The player starts on
# the garage's first levels: the weights fixed at the back but 100 kg,
# halfway, put more of the tractor on its rear axle than the reference's
# 60 %.
func _check_tuning(event: TractorPullEvent) -> void:
	var tuning := event.get_tuning()
	_expect(tuning.get("ballast", false) and tuning.get("pressure", false)
			and not tuning.get("hitch", true)
			and is_equal_approx(float(tuning["ballast_position"]), 0.5)
			and is_equal_approx(float(tuning["pressure_bar"]), 0.8)
			and is_equal_approx(float(tuning["min_bar"]), 0.4)
			and is_equal_approx(float(tuning["max_bar"]), 1.3)
			and absf(float(tuning["rear_share"]) - REAR_SHARE) < 0.005, "as built: %s" % tuning)
	var built_hash := _practice_hash(event)
	event.set_tuning(-1.0, 9.0)
	tuning = event.get_tuning()
	_expect(float(tuning["ballast_position"]) == 0.0 and float(tuning["pressure_bar"]) == 1.3
			and float(tuning["rear_share"]) > 0.6, "held to the ranges: %s" % tuning)
	_expect(_practice_hash(event) != built_hash, "the run is on the tuned tractor")
	event.set_tuning(0.5, 0.8)
	_expect(_practice_hash(event) == built_hash, "as built again: the same run")


# A practice pull's state hash after a few seconds at full throttle in 6th.
func _practice_hash(event: TractorPullEvent) -> String:
	var run := TractorPullRun.new()
	run.setup_practice(event, PRO)
	for step in 3000:
		run.set_controls(1.0, 0.0 if step > 500 else 1.0, 6, 0.0, 0.0, 0.0)
		run.advance(STEP_NS)
	return run.get_state_hash()


# A scripted run, as tp_pull drives it: in neutral until SELECT_GEAR_S,
# then full throttle in `gear` with the clutch pressed; from LAUNCH_S the
# steering control goes to `stick`; the easy layout's assist lets the clutch
# in, while the pro layout dumps the clutch and holds the right brake at
# `brake_right`.
func _play(layout: String, controls: String, gear: int, stick: float,
		brake_right: float) -> void:
	var run := TractorPullRun.new()
	var error := run.setup(TRACTOR, SLED, TRACK, controls)
	if not error.is_empty():
		printerr(layout, " setup: ", error)
		_failures += 1
		return
	var steps := 0
	while not run.is_finished() and steps < MAX_STEPS:
		var t := steps * STEP_S
		if t < SELECT_GEAR_S:
			run.set_controls(0.0, 1.0, 0, 0.0, 0.0, 0.0)
		elif t < LAUNCH_S:
			run.set_controls(1.0, 1.0, gear, 0.0, 0.0, 0.0)
		else:
			run.set_controls(1.0, 0.0, gear, stick, 0.0, brake_right)
		run.advance(STEP_NS)
		steps += 1
	if not run.is_finished():
		printerr(layout, ": the run did not end")
		_failures += 1
		return
	var result := run.get_result()
	print(layout, " result: ", result.ending, " ", result.distance_m, " m")
	print(layout, " state hash ", run.get_state_hash())


# The event's guests: after the twelve competitors, named from the
# season's pool, marked in the standings once they have pulled and
# scoring no points.
func _check_guests(event: TractorPullEvent) -> void:
	var standings := event.get_standings()
	var guests := 0
	for line: Dictionary in standings:
		if line.get("guest", false):
			guests += 1
			_expect(int(line["puller"]) >= 12 and int(line["points"]) == 0
					and not String(line["name"]).begins_with("#"),
					"a guest, named, without points: %s" % line)
	_expect(guests <= 2, "two guests at most: %d" % guests)

