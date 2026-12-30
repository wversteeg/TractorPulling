# The guide for a new player: which card comes next, and which have been
# seen, kept on the device (`path`). A new career starts it (begin());
# "Skip guide" on a card or the settings stop it, and the settings start it
# again. A career under way when the guide came gets only the lessons for
# parts bought from then on (begin_lessons()).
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
# A lesson's flag is this and the part bought, as the garage files name it
# (or the choice's slot); its step is LESSON and the part.
const NEW := "new_"
const LESSON := "lesson_"
# The card that leads to the engine's page, and the parts set there: it
# shows again for each one bought.
const ENGINE_PAGE := "lesson_engine_page"
const ENGINE_SETTINGS: Array[String] = ["fuel_curve_tilt", "wastegate_range", "water_max_kg_s",
	"leanest_fuel_per_air", "map_torque_gain"]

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
				+ "afford its next level. Tap the engine build."},
	{"id": "pump_dyno", "screen": "part_engine_torque", "when": ["after_first_event", "pump_waits"],
		"target": "garage_dyno", "title": "On the dyno",
		"text": "The engine's power at each engine speed: the white line is yours now, the "
				+ "dashed one with the next level. Higher all along means more power through "
				+ "the whole pull."},
	{"id": "pump_buy", "screen": "part_engine_torque", "when": ["after_first_event", "pump_waits"],
		"target": "garage_buy", "title": "Buy it",
		"text": "The pump turned up gives more fuel: the engine holds on longer as the sled "
				+ "gets heavy."},
	{"id": "pump_fitted", "screen": "part_engine_torque", "when": ["after_first_event", "pump_built"],
		"target": "garage_back", "title": "Fitted",
		"text": "Your engine makes {power} hp now. Go back, and on to the next event."},
	{"id": "tour_go", "screen": "start", "when": ["event_ready", "after_second_event"],
		"target": "start_garage", "then": "garage", "title": "A look round the garage",
		"text": "Two events done. Tap Garage to see what else you can improve."},
	{"id": "third_event", "screen": "start", "when": ["event_ready", "before_third_event"],
		"target": "start_event", "then": "event", "title": "On to your third event",
		"text": "Spend your prize money first if you like. Then tap Event: this time you can "
				+ "learn to work the clutch yourself."},
	{"id": "tour_tires", "screen": "garage", "when": ["after_second_event", "has_rear_tire_grade"],
		"target": "pin_rear_tire_grade", "title": "Rear tires",
		"text": "Grip. Better tires spin less, so more of the engine's power pulls the sled. "
				+ "They help on every track."},
	{"id": "tour_weight", "screen": "garage", "when": ["after_second_event", "has_ballast_kg"],
		"target": "pin_ballast_kg", "title": "Free weight",
		"text": "More weight you may move yourself before each pull: back for grip, forward to "
				+ "keep the nose down."},
	{"id": "tour_drawbar", "screen": "garage", "when": ["after_second_event", "has_hitch_height_m"],
		"target": "pin_hitch_height_m", "title": "Pulling hitch",
		"text": "A higher hitch lets the sled press your rear tires harder into the track. It "
				+ "also lifts the front sooner."},
	{"id": "tour_revs", "screen": "garage", "when": ["after_second_event", "has_rated_rpm"],
		"target": "pin_rated_rpm", "title": "Rev limit",
		"text": "The engine holds full fuel to higher revs: the same gear pulls faster, and "
				+ "speed carries you further when the sled gets heavy."},
	{"id": "tour_powershift", "screen": "garage",
		"when": ["after_second_event", "has_load_downshift_gears"],
		"target": "pin_load_downshift_gears", "title": "Powershift",
		"text": "Shift a gear down under load, without the clutch. It saves a pull when the "
				+ "engine is about to stall."},
	{"id": "tour_end", "screen": "garage", "when": ["after_second_event"],
		"title": "What to buy first?",
		"text": "See how your pulls end. The wheels spin out: tires or weight. The engine "
				+ "stalls: the engine build. Prize money comes in after every event."},
	{"id": "engine_wear", "screen": "garage", "when": ["engine_wears"],
		"target": "garage_maintenance", "title": "Engine health",
		"text": "In this class every pull wears the engine, and a worn one may break. Between "
				+ "events you can have it maintained, once: the dearer stages take off more of "
				+ "the wear."},
	# The start screen and the event's board.
	{"id": "start_event", "screen": "start", "when": ["event_ready"],
		"target": "start_event", "then": "event", "title": "Your first event",
		"text": "Tap Event to enter it. Practice is a free pull on the same track: it "
				+ "costs nothing and does not count."},
	{"id": "tilt_offer", "screen": "event", "when": ["after_first_event", "can_tilt"],
		"offer": "tilt", "yes": "Try tilting", "no": "Keep slider", "title": "Steer by tilting?",
		"text": "You can also steer by tilting the phone like a steering wheel. Change it "
				+ "whenever you like in the settings."},
	{"id": "pro_offer", "screen": "event", "when": ["after_second_event", "easy_set"],
		"offer": "pro", "yes": "Try pro", "no": "Stay on easy", "title": "Ready for pro?",
		"text": "In the pro layout you work the clutch yourself, for a better launch, and each "
				+ "rear wheel has its own brake. Change back whenever you like in the settings."},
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
	# A lesson for each part bought ("new_" and the part), before the next pull:
	# at its own slider where it has one, those of the engine on their page.
	{"id": "lesson_engine_torque", "screen": "setup", "when": ["new_engine_torque"],
		"target": "setup_tip", "title": "A stronger engine",
		"text": "More power all the way: the engine keeps its speed up longer as the sled gets "
				+ "heavy. It may pull a gear higher now, so look at your crew's gear again."},
	{"id": "lesson_rated_rpm", "screen": "setup", "when": ["new_rated_rpm"],
		"target": "setup_tip", "title": "A higher rev limit",
		"text": "The engine now holds full fuel to higher revs, so the same gear pulls faster. "
				+ "Speed carries you further when the sled gets heavy."},
	{"id": "lesson_rear_tire_grade", "screen": "setup", "when": ["new_rear_tire_grade"],
		"target": "setup_tip", "title": "Better rear tires",
		"text": "More grip: the wheels spin less for the same gas. With more of your power on "
				+ "the ground a taller gear may work, so look at your crew's gear again."},
	{"id": "lesson_boost_bar", "screen": "setup", "when": ["new_boost_bar"],
		"title": "A bigger turbo",
		"text": "More boost, so more power at the top, but it comes later. Watch the boost "
				+ "gauge at the top left: keep the revs up, or it falls away."},
	{"id": "lesson_turbo_stages", "screen": "setup", "when": ["new_turbo_stages"],
		"title": "Another turbo stage",
		"text": "Each stage feeds the next: far more boost, but it builds up step by step. Keep "
				+ "the revs up at the start and let it come."},
	{"id": "lesson_coolant_c", "screen": "setup", "when": ["new_coolant_c"],
		"title": "A better intercooler",
		"text": "Colder air makes more power, and it stays cold to the end of the pull. You "
				+ "need not set anything for it."},
	{"id": "lesson_load_downshift_gears", "screen": "setup", "when": ["new_load_downshift_gears"],
		"title": "Your powershift",
		"text": "You can now shift a gear down in the middle of the pull, without losing the "
				+ "drive. Wait until the engine drops off, then tap − once."},
	{"id": "lesson_driveline", "screen": "setup", "when": ["new_driveline"],
		"target": "setup_tip", "title": "Another final drive",
		"text": "It changes how fast every gear is, so your old gear is not the same any more. "
				+ "Take the one your crew found."},
	{"id": "lesson_engine", "screen": "setup", "when": ["new_engine"],
		"target": "setup_tip", "title": "Another engine",
		"text": "It makes its power at other revs than the one before, and has its own upgrades "
				+ "in the garage. Take the gear your crew found."},
	{"id": "lesson_rear_tire", "screen": "setup", "when": ["new_rear_tire"],
		"target": "setup_tip", "title": "Other rear tires",
		"text": "They grip in their own way, and suit another final drive: the garage says "
				+ "which. Take the gear your crew found."},
	{"id": "lesson_ballast_kg", "screen": "setup", "when": ["new_ballast_kg"],
		"target": "setup_ballast", "title": "Your free weight",
		"text": "Slide it back for more grip: more weight on the rear tires. But the nose comes "
				+ "up sooner, and with the front in the air it is hard to steer. Slide it forward "
				+ "to keep the nose down."},
	{"id": "lesson_hitch_height_m", "screen": "setup", "when": ["new_hitch_height_m"],
		"target": "setup_hitch", "title": "Your drawbar",
		"text": "Higher, the sled presses your rear tires harder into the track, but it lifts "
				+ "the nose sooner. Lower is calmer. It works together with the weights: change "
				+ "one at a time."},
	{"id": "lesson_engine_page", "screen": "setup", "when": ["engine_lesson"],
		"target": "setup_engine", "then": "setup_engine", "title": "A new engine setting",
		"text": "What you bought is set per pull. Tap Engine."},
	{"id": "lesson_fuel_curve_tilt", "screen": "setup_engine", "when": ["new_fuel_curve_tilt"],
		"target": "setup_fuel_curve", "title": "Fuel curve",
		"text": "To the low end the engine pulls on at low revs, for a heavy track. To the top "
				+ "end it runs harder at high revs, for a fast one. The chart shows what you gain "
				+ "and lose."},
	{"id": "lesson_wastegate_range", "screen": "setup_engine", "when": ["new_wastegate_range"],
		"target": "setup_wastegate", "title": "Wastegate",
		"text": "It caps the boost. Less power, but far less wear: use it when the engine is "
				+ "tired, or when you do not need everything."},
	{"id": "lesson_water_max_kg_s", "screen": "setup_engine", "when": ["new_water_max_kg_s"],
		"target": "setup_water", "title": "Water",
		"text": "Water cools the hot air from the turbo, and that gives power. Too much drowns "
				+ "the engine: look for the top on the chart."},
	# On the water's row: methanol has no water, and its mixture stands there.
	{"id": "lesson_leanest_fuel_per_air", "screen": "setup_engine",
		"when": ["new_leanest_fuel_per_air"], "target": "setup_water", "title": "Methanol mixture",
		"text": "Rich keeps the engine cool. Leaner burns better, until the air gets so hot "
				+ "that it costs more than it gains. Look for the top on the chart."},
	{"id": "lesson_map_torque_gain", "screen": "setup_engine", "when": ["new_map_torque_gain"],
		"target": "setup_map", "title": "Engine map",
		"text": "Sharper gives more power, but the engine wears much faster and may break in "
				+ "the pull. The line under the slider shows the risk."},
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
	# The pro layout, whenever it is first driven.
	{"id": "pro_clutch", "screen": "pulling", "when": ["to_the_sled", "standing", "pro"],
		"target": "clutch", "title": "The clutch",
		"text": "At the top the clutch is pressed: the engine runs free. Slide it down to let it "
				+ "go: in the marked band it slips and starts to pull, below that it holds. Go "
				+ "slowly through the band. It stays where you leave it."},
	{"id": "pro_gears", "screen": "pulling", "when": ["to_the_sled", "standing", "pro"],
		"target": "gears", "title": "Shift with the clutch",
		"text": "A gear only goes in with the clutch pressed. Take a low gear, give a little gas "
				+ "and let the clutch go slowly. Press it again before you stop. Stalled? Press "
				+ "the clutch and the engine starts again."},
	{"id": "pro_brakes", "screen": "pulling", "when": ["to_the_sled", "standing", "pro"],
		"target": "brake_left", "title": "Two brakes",
		"text": "Brake L is the left rear wheel's, brake R the right one's. Both together stop "
				+ "the tractor; one alone turns it sharply to that side. They come off when you "
				+ "let go."},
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
	{"id": "pro_slack", "screen": "pulling", "when": ["taking_up_slack", "standing", "pro"],
		"target": "clutch", "title": "Creep on the clutch",
		"text": "Gear 1, a little gas, and let the clutch just into the band: the tractor creeps "
				+ "forward. Press it again as soon as the mark on the gauge at the top is in the "
				+ "green."},
	{"id": "pro_flag", "screen": "pulling", "when": ["waiting_for_the_flag", "standing", "pro"],
		"target": "clutch", "title": "Your launch",
		"text": "Keep the clutch pressed, select your pulling gear{gear_words} and hold still. At "
				+ "the green flag: gas all the way open, then let the clutch go smoothly. Too fast "
				+ "and the engine bogs or the wheels spin; too slow and it only slips."},
	{"id": "hint_pro_go", "screen": "pulling", "when": ["pulling", "pro", "clutch_pressed"],
		"hint": true, "text": "Green flag: gas open, then slide the clutch down"},
	{"id": "hint_go", "screen": "pulling", "when": ["pulling", "gas_not_open"], "hint": true,
		"text": "Green flag: gas all the way open!"},
	{"id": "hint_steer", "screen": "pulling", "when": ["pulling", "past_10_m"], "hint": true,
		"text": "Small steering moves: stay between the chalk lines"},
	{"id": "hint_weight", "screen": "pulling", "when": ["pulling", "past_40_m"], "hint": true,
		"text": "The sled gets heavier now: keep the gas open"},
	# What the parts bought change in the pull. A light nose is as it should be
	# in the stronger classes, on the launch the bar too; staying on it is not. The revs may dip on the launch as well.
	{"id": "hint_load_downshift_gears", "screen": "pulling",
		"when": ["new_load_downshift_gears", "pulling", "past_40_m", "bogging"],
		"hint": true, "text": "The engine drops off: tap − for a gear down"},
	{"id": "hint_ballast_kg", "screen": "pulling",
		"when": ["new_ballast_kg", "pulling", "past_10_m", "on_the_bar"],
		"hint": true, "text": "On the wheelie bar: next time some weight forward"},
	{"id": "hint_hitch_height_m", "screen": "pulling",
		"when": ["new_hitch_height_m", "pulling", "past_10_m", "on_the_bar"],
		"hint": true, "text": "On the wheelie bar: a lower drawbar keeps the nose down"},
	{"id": "hint_boost_bar", "screen": "pulling",
		"when": ["new_boost_bar", "pulling"],
		"hint": true, "text": "The turbo needs a moment: keep the gas open"},
	{"id": "hint_turbo_stages", "screen": "pulling",
		"when": ["new_turbo_stages", "pulling"],
		"hint": true, "text": "The boost builds up in steps: keep the gas open"},
	{"id": "hint_engine_torque", "screen": "pulling",
		"when": ["new_engine_torque", "pulling", "past_10_m"],
		"hint": true, "text": "More power now: get your speed up early"},
	{"id": "hint_rated_rpm", "screen": "pulling",
		"when": ["new_rated_rpm", "pulling", "past_10_m"],
		"hint": true, "text": "Let it rev: the power goes on higher up now"},
	{"id": "hint_rear_tire_grade", "screen": "pulling",
		"when": ["new_rear_tire_grade", "pulling", "past_40_m"],
		"hint": true, "text": "Your new tires hold on longer: keep the gas open"},
	{"id": "hint_coolant_c", "screen": "pulling",
		"when": ["new_coolant_c", "pulling", "past_40_m"],
		"hint": true, "text": "Cold air keeps the power up to the end"},
	{"id": "hint_driveline", "screen": "pulling",
		"when": ["new_driveline", "pulling", "past_10_m"],
		"hint": true, "text": "Another final drive: feel how fast this gear is"},
	{"id": "hint_engine", "screen": "pulling",
		"when": ["new_engine", "pulling", "past_10_m"],
		"hint": true, "text": "Another engine: listen where it pulls best"},
	{"id": "hint_rear_tire", "screen": "pulling",
		"when": ["new_rear_tire", "pulling", "past_10_m"],
		"hint": true, "text": "Other tires: feel how they take the gas"},
	{"id": "hint_stop", "screen": "pulling", "when": ["releasing", "rolling_on"], "hint": true,
		"text": "Red flag: the pull is over, close the gas"},
	{"id": "run_release", "screen": "pulling", "when": ["releasing", "standing", "easy"],
		"title": "Well pulled!",
		"text": "Gas down, then − to R, and back off a little: the chain goes slack and "
				+ "comes off."},
	{"id": "pro_release", "screen": "pulling", "when": ["releasing", "standing", "pro"],
		"target": "clutch", "title": "Let the chain off",
		"text": "Press the clutch, − to R, and let it go gently to back off a little: the chain "
				+ "goes slack and comes off."},
	{"id": "run_home", "screen": "pulling", "when": ["to_the_parking", "standing"],
		"title": "Back to your bay",
		"text": "Drive back along the lane beside the track to the bay you came from, and "
				+ "stop there. The line at the top counts the metres."},
	{"id": "run_tow", "screen": "pulling", "when": ["clearing_the_sled", "standing"],
		"title": "You are fetched",
		"text": "In this class you do not drive back. Drive on a little, clear of the sled, and "
				+ "stop: a pickup tractor tows you to your bay while the engine cools down."},
	{"id": "restart", "screen": "restart", "target": "restart_row", "title": "Stopped short",
		"text": "Before 30 m you may start again. Restart does so right now; later gives you "
				+ "time, on a track others have pulled on; Finish lets this distance count."},
	# After the pull.
	{"id": "result", "screen": "result", "when": ["event_pull"], "target": "result_continue",
		"then": "event", "title": "Your pull",
		"text": "How far you got, and why the pull ended. Replay shows it again from beside "
				+ "the track. Continue goes on with the event."},
	{"id": "result_log", "screen": "result", "when": ["can_log"], "target": "result_log",
		"title": "The data log",
		"text": "Your tractor has a data logger. Log shows the whole pull: speed, slip, boost and "
				+ "more, and where you lost it."},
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
# Whether it began with the career: not with only the lessons.
var from_the_start := true
# Whether there is no file of it yet: never begun, nor skipped.
var unknown := false
var _seen := {}
# The parts bought with the guide on (bought()).
var _bought := {}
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
		for part: String in file.get_value(SECTION, "bought", PackedStringArray()):
			guide._bought[part] = true
		guide.from_the_start = bool(file.get_value(SECTION, "from_the_start", true))
	else:
		guide.unknown = true
	return guide


