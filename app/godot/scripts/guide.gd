# The guide for a new player: which card comes next, and which have been
# seen, kept on the device (`path`). A new career starts it (begin());
# "Skip guide" on a card or the settings stop it, and the settings start it
# again.
#
# It is no script to be followed in order: each step says where it belongs
# (its screen, and the flags that must hold: _guide_flags() in pull.gd), and
# the first one not seen that fits where the player is now shows. A player
# who does things in another order, or leaves and comes back, still gets
# each step where it helps, once.
#
# A step is:
#   id       its name in the file of steps seen
#   screen   where it shows
#   when     the flags that must all hold there (none: always)
#   title, text   what the card says; {name} is filled in from the context
#   target   the control it is about, framed (pull.gd's _guide_target())
#   then     the screen the step asks the player to go to: once there it is
#            done, also without a tap on its button; until then it comes
#            back. A card without it is done once it no longer fits (the
#            player did it, or went on), but not while a screen the guide
#            has nothing to say on ("": the exit menu, the settings) is up
#   offer    a choice, by its name in pull.gd's _answer_guide(): `yes` and
#            `no` are its buttons' words, and either is an answer, done
#   hint     a line without buttons, while the tractor drives: seen after
#            HINT_S, or as soon as its flags no longer hold
# A card over the pull (screen "pulling") makes the run wait, so those are
# only for a tractor that stands ("standing").
class_name Guide
extends RefCounted

const SECTION := "guide"
# How long a hint shows [s].
const HINT_S := 6.0