# From the first step: a new career, or on again in the settings.
func begin() -> void:
	if path.is_empty():
		return
	on = true
	from_the_start = true
	_seen.clear()
	_bought.clear()
	_current = ""
	_write()


# For a career under way: only the lessons for what is bought from now on.
func begin_lessons() -> void:
	if path.is_empty():
		return
	begin()
	from_the_start = false
	_write()


# A part bought in the garage, by its name in the garage files (or the
# choice's slot): its lesson comes before the next pull.
func bought(part: String) -> void:
	if not on or part.is_empty() or _bought.has(part):
		return
	_bought[part] = true
	if part in ENGINE_SETTINGS:
		_seen.erase(ENGINE_PAGE)
	_write()


# The flags the lessons go by: what has been bought, and whether an engine
# setting's lesson is still to come.
func add_lesson_flags(flags: Dictionary) -> void:
	for part: String in _bought:
		flags[NEW + part] = true
		if part in ENGINE_SETTINGS and not _seen.has(LESSON + part):
			flags["engine_lesson"] = true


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
		if not from_the_start and not _is_lesson(candidate):
			continue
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


# A step that waits for a part bought.
static func _is_lesson(candidate: Dictionary) -> bool:
	return candidate["id"] == ENGINE_PAGE or (candidate.get("when", []) as Array).any(
			func(flag: String) -> bool: return flag.begins_with(NEW))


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
	file.set_value(SECTION, "from_the_start", from_the_start)
	file.set_value(SECTION, "seen", PackedStringArray(_seen.keys()))
	file.set_value(SECTION, "bought", PackedStringArray(_bought.keys()))
	var error := file.save(path)
	if error != OK:
		push_warning("cannot keep the guide: %s" % error_string(error))
	else:
		BrowserCopy.keep(path)