const STEPS: Array[Dictionary] = [
	# The dealer.
	{"id": "welcome", "screen": "dealer", "when": ["first_class", "buying"],
		"title": "Welcome to tractor pulling",
		"text": "Pull the sled as far as you can: a full pull is 100 m. The sled's weight "
				+ "moves forward as it goes, so it gets heavier all the way. This guide takes "
				+ "you through your first event."},
	{"id": "dealer_pick", "screen": "dealer", "when": ["first_class", "buying"],
		"target": "dealer_models", "title": "Pick your tractor",
		"text": "Tap a model to see it turn, and a colour below. They all pull the same: "
				+ "take the one you like."},
	{"id": "dealer_buy", "screen": "dealer", "when": ["first_class", "buying"],
		"target": "dealer_buy", "then": "start", "title": "Buy it",
		"text": "What you have left is for parts later on."},
	# The garage: the first upgrade after the first event, and round its
	# parts after the second. Before the event's cards, for the start screen
	# shows both.
	{"id": "garage_go", "screen": "start", "when": ["event_ready", "after_first_event", "pump_waits"],
		"target": "start_garage", "then": "garage", "title": "Your first upgrade",
		"text": "You have {money}: enough for a stronger engine. Tap Garage."},
	{"id": "garage_pump", "screen": "garage", "when": ["after_first_event", "pump_waits"],
		"target": "pin_engine_torque", "then": "part_engine_torque", "title": "The workshop",
		"text": "Every part you can improve has a pin on your tractor. A € means you can "
				+ "afford its next level. Tap the injection pump."},
	{"id": "pump_dyno", "screen": "part_engine_torque", "when": ["after_first_event", "pump_waits"],
		"target": "garage_dyno", "title": "On the dyno",
		"text": "The engine's power at each engine speed: the white line is yours now, the "
				+ "dashed one with the next level. Higher all along means more power through "
				+ "the whole pull."},
	{"id": "pump_buy", "screen": "part_engine_torque", "when": ["after_first_event", "pump_waits"],
		"target": "garage_buy", "title": "Buy it",
		"text": "Better injectors and timing: the engine holds on longer as the sled gets "
				+ "heavy."},
	{"id": "pump_fitted", "screen": "part_engine_torque", "when": ["after_first_event", "pump_built"],
		"target": "garage_back", "title": "Fitted",
		"text": "Your engine makes {power} hp now. Go back, and on to the next event."},
	{"id": "tour_go", "screen": "start", "when": ["event_ready", "after_second_event"],
		"target": "start_garage", "then": "garage", "title": "A look round the garage",
		"text": "Two events done. Tap Garage to see what else you can improve."},
	{"id": "tour_tires", "screen": "garage", "when": ["after_second_event", "has_rear_tire_grade"],
		"target": "pin_rear_tire_grade", "title": "Rear tires",
		"text": "Grip. Better tires spin less, so more of the engine's power pulls the sled. "
				+ "They help on every track."},
	{"id": "tour_weight", "screen": "garage", "when": ["after_second_event", "has_ballast_kg"],
		"target": "pin_ballast_kg", "title": "Free weight",
		"text": "More weight you may move yourself before each pull: back for grip, forward to "
				+ "keep the nose down. The first step is cheap."},
	{"id": "tour_drawbar", "screen": "garage", "when": ["after_second_event", "has_hitch_height_m"],
		"target": "pin_hitch_height_m", "title": "Drawbar",
		"text": "A higher hitch lets the sled press your rear tires harder into the track. It "
				+ "also lifts the front sooner."},
	{"id": "tour_powershift", "screen": "garage",
		"when": ["after_second_event", "has_load_downshift_gears"],
		"target": "pin_load_downshift_gears", "title": "Powershift",
		"text": "Shift a gear down under load, without the clutch. It saves a pull when the "
				+ "engine is about to stall."},
	{"id": "tour_end", "screen": "garage", "when": ["after_second_event"],
		"title": "What to buy first?",
		"text": "See how your pulls end. The wheels spin out: tires or weight. The engine "
				+ "stalls: the pump. Prize money comes in after every event."},
	# The start screen and the event's board.
	{"id": "start_event", "screen": "start", "when": ["event_ready"],
		"target": "start_event", "then": "event", "title": "Your first event",
		"text": "Tap Event to enter it. Practice is a free pull on the same track: it "
				+ "costs nothing and does not count."},
	{"id": "tilt_offer", "screen": "event", "when": ["after_first_event", "can_tilt"],
		"offer": "tilt", "yes": "Try tilting", "no": "Keep slider", "title": "Steer by tilting?",
		"text": "You can also steer by tilting the phone like a steering wheel. Change it "
				+ "whenever you like in the settings."},
	{"id": "event_rivals", "screen": "event", "title": "The running order",
		"text": "Every puller has a turn, and this board lists how far they got. The "
				+ "best four go on to the pull-off. Your turn comes by itself."},
	{"id": "event_pull", "screen": "event", "when": ["player_pull"],
		"target": "board_first", "then": "setup", "title": "Your turn",
		"text": "Tap Pull to set up your tractor."},
	{"id": "event_test", "screen": "event", "when": ["player_decision"],
		"target": "board_first", "title": "Keep it, or pull again?",
		"text": "That was a test pull, to set the sled right. Keep its distance, or pull "
				+ "again later on the sled as it is now. The line above the buttons says what "
				+ "most would do."},
	# The pit board.
	{"id": "setup_track", "screen": "setup", "when": ["first_class"], "target": "setup_track",
		"title": "Today's track",
		"text": "Every track is different. Grip says how well the tires hold, Firmness how "
				+ "hard the ground is. The crew chief's tip is worth reading."},
	{"id": "setup_pressure", "screen": "setup", "when": ["first_class", "pressure"],
		"target": "setup_pressure", "title": "Tire pressure",
		"text": "Soft tires lie flatter: a bigger footprint, for a soft track. Hard tires "
				+ "press their lugs into a firm one. Slide it and watch the footprint under "
				+ "the rear tires."},
	{"id": "setup_gear", "screen": "setup", "when": ["first_class", "crew_gear"],
		"target": "setup_tip", "title": "Your pulling gear",
		"text": "Your crew's trials went best in gear {gear}. Remember it: you select it "
				+ "yourself, just before the pull."},
	{"id": "setup_pull", "screen": "setup", "when": ["first_class"], "target": "setup_pull",
		"then": "pulling", "title": "Ready?",
		"text": "Tap Pull to climb on."},
	# The turn: cards while the tractor stands, hints while it drives.
	{"id": "run_steer", "screen": "pulling", "when": ["to_the_sled", "standing", "slider"],
		"target": "steering", "title": "Steering",
		"text": "Slide it left or right. Let go and the wheels go straight again. At the "
				+ "very ends of the slider the inside brake helps you turn."},
	{"id": "run_tilt", "screen": "pulling", "when": ["to_the_sled", "standing", "tilt"],
		"title": "Steering",
		"text": "Tilt the phone like a steering wheel. The way you held it as the pull "
				+ "began is straight ahead."},
	{"id": "run_gears", "screen": "pulling", "when": ["to_the_sled", "standing", "easy"],
		"target": "gears", "title": "Gears",
		"text": "+ shifts up, − shifts down: past N is R, reverse. The clutch works by "
				+ "itself. Take a low gear to drive to the sled."},
	{"id": "run_gas", "screen": "pulling", "when": ["to_the_sled", "standing", "easy"],
		"target": "gas", "title": "Gas",
		"text": "Slide the lever up for gas. It stays where you leave it. All the way down, "
				+ "the tractor brakes and stands still."},
	{"id": "run_past", "screen": "pulling", "when": ["to_the_sled", "standing"],
		"title": "Drive to the sled",
		"text": "The sled waits on the track with its front to the finish. Drive past it, turn "
				+ "into the lane in front of it and stop there, your back to the sled. The "
				+ "yellow line at the top always says what to do next."},
	{"id": "run_reverse", "screen": "pulling",
		"when": ["to_the_sled", "standing", "easy", "ahead_of_the_hook"], "title": "Back up to the sled",
		"text": "Gas down, then − until you are in R. Back up gently to the white mark in "
				+ "front of the sled, and stop there: the hook-man puts the chain on. The line "
				+ "at the top counts the metres and says which way to steer."},
	{"id": "run_slack", "screen": "pulling", "when": ["taking_up_slack", "standing", "easy"],
		"title": "The chain is on",
		"text": "Now take up the slack: gear 1, a little gas, and creep forward until the "
				+ "mark on the gauge at the top is in the green. Then close the gas."},
	{"id": "run_flag", "screen": "pulling", "when": ["waiting_for_the_flag", "standing", "easy"],
		"target": "gears", "title": "Ready for the flag",
		"text": "The chain is tight. Keep the gas closed, select your pulling gear{gear_words} "
				+ "and hold still. When the flag goes green, slide the gas all the way "
				+ "open and keep it there."},
	{"id": "hint_go", "screen": "pulling", "when": ["pulling", "gas_not_open"], "hint": true,
		"text": "Green flag: gas all the way open!"},
	{"id": "hint_steer", "screen": "pulling", "when": ["pulling", "past_10_m"], "hint": true,
		"text": "Small steering moves: stay between the chalk lines"},
	{"id": "hint_weight", "screen": "pulling", "when": ["pulling", "past_40_m"], "hint": true,
		"text": "The sled gets heavier now: keep the gas open"},
	{"id": "hint_stop", "screen": "pulling", "when": ["releasing", "rolling_on"], "hint": true,
		"text": "Red flag: the pull is over, close the gas"},
	{"id": "run_release", "screen": "pulling", "when": ["releasing", "standing", "easy"],
		"title": "Well pulled!",
		"text": "Gas down, then − to R, and back off a little: the chain goes slack and "
				+ "comes off."},
	{"id": "run_home", "screen": "pulling", "when": ["to_the_parking", "standing"],
		"title": "Back to your bay",
		"text": "Drive back along the lane beside the track to the bay you came from, and "
				+ "stop there. The line at the top counts the metres."},
	{"id": "restart", "screen": "restart", "target": "restart_row", "title": "Stopped short",
		"text": "Before 30 m you may start again. Restart does so right now; later gives you "
				+ "time, on a track others have pulled on; Finish lets this distance count."},
	# After the pull.
	{"id": "result", "screen": "result", "when": ["event_pull"], "target": "result_continue",
		"then": "event", "title": "Your pull",
		"text": "How far you got, and why the pull ended. Replay shows it again from beside "
				+ "the track. Continue goes on with the event."},
	{"id": "event_finished", "screen": "event", "when": ["finished"], "target": "board_first",
		"then": "event_end", "title": "The event is over", "text": "See where you ended up."},
	{"id": "event_end", "screen": "event_end", "target": "board_first", "then": "season",
		"title": "Results",
		"text": "Your place gives you points for the season and prize money for your garage. "
				+ "Every place pays, so finishing at the back still gets you on."},
	{"id": "sponsor", "screen": "season", "when": ["sponsored"], "title": "A sponsor!",
		"text": "Someone liked your first pull: a sponsor puts in {sponsor}, once. With your "
				+ "prize that buys a first upgrade."},
	{"id": "season", "screen": "season", "target": "board_first", "then": "start",
		"title": "The season",
		"text": "Points add up over the season's events. The first two of the championship "
				+ "move up."},
]

# Shows its steps, or skipped (the settings' "Guide").
var on := false
var path := ""
var _seen := {}
# The step showing, by its id; and for how long, a hint [s].
var _current := ""
var _shown_s := 0.0


# The guide as kept in the file at `file_path`; off without one. With ""
# there is no guide and begin() starts none (the tests').
static func read(file_path: String) -> Guide:
	var guide := Guide.new()
	guide.path = file_path
	var file := ConfigFile.new()
	if not file_path.is_empty() and file.load(file_path) == OK:
		guide.on = bool(file.get_value(SECTION, "on", false))
		for id: String in file.get_value(SECTION, "seen", PackedStringArray()):
			guide._seen[id] = true
	return guide


# From the first step: a new career, or on again in the settings.
func begin() -> void:
	if path.is_empty():
		return
	on = true
	_seen.clear()
	_current = ""
	_write()


# No more of it ("Skip guide", or off in the settings).
func skip() -> void:
	on = false
	_current = ""
	_write()


# The step to show now, {} for none. `screen` is where the player is and
# `flags` what holds there; `delta` the time since the last call, for how
# long a hint shows.
func step(screen: String, flags: Dictionary, delta: float) -> Dictionary:
	if not on:
		return {}
	var before := _find(_current)
	if not before.is_empty():
		_shown_s += delta
		var done := false
		if before.get("hint", false):
			done = _shown_s >= HINT_S or not _fits(before, screen, flags)
		elif before.has("then"):
			done = before["then"] == screen
		else:
			done = not screen.is_empty() and not _fits(before, screen, flags)
		if done:
			_mark(_current)
	for candidate in STEPS:
		if not _seen.has(candidate["id"]) and _fits(candidate, screen, flags):
			if _current != candidate["id"]:
				_current = candidate["id"]
				_shown_s = 0.0
			return candidate
	_current = ""
	return {}


# The card's button: the step showing is done.
func next() -> void:
	if not _current.is_empty():
		_mark(_current)


# The choice the card showing offers (a step's "offer"), "" for none.
func offer() -> String:
	return String(_find(_current).get("offer", ""))


func seen(id: String) -> bool:
	return _seen.has(id)


static func _fits(candidate: Dictionary, screen: String, flags: Dictionary) -> bool:
	if candidate["screen"] != screen:
		return false
	for flag: String in candidate.get("when", []):
		if not flags.get(flag, false):
			return false
	return true


static func _find(id: String) -> Dictionary:
	for candidate in STEPS:
		if candidate["id"] == id:
			return candidate
	return {}


func _mark(id: String) -> void:
	_seen[id] = true
	_current = ""
	_write()


func _write() -> void:
	if path.is_empty():
		return
	var file := ConfigFile.new()
	file.set_value(SECTION, "on", on)
	file.set_value(SECTION, "seen", PackedStringArray(_seen.keys()))
	var error := file.save(path)
	if error != OK:
		push_warning("cannot keep the guide: %s" % error_string(error))
