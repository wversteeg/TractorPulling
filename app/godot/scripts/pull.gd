# The game: a career (data/careers/: a ladder of classes, each with its
# season) of seasons of events, each on its own track, against nine
# scripted rivals (TractorPullEvent, the C++ extension, holds them and the
# rules). The start screen shows the event to come; "Practice" is a free
# pull on its track, "Event" goes to the event's board, where the rivals'
# pulls and the sled operator's verdicts fill in as they are simulated, a
# few each frame (from the start screen on). Before every pull the setup
# screen sets the tractor (the weights and the rear tires' pressure, kept
# for the season). "Garage" spends the prize money each event pays on the
# tractor (the career: money and upgrades carry from season to season).
# The gear on the start screen opens the settings: the control layout and
# the steering (slider or tilt), kept on the device. When the player is due
# they pull (a run, TractorPullRun, stepped by each frame's time and drawn
# from its blended snapshot) or, after a test pull, keep it or pull again. After the
# event its results, every puller, then the season's standings (both
# scroll); then the next event, or a new
# season after the last. A championship finished first or second (the
# career's promotion_place) opens the level above (or,
# at top, the next class) once the level has had the career's minimum
# seasons: the season's board then asks whether to move up or stay and
# defend the title (and the start screen offers it until the next season's
# first pull). The season is saved after every event, and in one after each
# of the player's pulls and decisions (and the tuning on every pull): at the
# next launch the start screen offers to continue it, at the next event or
# in the middle of the one left (a pull not finished starts over), or to
# start a new one.
#
# A pull is the player's whole turn (`whole_turn`): from their bay in the
# parking beside the track, past the sled and back up to it in reverse,
# the chain hooked on, the slack taken up while the official holds the red
# flag, the green flag and the pull (a second official down the track,
# walking ahead of the tractor, waves green while it is good and both wave
# red the moment it is over: stop; the light on the full-pull gantry and
# the HUD's show the same), the chain released by backing off,
# (a pull that stops short of 30 m may be restarted from the line, pulled
# again six places later at an event, or let count: RestartScreen)
# and back to the bay along the return lane while the sled drives itself
# back; the result screen comes once the tractor stands in its bay again.
# From the Supersport 3.6 t up (and with a broken engine) the tractor does
# not drive back: clear of the sled it is stopped, and a pickup tractor
# (PickupView) lifts its nose and tows it to its bay. The result comes as
# soon as it is fetched, its log and the standings with it, and the tow goes
# on behind them (_tow_goes_on()).
# The rivals wait in the bays behind. Without it (and with `autoplay`), a
# pull from the start line, hooked on.
#
# The player drives with the touch controls (DriveControls; the keyboard
# and a gamepad for development), in the easy or the pro layout, steering
# with the slider or by tilting the phone. With
# `autoplay` there are no screens: one pull of the tractor, sled and track
# below, the driver scripted, in gear at full throttle, then the clutch
# dropped.
extends Node3D

enum Screen { START, SETTINGS, HAPTICS, GARAGE, EVENT, SETUP, PULLING, RESULT, EVENT_END,
		SEASON, CAREER, DEALER, REPLAY, LOG, STANDINGS, LICENCES, SHOP,
		ACCOUNT, CAREER_CHOICE }
# The screens the game can be ended from (quit_button).
const QUIT_SCREENS: Array[Screen] = [Screen.START, Screen.EVENT, Screen.EVENT_END, Screen.SEASON]
# Where an online career found may take the screen: elsewhere it waits for
# the start screen. Among them the choice itself: it may be up already, for a
# save that cannot be read.
const CAREER_FOUND_SCREENS: Array[Screen] = [Screen.START, Screen.DEALER, Screen.CAREER,
		Screen.ACCOUNT, Screen.CAREER_CHOICE]
# The menus drawn over the backdrop (MenuBackdrop), not over the venue;
# the 3D world is not drawn behind it.
# A whole turn's stages up to and through the pull: no result yet.
const PULL_STAGES := ["to_the_sled", "taking_up_slack", "waiting_for_the_flag", "pulling"]
# The stages once the pull is over: the chain coming off, the way back.
const AFTER_PULL_STAGES := ["releasing"] + SledView.CHAIN_OFF_STAGES
# The pickup has the tractor: no more driving, the result can be shown.
const TOW_STAGES := ["picked_up", "towed_back"]
# The screens the tow goes on behind.
const TOW_SCREENS: Array[Screen] = [Screen.RESULT, Screen.LOG, Screen.STANDINGS]
const MENU_BACKDROP_SCREENS: Array[Screen] = [Screen.START, Screen.SETTINGS, Screen.HAPTICS,
		Screen.GARAGE, Screen.EVENT, Screen.SETUP, Screen.EVENT_END, Screen.SEASON, Screen.CAREER,
		Screen.DEALER, Screen.LICENCES, Screen.SHOP, Screen.ACCOUNT, Screen.CAREER_CHOICE]

@export var career_path := "res://data/careers/tractor_path.toml"
# The season's draws: the rivals, the running orders and their pulls; -1
# for a new one at every launch.
@export var season_seed := -1
@export var easy_controls_path := "res://data/controls/easy.toml"
@export var pro_controls_path := "res://data/controls/pro.toml"
# Where the settings are kept; they set `pro` and `tilt` at the start
# (not with autoplay).
@export var settings_path := "user://settings.cfg"
# Where the season is saved (TractorPullEvent.get_save()); "" saves nothing.
@export var save_path := "user://season.toml"
# Where the last data log on each track is kept (LogStore); "" keeps none
# beyond the game.
@export var logs_dir := LogStore.DIR
# How the crew chief reads a data log (TractorPullRun.read_log()).
@export var log_reading_path := "res://data/crew/log_reading.toml"
# Where the guide keeps what the player has seen (Guide); "" for no guide.
@export var guide_path := "user://guide.cfg"
@export var pro := false
# The game's language: Texts.AUTO or one of Texts.LANGUAGES.
@export var language := Texts.ENGLISH
@export var tilt := false
@export var autoplay := false
@export var whole_turn := true
@export var autoplay_gear := 6
# A scripted run's look (the snapshot tool): the class's look by its name
# (TractorLook.schemes(); empty, by the tractor's protection), a dealer
# model (TractorModels' style; empty, the class's own), and the venue's
# "size", "time" and "weather" (VenueView.set_look; empty, a sunny club
# event in the day).
@export var autoplay_class := ""
@export var autoplay_model := ""
@export var autoplay_venue := {}
@export var tractor_path := "res://data/tractors/farm_stock_light.toml"
@export var sled_path := "res://data/sleds/light_class.toml"
@export var track_path := "res://data/tracks/ideal_clay_sand.toml"

# How hard the cameras shake (CameraRig.rumble): for full throttle, and for
# each unit of the rear tires' slip ratio.
const RUMBLE_PER_THROTTLE := 0.4
const RUMBLE_PER_SLIP := 1.5
const SELECT_GEAR_S := 0.5
# The scripted driver drops the clutch a moment after selecting the gear:
# a gear goes in only with the clutch pressed.
const DROP_CLUTCH_S := 1.0
const NS_PER_S := 1_000_000_000.0
# The guide stops asking for full gas from this far open [share].
const GUIDE_GAS_OPEN := 0.95
# To the guide, the pedal is still pressed above this [share].
const GUIDE_CLUTCH_PRESSED := 0.9
# To the guide, the engine bogs below this share of its rated speed: about
# where the scripted pullers shift down.
const GUIDE_BOGGING := 0.88
# How long the stopped sled stays in view before the result screen.
const RESULT_DELAY_S := 2.0
# The event so far, from the result: beside the way back in view.
const STANDINGS_SIZE := Vector2(640.0, 640.0)
# Where the tracks a practice pull may be on lie.
const PRACTICE_TRACKS_DIR := "res://data/tracks"
# The replay's camera sees the whole venue [m].
const REPLAY_CAMERA_FAR_M := 600.0
# The rivals' work each frame: slices of steps until this much time is
# spent, so the board keeps the frame rate on a phone. A slice is the least
# a frame runs: 500 steps are 25 ms even at the phone's speed budget (50 µs
# a step, docs/performance.md).
const RIVALS_SLICE_STEPS := 500
const RIVALS_BUDGET_US := 6000
# The officials stand on the left of the lane, in from the left chalk line
# [m]: one this far past the start line; the other down the track, from
# here (his place, or the full-pull line's if nearer) this far ahead of the
# tractor's rear axle, past the line too until the tractor stops. He
# stays there until the sled is back at the start and the tractor this
# far from him or out of the lane, then walks back to his place [m, m/s].
const FLAGMAN_X_M := 9.0
const FLAGMAN_IN_M := 1.5
const END_FLAGMAN_FROM_M := 80.0
const END_FLAGMAN_AHEAD_M := 12.0
const END_FLAGMAN_CLEAR_M := 15.0
const END_FLAGMAN_WALK_M_S := 1.5
# The two officials with nothing in hand: the hook-man by the sled's hook,
# just ahead of the sled and out to the side clear of the widest tractor's
# rear tires (a Pro Stock's are 2.35 m over), while the tractor backs in
# and the chain goes on, then off the track beside it, this far behind
# the hook at the start; and the official who takes the chain off again
# (the distance is read by GPS): waiting off the track beside it at this
# share of the full-pull line (about 80 m), at a run to the sled's hook once
# it has stopped until the chain is off, then walking back [m, m/s,
# share]. During a pull only the two flag officials are on the track: the
# helpers stand past the clay beside the lane's right-hand chalk line, by
# this margin [m].
const HOOK_MAN_ASIDE_M := 1.8
const HOOK_MAN_AHEAD_M := 0.3
const HOOK_MAN_BEHIND_M := 1.5
const HOOK_MAN_WALK_M_S := 1.4
const UNHOOKER_HOME_SHARE := 0.8
const UNHOOKER_AT_HOOK_M := Vector2(0.4, -0.5)
const UNHOOKER_RUN_M_S := 6.0
const UNHOOKER_WALK_M_S := 1.4
const OFF_CLAY_M := 0.5
const OFF_TRACK_M := VenueView.CLAY_PAST_LANE_M + OFF_CLAY_M
# Further than this from the sled's hook, the unhooking official runs (he
# walks back) [m].
const RUN_FROM_M := 3.0
# The side view of the hitch only the last metre before the chain goes on:
# further out the driver needs the view behind to steer [m].
const HITCH_SIDE_VIEW_M := 1.0
# Faster than this backwards, the cameras that follow the tractor's
# heading look the way it drives; this fast forwards, ahead again [m/s].
const DRIVING_BACK_M_S := 0.2
# Closer to the sled's line than this the hitch is lined up with the hook,
# not passing beside the sled [m].
const HITCH_ON_LINE_M := 2.0
# How fast the cameras turn to frame the hitch and the hook, and back
# [1/s].
const FRAMING_RATE_PER_S := 2.0
# Off the hitch, the chain lies on the track this share of its length.
const CHAIN_LYING_SHARE := 0.9
# Where the stopping marker lies in front of the hook: a share of the
# chain's length, where the hitch hooks on.
const MARKER_SHARE := 0.6

# The big screen shows the standings (after a pull), not the TV camera.
var _screen_standings := false
var run := TractorPullRun.new()
var event := TractorPullEvent.new()
var track_view := TrackView.new()
var venue_view := VenueView.new()
# The sky and the sun, lit for each event's time of day (VenueView.light()).
var world := VenueView.environment()
var sun := DirectionalLight3D.new()
var track_marks := TrackMarks.new()
var tractor_view := TractorView.new()
var sled_view := SledView.new()
var chain_view := ChainView.new()
var warm_up := WarmUp.new()
var loading_screen := LoadingScreen.new()
var pickup_view := PickupView.new()
var cameras := CameraRig.new()
var controls := DriveControls.new()
var hud := Hud.new()
var engine_sound := EngineSound.new()
# The crowd heard from the track.
var crowd_sound := CrowdSound.new()
var start_screen := StartScreen.new()
var board := BoardScreen.new()
var setup_screen := SetupScreen.new()
var settings_screen := SettingsScreen.new()
var haptics_screen := HapticsScreen.new()
var licences_screen := LicencesScreen.new()
var shop_screen := ShopScreen.new()
# What the player bought, and whether this game has a shop at all (Android,
# where the game comes from Google Play); the tests stand in for both.
var purchases := Purchases.for_this_build()
# The advertising after an event, for who has not bought the game without.
var ads := Ads.for_this_build()
var has_shop := OS.has_feature("android") # not a text
# The career kept online, for who signs in.
var cloud := CloudCareer.for_this_build()
var account_screen := AccountScreen.new()
var career_choice_screen := CareerChoiceScreen.new()
# Where "Back" on the privacy policy goes: the screen it was opened from.
var _licences_back := Screen.SETTINGS
# Opens a page outside the game, for the tests to stand in for.
var open_page := func(url: String) -> Error: return OS.shell_open(url)
# Whether a problem's report can carry a file, and what opens it in the
# player's mail app, for the tests to stand in for.
var can_attach := ProblemReport.can_attach()
var send_report := func(title: String, text: String, path: String) -> ProblemReport.Outcome:
	return ProblemReport.send(title, text, path)
var haptics := Haptics.new()
var menu_backdrop := MenuBackdrop.new()
var garage_screen := GarageScreen.new()
var career_screen := CareerScreen.new()
var dealer_screen := DealerScreen.new()
# Where "Back" on the career screen goes: the screen it was opened from.
var _career_back := Screen.START
var result_screen := ResultScreen.new()
# The pull's data log, from the result ("Log").
var log_screen := LogScreen.new()
# The event so far, from the result ("Standings").
var standings_board := BoardScreen.new()
# The pull's result was shown while the pickup had the tractor.
var _towed := false
# The last pull's data log, with the settings it was pulled on, and the
# last one on its track before it (LogStore) to lay under it.
var _pull_log := {}
var _previous_pull_log := {}
# The last logs by track (LogStore.key()) while the game runs, for when
# none are kept beyond it (logs_dir "").
var _logs_by_track := {}
var restart_screen := RestartScreen.new()
# The exit button's menu over the pull: settings, exit or cancel.
var exit_screen := ExitScreen.new()
# Ends the game, in the top left corner of the start screen and the event's
# and season's boards (QUIT_SCREENS). A page of a browser cannot end itself:
# none there.
var quit_button := ExitButton.new()
var can_quit := not OS.has_feature("web") # not a text
# What ends the game, for the tests to stand in for.
var end_game := func() -> void: get_tree().quit()
# The guide for a new player, and the card it shows over any screen.
var guide := Guide.new()
var guide_card := GuideCard.new()
# The garage as the start screen or the garage last showed it, for the
# guide (TractorPullEvent.get_garage()).
var _garage := {}
# The gear the crew named on the pit board, 0 none.
var _crew_gear := 0
var flagman := Flagman.new()
var end_flagman := Flagman.new()
var hook_man := Flagman.new()
var unhooker := Flagman.new()
var parked: Array[TractorView] = []
# The white mark on the track in front of the sled's hook: stop the hitch
# there and the chain goes on.
var hitch_marker := MeshInstance3D.new()
# For tests: a scripted driver, called each frame with the run's snapshot,
# returning [throttle, clutch_pedal, gear, steering, brake_left,
# brake_right] for the run in place of the touch controls.
var driver := Callable()
var screen := Screen.START
# The pull being pulled is a practice pull (or autoplay's), not the event's.
var practice := false
# The season's next event is started and waits behind the start screen.
var _event_ready := false
var _title := ""
# The player's name on the big screen's caption in an event pull; none in
# practice.
var _puller_name := ""
var _shown_log := -1
var _shown_turn := ""
var _time_s := 0.0
# Where the officials stand: the full-pull line, and in from the left
# chalk line [m].
var _full_pull_m := 100.0
# Where the official down the track stands now [m down the track].
var _end_flagman_m := END_FLAGMAN_FROM_M
# Where the hook-man and the unhooking official stand now, and the
# hook's place at the start [m, along and across the track].
var _hook_man_at := Vector2.ZERO
var _unhooker_at := Vector2.ZERO
var _hook_start := Vector2.ZERO
# A practice pull's track: 0 the event's own, else one of practice_tracks()
# (1 the first).
var _practice_track := 0
var _practice_tracks := PackedStringArray()
var _practice_tracks_for := ""
var _lane_m := 9.0
# The pull recorded for its replay, the replay's camera and what it shows
# over it.
var replay := PullReplay.new()
var replay_overlay := ReplayOverlay.new()
var _replay_camera := Camera3D.new()
var _left_m := 4.5
# How far left of the lane's middle the sled started [m].
var _start_y_m := 0.0
# Set for each run in _build_turn: whether it is the whole turn, and the
# chain's length [m].
var _whole_turn := false
var _chain_m := 1.0
# The latest snapshot (_show), and the cameras' eased offset from the
# tractor (_camera_target).
var _snapshot := {}
var _framing := Vector3.ZERO
# Since the run ended, while the pull's last moments stay in view.
var _ended_s := 0.0
# The HUD shows why the pull ended.
var _ended_shown := false
# Driving backwards off the chain: the following cameras look back
# (_follow_heading).
var _driving_back := false
# The pull stopped short of the restart line: the choice is shown (and the
# run waits), or was made; the player chose to pull again later.
var _choosing := false
var _choice_made := false
var _moved_back := false
# The exit menu is up (the run stands still), and the settings were opened
# from it (their Back goes to it).
var _paused := false
var _settings_from_pull := false
# The chain has been on in this pull: leaving the event now is no DNS.
var _hooked_on := false
# The event's turn when it was last looked at for saving.
var _saved_turn := ""
# Why this game cannot read the save on the device ("newer" or "damaged",
# TractorPullEvent.check_save()), "" if it can or there is none: _write_save()
# sets that save aside, never writes over it.
var _save_trouble := ""


func _ready() -> void:
	# In the log first, so a tester's console says which build it was.
	print("Tractor Pulling, ", BuildInfo.describe())
	_add_world()
	for node: Node in [venue_view, track_view, track_marks, tractor_view, sled_view, chain_view,
			pickup_view,
			flagman, end_flagman, hook_man, unhooker, hitch_marker, cameras, warm_up, engine_sound,
			crowd_sound]:
		add_child(node)
	var marker := BoxMesh.new()
	marker.size = Vector3(1.2, 0.02, 0.15)
	hitch_marker.mesh = marker
	hook_man.empty_handed()
	unhooker.empty_handed()
	hitch_marker.material_override = Art.material(Color(0.95, 0.95, 0.9), 0.9)
	var layer := CanvasLayer.new()
	for node: Node in [menu_backdrop, hud, controls, start_screen, settings_screen, haptics_screen,
			licences_screen, shop_screen, account_screen, career_choice_screen,
			garage_screen, career_screen, dealer_screen, board, setup_screen, result_screen,
			log_screen, standings_board, restart_screen, exit_screen, replay_overlay, quit_button,
			guide_card, loading_screen]:
		layer.add_child(node)
	quit_button.fires_on_release = true
	quit_button.rounded = true
	quit_button.position = Vector2.ONE * StartScreen.GEAR_MARGIN
	quit_button.size = Vector2.ONE * StartScreen.GEAR_SIZE
	quit_button.tapped.connect(_quit)
	add_child(layer)
	add_child(_replay_camera)
	_replay_camera.far = REPLAY_CAMERA_FAR_M
	result_screen.replay_requested.connect(_start_replay)
	result_screen.log_requested.connect(_show_log)
	result_screen.standings_requested.connect(_show_standings)
	standings_board.first_tapped.connect(func() -> void: _set_screen(Screen.RESULT))
	log_screen.back_requested.connect(func() -> void: _set_screen(Screen.RESULT))
	log_screen.save_requested.connect(func() -> void: log_screen.show_saved(save_pull()))
	result_screen.save_requested.connect(func() -> void: result_screen.show_saved(save_pull()))
	log_screen.report_requested.connect(func() -> void: log_screen.show_words(report_pull()))
	result_screen.report_requested.connect(func() -> void: result_screen.show_words(report_pull()))
	replay_overlay.back_requested.connect(_end_replay)
	controls.camera_requested.connect(func() -> void:
		cameras.next()
		# Kept at once: a phone may close the game between two events. (A
		# scripted run never read the settings, so it writes none.)
		if not autoplay:
			_keep_settings())
	# Again in a practice pull: the pit board first, to set the tractor and
	# the sled for the next (its Back to the menu).
	controls.restart_requested.connect(func() -> void:
		if autoplay:
			_start_autoplay()
		elif practice:
			_show_setup(true))
	controls.exit_requested.connect(_open_exit)
	exit_screen.cancel_requested.connect(_close_exit)
	exit_screen.leave_requested.connect(_leave)
	exit_screen.settings_requested.connect(func() -> void:
		_settings_from_pull = true
		_show_settings())
	start_screen.practice_requested.connect(func() -> void: _show_setup(true))
	start_screen.settings_requested.connect(_show_settings)
	settings_screen.changed.connect(_change_settings)
	settings_screen.guide_changed.connect(func(on: bool) -> void:
		if on:
			guide.begin()
		else:
			guide.skip())
	guide_card.next_tapped.connect(func() -> void: _answer_guide(true))
	guide_card.skip_tapped.connect(func() -> void: _answer_guide(false))
	settings_screen.language_changed.connect(func(choice: String) -> void:
		language = choice
		Texts.apply(language)
		_keep_settings())
	settings_screen.sound_changed.connect(func(on: bool) -> void:
		engine_sound.enabled = on
		crowd_sound.enabled = on
		_keep_settings())
	settings_screen.debug_changed.connect(func(on: bool) -> void:
		hud.debug = on
		_keep_settings())
	settings_screen.fps_changed.connect(func(on: bool) -> void:
		hud.show_fps = on
		_keep_settings())
	settings_screen.graphics_changed.connect(func(level: Graphics.Level) -> void:
		_set_graphics(level)
		_keep_settings())
	settings_screen.frame_rate_changed.connect(func(rate: int) -> void:
		Graphics.cap_frame_rate(rate)
		_keep_settings())
	settings_screen.haptics_requested.connect(func() -> void:
		haptics_screen.show_haptics(haptics.enabled_by_key())
		_set_screen(Screen.HAPTICS))
	haptics_screen.changed.connect(func(by_key: Dictionary) -> void:
		haptics.set_enabled_by_key(by_key)
		_keep_settings())
	haptics_screen.done.connect(func() -> void: _set_screen(Screen.SETTINGS))
	settings_screen.licences_requested.connect(func() -> void:
		_licences_back = Screen.SETTINGS
		licences_screen.show_page(0)
		_set_screen(Screen.LICENCES))
	settings_screen.report_requested.connect(func() -> void:
		settings_screen.show_words(report_problem()))
	licences_screen.done.connect(func() -> void: _set_screen(_licences_back))
	_connect_cloud()
	start_screen.has_shop = has_shop
	start_screen.shop_requested.connect(_show_shop)
	shop_screen.buy_requested.connect(func() -> void: purchases.buy())
	shop_screen.redeem_requested.connect(func(code: String) -> void:
		purchases.redeem(code, open_page))
	shop_screen.done.connect(func() -> void: show_start())
	purchases.changed.connect(func() -> void:
		if screen == Screen.SHOP:
			shop_screen.show_shop(purchases))
	settings_screen.privacy_requested.connect(func() -> void: ads.show_privacy_choice())
	ads.changed.connect(_show_privacy_choice)
	# Back to the exit menu over the pull it was opened from, else to
	# the start screen.
	settings_screen.done.connect(func() -> void:
		if _settings_from_pull:
			_settings_from_pull = false
			_set_screen(Screen.PULLING)
			_open_exit()
		else:
			show_start())
	settings_screen.money_requested.connect(func(amount_eur: int) -> void:
		if event.add_money(amount_eur):
			_save_season()
		settings_screen.show_money(int(event.get_garage().get("money_eur", 0))))
	garage_screen.event = event
	start_screen.garage_requested.connect(func() -> void:
		garage_screen.show_workshop()
		_show_garage())
	garage_screen.paint_shop_requested.connect(func() -> void: _show_dealer(true))
	dealer_screen.buy_requested.connect(func(model: int, paint: int) -> void:
		var error := event.buy_tractor(model, paint)
		if error.is_empty():
			_save_season()
			show_start()
		else:
			_show_dealer(false, Texts.t("Cannot buy it: %s.") % Texts.t(error)))
	dealer_screen.paint_requested.connect(func(paint: int) -> void:
		var error := event.repaint(paint)
		if error.is_empty():
			_save_season()
			_show_garage(Texts.t("Painted %s.") % Texts.t(event.get_dealer()["paints"][paint]["name"]))
		else:
			_show_dealer(true, Texts.t("Cannot paint it: %s.") % Texts.t(error)))
	dealer_screen.back_requested.connect(func() -> void: _show_garage())
	garage_screen.buy_requested.connect(func(index: int) -> void:
		var error := event.buy_upgrade(index)
		if error.is_empty():
			guide.bought(String(event.get_garage()["upgrades"][index]["part"]))
			_save_season()
		_refresh_garage("" if error.is_empty()
				else Texts.t("Cannot buy it: %s.") % Texts.t(error)))
	garage_screen.choice_requested.connect(func(choice: int, alternative: int) -> void:
		var chosen: Dictionary = event.get_garage()["choices"][choice]
		var owned: bool = chosen["alternatives"][alternative]["owned"]
		var error := event.fit_alternative(choice, alternative) if owned \
				else event.buy_alternative(choice, alternative)
		if error.is_empty():
			if not owned:
				guide.bought(String(chosen["slot"]))
			_save_season()
		_refresh_garage("" if error.is_empty() else Texts.t("Cannot fit it: %s." if owned
				else "Cannot buy it: %s.") % Texts.t(error)))
	garage_screen.maintain_requested.connect(func(stage: int) -> void:
		var error := event.maintain(stage)
		if error.is_empty():
			_save_season()
		_refresh_garage("Maintained." if error.is_empty() else Texts.t("Cannot maintain it: %s.") % Texts.t(error)))
	garage_screen.new_engine_requested.connect(func() -> void:
		var error := event.new_engine()
		if error.is_empty():
			_save_season()
		_refresh_garage("A new engine fitted." if error.is_empty() else Texts.t("Cannot fit one: %s.") % Texts.t(error)))
	garage_screen.done.connect(show_start)
	setup_screen.tuning_changed.connect(func(ballast_position: float, bar: float,
			hitch_m: float) -> void:
		event.set_tuning(ballast_position, bar, hitch_m)
		setup_screen.show_values(event.get_tuning())
		setup_screen.show_tuned(event.get_tractor_dimensions()))
	setup_screen.engine_changed.connect(func(fuel_curve: float, wastegate: float,
			water: float, map: float, mixture: float) -> void:
		event.set_engine_tuning(fuel_curve, wastegate, water, map, mixture)
		setup_screen.show_values(event.get_tuning()))
	setup_screen.start_changed.connect(func(y_m: float) -> void: event.set_start(y_m))
	setup_screen.sled_changed.connect(func(steps: int) -> void:
		event.set_practice_sled(steps)
		setup_screen.show_sled_words(event.get_practice_sled(_practice_track_path())))
	setup_screen.pull_requested.connect(func() -> void:
		_save_season()
		_load_pull(_start_practice if practice else _start_event_pull))
	setup_screen.track_requested.connect(func(step: int) -> void:
		_practice_track = posmod(_practice_track + step, practice_tracks().size() + 1)
		_show_practice_track()
		setup_screen.show_sled(event.get_practice_sled(_practice_track_path())))
	setup_screen.back_requested.connect(func() -> void:
		if practice:
			show_start()
		else:
			_set_screen(Screen.EVENT))
	start_screen.event_requested.connect(func() -> void: _set_screen(Screen.EVENT))
	# The event the player had begun: back to its board.
	start_screen.continue_requested.connect(func() -> void:
		if event.get_event().get("under_way", false):
			_set_screen(Screen.EVENT)
		else:
			show_start())
	start_screen.new_season_requested.connect(func() -> void: _choose_season())
	career_screen.start_requested.connect(func(rung: int) -> void:
		var seed := _seed()
		_season_started(event.choose_season(rung, seed), seed))
	career_screen.back_requested.connect(func() -> void: _set_screen(_career_back))
	start_screen.move_up_requested.connect(_move_up)
	start_screen.new_career_requested.connect(_new_season.bind(true))
	settings_screen.new_career_requested.connect(func(rung: int, keep_money: bool) -> void:
		_new_season(true, rung, keep_money))
	board.first_tapped.connect(_on_board_first)
	board.second_tapped.connect(_on_board_second)
	restart_screen.restart_requested.connect(func() -> void:
		run.restart()
		haptics.restart()
		controls.reset()
		_choice_made = false
		_end_choice())
	restart_screen.move_back_requested.connect(func() -> void:
		_moved_back = true
		run.decline_restart()
		_end_choice())
	restart_screen.finish_requested.connect(func() -> void:
		run.decline_restart()
		_end_choice())
	# Again after a practice pull: the pit board first, to set the tractor
	# and the sled for the next.
	result_screen.again_requested.connect(func() -> void:
		if autoplay:
			_start_practice()
		else:
			_show_setup(true))
	result_screen.menu_requested.connect(show_start)
	result_screen.continue_requested.connect(func() -> void: _set_screen(Screen.EVENT))
	if autoplay:
		Texts.apply(language)
		_start_autoplay()
	else:
		BrowserCopy.restore([settings_path, guide_path, save_path, cloud.account_path()])
		var save_before := _kept_save()
		var settings := GameSettings.read(settings_path)
		pro = settings.pro
		tilt = settings.tilt
		hud.guidance = settings.guidance
		hud.debug = settings.debug
		hud.show_fps = settings.fps
		language = settings.language
		cameras.view = settings.view
		Texts.apply(language)
		_set_graphics(settings.graphics)
		Graphics.cap_frame_rate(settings.frame_rate)
		engine_sound.enabled = settings.sound
		crowd_sound.enabled = settings.sound
		haptics.set_enabled_by_key(settings.haptics)
		guide = Guide.read(guide_path)
		var error := event.load_career(career_path)
		if not error.is_empty():
			push_error("cannot load the career: " + error)
			start_screen.show_event({}, error)
			_set_screen(Screen.START)
		elif not _resume_season():
			if not _save_trouble.is_empty():
				_meet_online_career()
			else:
				# A season over (or none yet): the next one, where the player
				# picks if more than one class or level is open. Never played
				# before: with the guide.
				if not save_path.is_empty() and not FileAccess.file_exists(save_path):
					guide.begin()
				_choose_season(-1, false)
		# A career under way from before the guide: the lessons for what it
		# buys. Not without a save, or a career that cannot be read: a new
		# player's guide is still to begin.
		if error.is_empty() and guide.unknown and not guide.on and _save_trouble.is_empty() \
				and not save_path.is_empty() and FileAccess.file_exists(save_path):
			guide.begin_lessons()
		if error.is_empty():
			if _save_trouble.is_empty():
				cloud.launched(save_before, _kept_save(), _career_is_new())
			else:
				cloud.launched("", "", true, true)


# The account: signing in and out from its screen, and the online career
# found to be another than the one here.
func _connect_cloud() -> void:
	add_child(cloud)
	settings_screen.account_button.visible = cloud.available()
	settings_screen.account_requested.connect(_show_account)
	dealer_screen.sign_in_requested.connect(_show_account)
	account_screen.sign_in_requested.connect(func() -> void: cloud.sign_in())
	account_screen.sign_out_requested.connect(func() -> void: cloud.sign_out())
	account_screen.delete_requested.connect(func() -> void: cloud.delete_account())
	account_screen.privacy_requested.connect(func() -> void:
		_licences_back = Screen.ACCOUNT
		licences_screen.show_page(LicencesScreen.PAGES.size() - 1)
		_set_screen(Screen.LICENCES))
	account_screen.done.connect(func() -> void:
		cloud.give_up_sign_in()
		show_start())
	career_choice_screen.chosen.connect(func(online: bool) -> void:
		if online:
			if not _take_online_career():
				career_choice_screen.show_failed()
		elif _awaits_career():
			_new_season(true)
		else:
			cloud.keep_own()
			show_start())
	cloud.changed.connect(func() -> void:
		if screen == Screen.ACCOUNT:
			account_screen.show_account(cloud))
	# How it went, on the screen they left from.
	cloud.came_back.connect(func() -> void:
		account_screen.show_account(cloud)
		_set_screen(Screen.ACCOUNT))
	cloud.career_found.connect(func() -> void:
		if screen in CAREER_FOUND_SCREENS:
			_meet_online_career())


func _show_account() -> void:
	_settings_from_pull = false
	cloud.try_now()
	account_screen.show_account(cloud)
	_set_screen(Screen.ACCOUNT)


# The save on the device, "" without one.
func _kept_save() -> String:
	return FileAccess.get_file_as_string(save_path) \
			if not save_path.is_empty() and FileAccess.file_exists(save_path) else ""


# Whether the career has nothing in it yet but, at most, its first tractor.
func _career_is_new() -> bool:
	var career := event.get_career()
	return int(career.get("unlocked", 0)) == 0 and int(career.get("seasons", 0)) == 0 \
			and int(event.get_season().get("scored", 0)) == 0 \
			and not event.get_event().get("under_way", false)


# The save cannot be read, and the player has not picked yet what to play on
# with.
func _awaits_career() -> bool:
	return not _save_trouble.is_empty() and event.get_garage().is_empty()


# The career found online; null if there is none, or this build cannot read
# it. A season the data has changed under still has its career.
func _online_career() -> TractorPullEvent:
	if cloud.state != CloudCareer.State.FOUND:
		return null
	var text: String = cloud.found()["text"]
	if TractorPullEvent.check_save(text) != "readable":
		cloud.refuse_found()
		return null
	var online := TractorPullEvent.new()
	online.load_career(career_path)
	online.resume_career(text)
	return online


# Another career is online: played on with at once if the one here has
# nothing that one lacks, else the player picks. False if there is none, or
# this build cannot read it. Where the save here cannot be read the player
# always picks, without an online one too: it stays as it is until then.
func _meet_online_career() -> bool:
	var online := _online_career()
	if _awaits_career():
		career_choice_screen.show_unreadable(_save_trouble == "newer",
				"" if online == null else CareerChoiceScreen.describe(online))
		_set_screen(Screen.CAREER_CHOICE)
		return true
	if online == null:
		return false
	if cloud.may_take_found():
		# Where it cannot be kept, on with the one here: asked again next time.
		return _take_online_career()
	career_choice_screen.show_choice(CareerChoiceScreen.describe(event),
			CareerChoiceScreen.describe(online))
	_set_screen(Screen.CAREER_CHOICE)
	return true


# The online career in place of the one here, as if the game was launched
# with it; false if it cannot be kept on the device.
func _take_online_career() -> bool:
	var text: String = cloud.found()["text"]
	if not _write_save(text):
		return false
	cloud.take_found()
	if guide.on and guide.from_the_start:
		guide.skip()
	_event_ready = false
	if not _resume_season():
		_choose_season(-1, false)
	return true


func _start_autoplay() -> void:
	practice = true
	_puller_name = ""
	run.clear_parking()
	if _build(run.setup(tractor_path, sled_path, track_path, _controls_path())):
		_set_screen(Screen.PULLING)


# The settings picked, kept on the device for the next launch.
func _change_settings(is_pro: bool, by_tilt: bool, guidance: bool) -> void:
	pro = is_pro
	tilt = by_tilt
	hud.guidance = guidance
	_keep_settings()


# The settings as they are now, kept on the device for the next launch.
func _keep_settings() -> void:
	var settings := GameSettings.new()
	settings.pro = pro
	settings.tilt = tilt
	settings.guidance = hud.guidance
	settings.sound = engine_sound.enabled
	settings.debug = hud.debug
	settings.fps = hud.show_fps
	settings.graphics = Graphics.level
	settings.frame_rate = Graphics.frame_rate
	settings.language = language
	settings.view = cameras.view
	settings.haptics = haptics.enabled_by_key()
	var error := settings.write(settings_path)
	if error != OK:
		push_warning("cannot keep the settings: %s" % error_string(error))


func _controls_path() -> String:
	return pro_controls_path if drives_pro() else easy_controls_path


# The pull's layout: the settings', but easy while the guide takes the
# player through their first event.
func drives_pro() -> bool:
	return pro and not _guides_first_event()


# The guide is on, in the career's first event.
func _guides_first_event() -> bool:
	return guide.on and guide.from_the_start and int(event.get_career().get("rung", -1)) == 0 \
			and int(event.get_career().get("seasons", 0)) == 0 \
			and int(event.get_season().get("scored", 0)) == 0


func _seed() -> int:
	return season_seed if season_seed >= 0 else randi()


# A new season on the player's rung (a class at a level); with
# `new_career` also a new career on rung `rung` (the first, unless the
# settings picked another for testing; the garage's start money, or with
# `keep_money` the money there was, for testing; nothing bought), else the
# career carries over.
func _new_season(new_career: bool = false, rung: int = 0, keep_money: bool = false) -> void:
	var seed := _seed()
	var money_eur := int(event.get_garage().get("money_eur", 0))
	var error := event.new_career_at(rung, seed) if new_career else event.new_season(seed)
	if new_career and error.is_empty():
		guide.begin()
	if new_career and keep_money and error.is_empty():
		event.add_money(money_eur - int(event.get_garage().get("money_eur", 0)))
	_season_started(error, seed)


# A new season: with more than one class or level open, the career screen
# first, to pick where (`pick`, the highest open by default; "Back" to the
# screen before unless `can_go_back` is false); else a new season on the
# player's level.
func _choose_season(pick: int = -1, can_go_back: bool = true) -> void:
	var career := event.get_career()
	if int(career.get("unlocked", 0)) == 0:
		_new_season()
		return
	_career_back = screen
	career_screen.show_career(career, pick, can_go_back)
	_set_screen(Screen.CAREER)


# The class a title opened, and a new season in it; money and upgrades
# carry over.
func _move_up() -> void:
	var seed := _seed()
	_season_started(event.move_up(seed), seed)


func _season_started(error: String, seed: int) -> void:
	_event_ready = false
	if not error.is_empty():
		push_error("cannot start the season: " + error)
	else:
		# One line on the console, which CI's Windows and web checks look
		# for: the extension and the data loaded. Debug builds
		# also count the data files the export carries; a release build
		# skips the walk.
		var season := event.get_season()
		var line := "A season of %d events, %d pullers, seed %d" % [season["events"],  # not a text
				PackedStringArray(season["names"]).size(), seed]
		if OS.is_debug_build():
			line += "; %d data files" % _count_data_files("res://data")  # not a text
		print(line)
		_save_season()
	show_start(error)


# The .toml files under `directory`, its subdirectories included.
static func _count_data_files(directory: String) -> int:
	var count := 0
	for file in DirAccess.get_files_at(directory):
		if file.get_extension() == "toml":
			count += 1
	for subdirectory in DirAccess.get_directories_at(directory):
		count += _count_data_files(directory.path_join(subdirectory))
	return count


# The season saved at `save_path`, picked up again and offered on the start
# screen; false if there is none (or it is over, or nothing is pulled in it
# yet: nothing to lose then), its career then carrying into a new season; or
# if it cannot be read (_save_trouble). The event under way goes on where it
# was.
func _resume_season() -> bool:
	if save_path.is_empty() or not FileAccess.file_exists(save_path):
		return false
	var text := _kept_save()
	var readable := TractorPullEvent.check_save(text)
	_save_trouble = "" if readable == "readable" else readable
	var error := event.resume_career(text)
	if not error.is_empty():
		push_warning("cannot continue the saved season: " + error)
		return false
	var season := event.get_season()
	var info := event.get_event()
	if season.get("over", true) or (int(season.get("scored", 0)) == 0
			and not info.get("under_way", false)):
		return false
	_event_ready = not info.is_empty()
	_saved_turn = info.get("turn", "")
	start_screen.show_choice(season, event.get_career())
	_set_screen(Screen.START)
	return true


# The event so far is saved whenever its turn passes to or from the player,
# and at its end: what the rivals pull in between comes out the same again.
func _save_event_turn() -> void:
	var turn := event.get_turn()
	if turn != _saved_turn:
		_saved_turn = turn
		if turn != "rivals":
			_save_season()


# Saves the season so far, with the career, for the next launch. A season
# that is over is kept for its career: the next launch starts a new season
# with it.
func _save_season() -> void:
	if save_path.is_empty() or autoplay:
		return
	var text := event.get_save()
	# Without a season there is nothing to keep, and the save stays.
	if not text.is_empty() and _write_save(text):
		cloud.saved(text, _career_is_new())


# Whether `text` is the save on the device now; if not, the old one still is.
func _write_save(text: String) -> bool:
	# Written beside the save, then renamed over it: an app killed mid-write
	# (Android does that to apps in the background) leaves the old save whole.
	var written := save_path + ".tmp"
	var file := FileAccess.open(written, FileAccess.WRITE)
	if file == null:
		push_warning("cannot save the season: %s" % error_string(FileAccess.get_open_error()))
		return false
	file.store_string(text)
	file.close()
	# A full storage cuts the file short, and only reading it back tells.
	if FileAccess.get_file_as_string(written) != text:
		push_warning("cannot save the season: it is not written whole")
		DirAccess.remove_absolute(ProjectSettings.globalize_path(written))
		return false
	# A save that cannot be read is kept beside the new one, by the time.
	var aside := ""
	if not _save_trouble.is_empty() and FileAccess.file_exists(save_path):
		aside = "%s_unread_%s.%s" % [save_path.get_basename(),
				Time.get_datetime_string_from_system().replace(":", "-"), save_path.get_extension()]
		if not _rename(save_path, aside):
			return false
	if not _rename(written, save_path):
		# Back in its place: without a save the next launch begins anew.
		if not aside.is_empty():
			_rename(aside, save_path)
		return false
	_save_trouble = ""
	BrowserCopy.keep(save_path)
	return true


func _rename(from: String, to: String) -> bool:
	var error := DirAccess.rename_absolute(ProjectSettings.globalize_path(from),
			ProjectSettings.globalize_path(to))
	if error != OK:
		push_warning("cannot save the season: %s to %s: %s" % [from.get_file(), to.get_file(),
				error_string(error)])
	return error == OK


# The start screen, with the season's next event started behind it; first
# the dealer, while the class's tractor is not bought.
func show_start(error: String = "") -> void:
	_settings_from_pull = false
	if error.is_empty() and _meet_online_career():
		return
	if error.is_empty() and event.get_dealer().get("needs_tractor", false):
		_show_dealer(false)
		return
	if error.is_empty() and not _event_ready:
		error = event.start_event()
		_event_ready = error.is_empty()
	if not error.is_empty():
		push_error("cannot start the event: " + error)
	_garage = event.get_garage()
	start_screen.show_event(event.get_event(), error, event.get_career())
	_set_screen(Screen.START)
	_prepare_ad()


# The class at the bottom of the career, where ads come less often.
func _in_first_class() -> bool:
	var career := event.get_career()
	var choices: Array = career.get("choices", [])
	return not choices.is_empty() and choices[0]["class_name"] == career.get("class_name")


# An ad ready for the event's end; the start screen, where this is called
# too, is where Google's consent form may ask.
func _prepare_ad() -> void:
	if not purchases.ad_free():
		ads.prepare(_in_first_class(), screen == Screen.START)


# Between an event's last board and what comes next; never over a pull.
# `first_class` as the event was: what comes next may be another class.
func _show_ad(first_class: bool) -> void:
	if not purchases.ad_free():
		ads.show(first_class)


func _show_privacy_choice() -> void:
	settings_screen.privacy_button.visible = ads.has_privacy_choice() and not purchases.ad_free()


# The garage's workshop as it is now, with the paint shop if the class's
# dealer paints; `message` what the last purchase said, if anything.
func _show_garage(message: String = "") -> void:
	garage_screen.has_paint_shop = not (event.get_dealer().get("models", []) as Array).is_empty()
	_refresh_garage(message)
	_set_screen(Screen.GARAGE)


# The garage as it is now, and the tractor in it with the parts fitted.
func _refresh_garage(message: String = "") -> void:
	var dimensions := event.get_tractor_dimensions()
	_garage = event.get_garage()
	garage_screen.show_garage(_garage, message)
	garage_screen.show_tractor(dimensions, class_look(dimensions))


# The class's dealer: to buy the class's tractor, or (`paint_shop`) to
# paint the one bought; `message` what the last try said.
func _show_dealer(paint_shop: bool, message: String = "") -> void:
	var dimensions := event.get_tractor_dimensions()
	dealer_screen.can_sign_in = cloud.available() and not cloud.signed_in() and _career_is_new()
	dealer_screen.show_dealer(event.get_dealer(), dimensions, _class_base_look(dimensions),
			paint_shop, message)
	_set_screen(Screen.DEALER)


# The event's name in the game's language, for a text it is a part of.
func _event_name() -> String:
	return Texts.t(String(event.get_event().get("name", "")))


# The setup screen before a pull: the tractor's tuning. For
# a practice pull (`for_practice`) or the event's pull that is due.
func _show_setup(for_practice: bool) -> void:
	practice = for_practice
	_crew_gear = int(event.get_crew_report().get("gear", 0))
	var info := event.get_event()
	var which := Texts.t("Practice") if practice else EventTexts.pull_name(info.get("pull_kind", ""),
			info.get("pull_off_round", 0))
	setup_screen.show_setup("%s  ·  %s" % [which, _event_name()], event.get_tuning(),
			drives_pro(),
			tilt and controls.tilt_steering.available(), info.get("track", {}),
			String(info.get("name", "")), event.get_crew_report())
	var dimensions := event.get_tractor_dimensions()
	setup_screen.show_tractor(dimensions, class_look(dimensions))
	setup_screen.show_engine(float(info.get("engine_wear", 0.0)), info.get("engine_wears", false))
	if practice:
		_show_practice_track()
		setup_screen.show_sled(event.get_practice_sled(_practice_track_path()))
	_set_screen(Screen.SETUP)


# The tracks a practice pull may be on besides the event's: every track
# file, by name, but the event's own (choice 0), read once for each event
# (a new event starts the choice on its own track again).
func practice_tracks() -> PackedStringArray:
	var info := event.get_event()
	var key := "%s %s" % [info.get("index", -1), info.get("name", "")]
	if key != _practice_tracks_for:
		_practice_tracks_for = key
		_practice_tracks.clear()
		_practice_track = 0
		var event_track: Dictionary = info.get("track", {})
		for path in track_files():
			if event.get_track_info(path) != event_track:
				_practice_tracks.append(path)
	return _practice_tracks


# Every track file, by name.
static func track_files() -> PackedStringArray:
	var files := DirAccess.get_files_at(PRACTICE_TRACKS_DIR)
	var tracks := PackedStringArray()
	for file in files:
		# An exported game lists its files with .remap: the same track.
		var name := file.trim_suffix(".remap")
		if name.ends_with(".toml"):
			tracks.append(PRACTICE_TRACKS_DIR + "/" + name)
	tracks.sort()
	return tracks


# A track file's name in words: "dry_hard_clay.toml" reads "Dry hard clay".
static func track_name_of(path: String) -> String:
	var words := path.get_file().trim_suffix(".toml").split("_")
	for i in words.size():
		words[i] = words[i].left(1).to_upper() + words[i].substr(1)
	return " ".join(words)


# The practice pull's track on the setup screen: the event's own (choice
# 0, with the crew's report), or one of practice_tracks().
func _show_practice_track() -> void:
	var path := _practice_track_path()
	if path.is_empty():
		var info := event.get_event()
		setup_screen.show_track_choice(info.get("track", {}),
				Texts.t("The event's: %s") % _event_name(), event.get_crew_report())
	else:
		setup_screen.show_track_choice(event.get_track_info(path), track_name_of(path), {})


func _practice_track_path() -> String:
	var tracks := practice_tracks()
	if _practice_track <= 0 or _practice_track > tracks.size():
		return ""
	return tracks[_practice_track - 1]


# The next run is the whole turn from the player's bay, or the pull alone.
# Each event lays its parking out in its own way (VenueView.PARKINGS).
func _place_parking() -> void:
	if whole_turn and not autoplay:
		venue_view.set_parking_layout(int(event.get_event().get("index", 0)))
		var bay: Vector3 = venue_view.bays()[0]
		run.set_parking(bay.x, bay.y, bay.z)
	else:
		run.clear_parking()


# Starts a pull behind the loading screen: `start` builds it, in one go, so
# the screen is drawn first; and it stays until every effect is warmed up.
# The run stands still meanwhile (_stands_still()).
func _load_pull(start: Callable) -> void:
	if loading_screen.visible:
		return
	loading_screen.show_loading(_pull_title())
	# The first comes before the screen is drawn, the second after.
	for i in 2:
		await get_tree().process_frame
	start.call()
	# (A pull that cannot be built leaves the pit board up, where nothing is
	# warmed up.)
	while screen == Screen.PULLING and warm_up.is_busy():
		await get_tree().process_frame
	await get_tree().process_frame
	loading_screen.visible = false


# Which pull is next and where, for the titles.
func _pull_title() -> String:
	if practice:
		var path := _practice_track_path()
		return "%s  ·  %s" % [Texts.t("Practice"),
				_event_name() if path.is_empty() else Texts.t(track_name_of(path))]
	var info := event.get_event()
	return "%s  ·  %s" % [EventTexts.pull_name(info.get("pull_kind", ""),
			info.get("pull_off_round", 0)), _event_name()]


func _start_practice() -> void:
	practice = true
	_puller_name = ""
	var path := _practice_track_path()
	_title = _pull_title()
	_place_parking()
	if _build(run.setup_practice(event, _controls_path(), path)):
		_set_screen(Screen.PULLING)


func _start_event_pull() -> void:
	var info := event.get_event()
	practice = false
	_puller_name = str(_player_line(event.get_standings()).get("name", ""))
	_title = _pull_title()
	_place_parking()
	if _build(run.setup_event_pull(event, _controls_path())):
		# The chequered flag: at the full-pull line, in a pull-off at the
		# round's best so far.
		var round := int(info.get("pull_off_round", 0))
		var chequered_m := best_in_pull_off(event.get_log(0), round) if round > 0 \
				else float(info.get("full_pull_m", run.get_dimensions()["full_pull_line_m"]))
		venue_view.show_flags(info.get("pull_kind", "") == "test", chequered_m)
		_set_screen(Screen.PULLING)


# The best distance pulled so far in pull-off round `pull_off_round` (from
# the event's log), where the chequered flag stands; -1 for none or outside
# a pull-off.
static func best_in_pull_off(log: Array, pull_off_round: int) -> float:
	var best := -1.0
	if pull_off_round <= 0:
		return best
	for entry: Dictionary in log:
		if entry.get("kind", "") == "pull_off" and int(entry.get("pull_off_round", 0)) \
				== pull_off_round and not entry.get("disqualified", false):
			best = maxf(best, float(entry.get("reached_m", -1.0)))
	return best


# Builds the views for the run just set up, if `error` is ""; false if not.
func _build(error: String) -> bool:
	if not error.is_empty():
		push_error("cannot set up the pull: " + error)
		return false
	var dimensions := run.get_dimensions()
	# The banner over the class's own full-pull line: a test pull or a
	# pull-off moves the chalk line, not the banner.
	dimensions["banner_line_m"] = float(event.get_event().get("standard_full_pull_m",
			dimensions["full_pull_line_m"]))
	for child in track_view.get_children():
		child.queue_free()
	track_view.build(dimensions)
	# The event's size and time of day dress the venue (a scripted run, on
	# no event, a club event in the day), the loaded track's soil its colour.
	var look: Dictionary = autoplay_venue.duplicate() if autoplay else event.get_event().duplicate()
	look["track"] = {
		"clay_fraction": dimensions.get("clay_fraction", VenueView.DEFAULT_CLAY_FRACTION),
		"moisture": dimensions.get("moisture", VenueView.DEFAULT_MOISTURE)}
	# Dressed in the class's colour.
	look["dress"] = _class_base_look(dimensions).paint
	venue_view.set_look(look)
	VenueView.light(world, sun, venue_view.look()["time"], venue_view.look()["weather"])
	# In the evening the officials signal with light wands, not flags.
	for official: Flagman in [flagman, end_flagman]:
		official.use_lamp(venue_view.look()["time"] == "evening")
	venue_view.build(dimensions)
	# The chequered flag at the full-pull line; an event's pull sets the
	# flags again (_start_event_pull).
	venue_view.show_flags(false, float(dimensions["full_pull_line_m"]))
	# A new pull on a prepared track: the last pull's marks are gone.
	track_marks.build(dimensions)
	replay.clear()
	# The tractor moves its weights to the tuning on every pull; the rest of
	# it, and the sled, are built once.
	tractor_view.look = class_look(dimensions)
	tractor_view.build(dimensions)
	if sled_view.get_child_count() == 0:
		sled_view.build(dimensions)
	sled_view.set_soil(dimensions)
	# The box as the operator has set it for this pull, and the transport
	# wheels as the turn starts.
	sled_view.show_box_mass(dimensions["box_mass_kg"])
	sled_view.start_run(run.get_snapshot())
	hud.build(dimensions)
	engine_sound.configure(dimensions, _class_base_look(dimensions).sound)
	crowd_sound.configure(str(venue_view.look()["size"]))
	crowd_sound.reset()
	haptics.configure(dimensions)
	cameras.cab = tractor_view.cab_camera()
	cameras.reset_framing()
	_build_turn(dimensions)
	controls.gear_count = dimensions["gear_count"]
	controls.has_reverse = dimensions.get("has_reverse", false)
	controls.set_layout(run.get_layout() == "pro")
	controls.set_steering(tilt)
	controls.set_clutch_range(dimensions["clutch_full_grip_pedal"],
			dimensions["clutch_bite_pedal"])
	controls.reset()
	_time_s = 0.0
	_choosing = false
	_choice_made = false
	_moved_back = false
	_hooked_on = false
	_towed = false
	restart_screen.visible = false
	_show(0.0)
	warm_up.begin(self, venue_view.track_end())
	_framing = Vector3.ZERO
	_driving_back = false
	cameras.follow(tractor_view.global_position, 0.0, false,
			float(_snapshot.get("tractor_heading_rad", 0.0)))
	return true


# The look of the class being pulled: the career's class in an event, as
# the player bought and painted it at the dealer, the rivals in the
# dealer's other models; by the tractor's protection on a scripted run.
func class_look(dimensions: Dictionary) -> TractorLook:
	var base := _class_base_look(dimensions)
	if autoplay:
		if not autoplay_model.is_empty():
			base.style_id = autoplay_model
		return base
	var dealer := event.get_dealer()
	var look := DealerScreen.look_for(base, dealer, int(dealer.get("model", -1)),
			int(dealer.get("paint", 0)))
	for model: Dictionary in dealer.get("models", []):
		look.rival_styles.append(String(model["style"]))
	return look


# The class's own look, before the dealer's model and paint.
func _class_base_look(dimensions: Dictionary) -> TractorLook:
	var class_label := autoplay_class if autoplay else str(event.get_career().get("class_name", ""))
	return TractorLook.for_class(class_label, str(dimensions.get("protection", "cab")))


# The tractor stops against what the venue draws beside the track and, in
# a whole turn, the rivals in their bays.
func _place_solids(lane_m: float, turn: bool) -> void:
	var rivals: Array[Vector3] = []
	if turn:
		for bay in venue_view.rival_bays():
			rivals.append(Vector3(bay.x, -(lane_m / 2.0 + bay.y), bay.z))
	var error := run.set_solids(venue_view.solids(), rivals)
	if not error.is_empty():
		push_error("cannot place the solids: " + error)
	error = run.set_pile(venue_view.pile())
	if not error.is_empty():
		push_error("cannot place the pile: " + error)


# The parking, its rivals and the official, for a whole turn.
func _build_turn(dimensions: Dictionary) -> void:
	var lane_m: float = dimensions["lane_width_m"]
	var turn: bool = run.get_snapshot().get("stage", "pulling") != "pulling"
	_whole_turn = turn
	if turn:
		# Built with the scene, not as it is called: a broken engine is
		# fetched in every class.
		pickup_view.build()
	_place_solids(lane_m, turn)
	_chain_m = dimensions["chain_length_m"]
	var bays := venue_view.bays()
	# Built for the first whole turn only: a pull from the line has none.
	# The rivals in the class's trim, each in their own paint: built again
	# for another class.
	if parked.is_empty() and turn:
		for i in VenueView.RIVAL_BAYS:
			var rival := TractorView.new()
			add_child(rival)
			parked.append(rival)
	for i in parked.size():
		parked[i].look = tractor_view.look.rival(i)
		parked[i].build(dimensions)
		parked[i].join_parts(dimensions)
	for i in parked.size():
		var bay := bays[i + 1]
		parked[i].position = TrackSpace.point(bay.x, -(lane_m / 2.0 + bay.y), 0.0)
		parked[i].rotation.y = bay.z
		parked[i].visible = turn
	_start_y_m = 0.0
	flagman.stand(TrackSpace.point(FLAGMAN_X_M, lane_m / 2.0 - FLAGMAN_IN_M, 0.0),
			TrackSpace.point(0.0, 0.0, 0.0))
	_full_pull_m = dimensions["full_pull_line_m"]
	_lane_m = lane_m
	_left_m = lane_m / 2.0 - FLAGMAN_IN_M
	_end_flagman_m = minf(END_FLAGMAN_FROM_M, _full_pull_m)
	_hook_start = _track_point(sled_view.hook_position())
	_hook_man_at = hook_man_home(_hook_start, _lane_m)
	_unhooker_at = unhooker_home(_full_pull_m, _lane_m)
	hud.set_parking(Vector2(bays[0].x, -(lane_m / 2.0 + bays[0].y)) if turn else Vector2.INF)


func _set_screen(next: Screen) -> void:
	if next != Screen.START:
		ads.leave_start()
	screen = next
	menu_backdrop.visible = screen in MENU_BACKDROP_SCREENS
	get_viewport().disable_3d = menu_backdrop.visible
	start_screen.visible = screen == Screen.START
	settings_screen.visible = screen == Screen.SETTINGS
	haptics_screen.visible = screen == Screen.HAPTICS
	licences_screen.visible = screen == Screen.LICENCES
	shop_screen.visible = screen == Screen.SHOP
	account_screen.visible = screen == Screen.ACCOUNT
	career_choice_screen.visible = screen == Screen.CAREER_CHOICE
	garage_screen.visible = screen == Screen.GARAGE
	dealer_screen.visible = screen == Screen.DEALER
	career_screen.visible = screen == Screen.CAREER
	setup_screen.visible = screen == Screen.SETUP
	board.visible = screen in [Screen.EVENT, Screen.EVENT_END, Screen.SEASON]
	result_screen.visible = screen == Screen.RESULT
	log_screen.visible = screen == Screen.LOG
	standings_board.visible = screen == Screen.STANDINGS
	replay_overlay.visible = screen == Screen.REPLAY
	restart_screen.visible = false
	guide_card.show_step({}, {}, Rect2())
	_choosing = false
	exit_screen.visible = false
	quit_button.visible = can_quit and not autoplay and screen in QUIT_SCREENS
	_paused = false
	controls.visible = screen == Screen.PULLING
	# Not beside the result's panel at the left, with the tow in view.
	hud.visible = screen == Screen.PULLING \
			or (screen in [Screen.RESULT, Screen.STANDINGS] and not _towed)
	# Again only for practice: an event's pull counts. Exit for every pull
	# the player drives.
	controls.restart_button.visible = practice
	controls.exit_button.visible = not autoplay
	start_screen.release_buttons()
	settings_screen.release_buttons()
	haptics_screen.release_buttons()
	licences_screen.release_buttons()
	shop_screen.release_buttons()
	account_screen.release_buttons()
	career_choice_screen.release_buttons()
	garage_screen.release_buttons()
	career_screen.release_buttons()
	dealer_screen.release_buttons()
	setup_screen.release_buttons()
	setup_screen.release_sliders()
	board.release_buttons()
	result_screen.release_buttons()
	log_screen.release_buttons()
	standings_board.release_buttons()
	restart_screen.release_buttons()
	exit_screen.release_buttons()
	quit_button.release()
	replay_overlay.release_buttons()
	controls.reset_fingers()
	_ended_s = 0.0
	_shown_log = -1
	_shown_turn = ""
	match screen:
		Screen.EVENT:
			_show_event()
		Screen.EVENT_END:
			_show_event_end()
		Screen.SEASON:
			_show_season()


func _process(delta: float) -> void:
	controls.tilt_steering.update(delta)
	if screen == Screen.PULLING and not _stands_still():
		_time_s += delta
		_read_controls()
		# The run alone turns the frame's time into its 1 ms steps.
		run.advance(int(delta * NS_PER_S))
		_offer_restart()
		# Over once the pull has ended at the line, or the tractor is back
		# in its bay after a whole turn, or the pickup fetches it.
		if (run.is_over() or _snapshot.get("stage", "") in TOW_STAGES) and not autoplay:
			_ended_s += delta
			if _ended_s >= RESULT_DELAY_S:
				_show_result()
	elif _tow_goes_on():
		run.advance(int(delta * NS_PER_S))
	elif screen in [Screen.START, Screen.SETTINGS, Screen.HAPTICS,
			Screen.GARAGE, Screen.EVENT, Screen.SETUP]:
		# The rivals get on with their work (their gears first) while the
		# player reads the start screen too.
		_advance_rivals()
		_save_event_turn()
		if screen == Screen.EVENT:
			_show_event()
		elif screen == Screen.SETTINGS:
			settings_screen.set_tilt_available(controls.tilt_steering.available())
	_show(delta)
	_show_guide(delta)
	if venue_view.life() != null:
		# The people about stand still with the run (the exit menu, the
		# restart choice).
		venue_view.life().set_process(not (screen == Screen.PULLING and _stands_still()))
	if screen == Screen.PULLING and not _stands_still():
		replay.record(_snapshot, delta)
	# The engine is heard on the track during the turn and the replay, not
	# behind the result or the menus: it fades out as the result comes up.
	# A towed tractor's idles on behind it, to cool down.
	engine_sound.show_snapshot(_snapshot if screen in [Screen.PULLING, Screen.REPLAY]
			or _tow_goes_on() else {})
	# The crowd likewise, as excited as the stands look.
	crowd_sound.show_heard(inverse_lerp(VenueView.CALM, 1.0, venue_view.excitement()),
			screen in [Screen.PULLING, Screen.REPLAY])
	if screen == Screen.REPLAY:
		_show_replay_shot()
		return
	# The phone vibrates in the pull only (the driver's hands on it).
	# Not while the restart choice or the exit menu is up: the run stands
	# still then.
	if screen == Screen.PULLING and not autoplay and not _stands_still():
		haptics.pro = controls.pro
		haptics.update(_snapshot, controls.gear, delta)
		# The result once the pull is over (the stage past the pull).
		if haptics.wants_result() and not _snapshot.get("stage", "pulling") in PULL_STAGES:
			haptics.show_result(run.get_result())
	cameras.show_hitch(framing_hitch(_snapshot, _chain_m),
			float(_snapshot.get("hitch_to_hook_m", 0.0)),
			float(_snapshot.get("sled_heading_rad", 0.0)))
	cameras.show_tow(_towed and screen in TOW_SCREENS)
	if _towed:
		var middle := (tractor_view.global_position + pickup_view.tractor.global_position) / 2.0
		cameras.follow_tow(middle, delta)
	cameras.set_reversing(int(_snapshot.get("gear", 0)) < 0)
	cameras.follow(_camera_target(delta), delta, true, _follow_heading())


# What the cameras follow: the tractor, or while the hitch meets the hook
# (framing_hitch()), the middle between them, so both are in view. The
# cameras turn from one to the other over a moment, not in one frame: the
# offset from the tractor is eased, so the tractor itself is not lagged.
func _camera_target(delta: float) -> Vector3:
	var wanted := Vector3.ZERO
	if framing_hitch(_snapshot, _chain_m):
		var middle := (tractor_view.hitch_position() + sled_view.hook_position()) / 2.0
		wanted = middle - tractor_view.global_position
	_framing = _framing.lerp(wanted, 1.0 - exp(-FRAMING_RATE_PER_S * delta))
	# Up with the tractor where it drives over a heap.
	var raised := Vector3.UP * float(_snapshot.get("rear_ground_m", 0.0))
	return tractor_view.global_position + raised + _framing


# The hitch meets the hook: backing up to the sled, the last metre before
# the chain (`chain_m` long) goes on, or after the pull backing off in
# reverse to release the chain.
static func framing_hitch(s: Dictionary, chain_m: float) -> bool:
	match s.get("stage", ""):
		"to_the_sled":
			# Backing up in R, in front of the hook on its line: not driving
			# forwards in front of it, nor past it beside the sled.
			return int(s["gear"]) < 0 \
					and float(s["hitch_to_hook_m"]) < chain_m + HITCH_SIDE_VIEW_M \
					and float(s["hitch_along_m"]) > 0.0 \
					and absf(float(s["hitch_across_m"])) < HITCH_ON_LINE_M
		"releasing":
			return int(s["gear"]) < 0
	return false


# The heading the following cameras look along: the tractor's, turned
# round while it drives backwards off the chain (backing up to the sled, or
# into its bay), so they look the way it goes.
func _follow_heading() -> float:
	_driving_back = driving_back(_snapshot, _driving_back)
	var heading := float(_snapshot.get("tractor_heading_rad", 0.0))
	return heading + PI if _driving_back else heading


# Whether the tractor drives backwards off the chain, from the snapshot and
# whether it did before: faster than DRIVING_BACK_M_S backwards it does,
# this fast forwards it does not, and between it keeps what it was; on the
# chain never.
static func driving_back(s: Dictionary, before: bool) -> bool:
	var speed := float(s.get("tractor_speed_m_s", 0.0))
	if s.get("chain_hooked", true) or speed > DRIVING_BACK_M_S:
		return false
	return before or speed < -DRIVING_BACK_M_S


# The rivals' work, a slice at a time until the frame's budget is spent.
func _advance_rivals() -> void:
	var begun := Time.get_ticks_usec()
	# advance() runs a whole slice unless the player is due or the event
	# is over.
	while event.advance(RIVALS_SLICE_STEPS) == RIVALS_SLICE_STEPS:
		if Time.get_ticks_usec() - begun >= RIVALS_BUDGET_US:
			return


# A pull that stopped short of the restart line: the run waits while the
# player chooses (not for a scripted driver or autoplay: their pull counts).
func _offer_restart() -> void:
	if _choice_made or not run.may_restart():
		return
	if autoplay or driver.is_valid():
		# Their pull counts. In a whole turn the chain stays on while the
		# restart is open: they decline it, so it comes off as they back off.
		if _whole_turn:
			run.decline_restart()
		return
	_choice_made = true
	_choosing = true
	var result := run.get_result()
	var ending: String = result.get("ending", "")
	# Out of bounds counts 0 m: where the tire touched the line says why it
	# may be pulled again.
	var at_m := float(result.get("out_of_bounds_at_m", 0.0)) if ending == "out_of_bounds" \
			else float(result.get("distance_m", 0.0))
	restart_screen.show_choice(String(ResultScreen.ENDINGS.get(ending, ending)), at_m,
			float(run.get_dimensions()["restart_before_m"]),
			0 if practice else int(event.get_event().get("move_back_places", 0)))
	restart_screen.visible = true
	controls.visible = false
	controls.reset_fingers()


# The graphics level (Graphics): the materials, edge smoothing, the 3D
# scene's resolution, the models' detail, the sun's shadows, the sky's
# clouds and the venue's reflections.
func _set_graphics(level: Graphics.Level) -> void:
	Graphics.apply(level, get_viewport(), sun)
	VenueView.light(world, sun, venue_view.look()["time"], venue_view.look()["weather"])
	venue_view.set_reflections(Graphics.reflections())
	venue_view.set_haze(Graphics.level >= Graphics.Level.MEDIUM)
	# Other shadows are other shaders.
	warm_up.begin(self, venue_view.track_end())


# The run stands still: the restart choice, the exit menu or a card of the
# guide is up.
func _stands_still() -> bool:
	return _choosing or _paused or loading_screen.visible or guide_card.shows_card()


# A tap on the guide's card, on its first button (`yes`) or its second:
# the answer to what the card offers, else "Got it" or "Skip guide".
func _answer_guide(yes: bool) -> void:
	var offer := guide.offer()
	if offer.is_empty() and not yes:
		guide.skip()
		return
	if offer == "tilt" and yes:
		_change_settings(pro, true, hud.guidance)
	elif offer == "pro" and yes:
		_change_settings(true, tilt, hud.guidance)
	guide.next()


# The guide's step for where the player is now, on its card.
func _show_guide(delta: float) -> void:
	if autoplay or not guide.on:
		guide_card.show_step({}, {}, Rect2())
		return
	var gear := _crew_gear
	var step := guide.step(_guide_screen(), _guide_flags(), delta)
	var target := _guide_target(String(step.get("target", "")))
	guide_card.hint_end_x = controls.gear_readout.get_global_rect().position.x
	guide_card.show_step(step, {"gear": gear,
			"gear_words": Texts.t(" (your crew says %d)") % gear if gear > 0 else "",
			"money": GarageScreen.euros(int(_garage.get("money_eur", 0))),
			"power": roundi(float(_garage.get("power_hp", 0.0))),
			"sponsor": GarageScreen.euros(event.get_sponsor_money())}, target)


# The screen by its name in Guide.STEPS; "" where the guide has nothing to
# say. A part's screen in the garage is "part_" and the part's name.
func _guide_screen() -> String:
	if _paused:
		return ""
	if _choosing:
		return "restart"
	if screen == Screen.GARAGE:
		var part := garage_screen.part_shown()
		if not part.is_empty():
			return "part_" + part
		return "garage" if garage_screen.view == GarageScreen.View.WORKSHOP else ""
	if screen == Screen.SETUP and not setup_screen.page().is_empty():
		return "setup_engine" if setup_screen.page() == "engine" else ""
	return {Screen.DEALER: "dealer", Screen.START: "start", Screen.EVENT: "event",
			Screen.SETUP: "setup", Screen.PULLING: "pulling", Screen.RESULT: "result",
			Screen.EVENT_END: "event_end", Screen.SEASON: "season"}.get(screen, "")


# What holds now, by the names Guide.STEPS asks for. On the event's board
# the flag is whose turn it is, as TractorPullEvent.get_event()'s "turn" has
# it (rivals, player_pull, player_decision, finished, failed); in the turn
# the run's stage (Hud.turn_text()'s), with what is named below.
func _guide_flags() -> Dictionary:
	var career := event.get_career()
	var first_class := int(career.get("rung", -1)) == 0
	var events := int(event.get_season().get("scored", 0))
	var later := int(career.get("seasons", 0)) > 0
	var flags := {"first_class": first_class,
			"after_first_event": first_class and (later or events >= 1),
			"after_second_event": first_class and (later or events >= 2),
			"before_third_event": first_class and not later and events == 2}
	guide.add_lesson_flags(flags)
	match screen:
		Screen.DEALER:
			flags["buying"] = dealer_screen.mode == DealerScreen.Mode.BUY
		Screen.START:
			flags["event_ready"] = start_screen.event_button.visible
			_add_garage_flags(flags)
		Screen.GARAGE:
			_add_garage_flags(flags)
		Screen.SEASON:
			flags["sponsored"] = event.get_sponsor_money() > 0
		Screen.EVENT:
			flags[event.get_turn()] = true
			flags["easy_set"] = not pro
			flags["can_tilt"] = not tilt and controls.tilt_steering.available()
		Screen.SETUP:
			flags["pressure"] = setup_screen.pressure_slider.visible
			flags["crew_gear"] = _crew_gear > 0
		Screen.RESULT:
			flags["event_pull"] = not practice
			flags["can_log"] = result_screen.log_button.visible and event.get_garage().get(
					"data_logger", false)
		Screen.PULLING:
			var s := _snapshot
			if s.is_empty():
				return flags
			var sled_m := float(s["pulled_m"])
			flags[String(s.get("stage", "pulling"))] = true
			var speed := float(s["tractor_speed_m_s"])
			flags["standing"] = absf(speed) < Hud.STOPPED_M_S
			flags["rolling_on"] = speed >= Hud.STOPPED_M_S and int(s["gear"]) >= 0
			flags["easy"] = not controls.pro
			flags["pro"] = controls.pro
			flags["clutch_pressed"] = float(s["clutch_pedal"]) > GUIDE_CLUTCH_PRESSED
			flags["tilt"] = controls.tilt
			flags["slider"] = not controls.tilt
			flags["gas_not_open"] = float(s["throttle"]) < GUIDE_GAS_OPEN
			flags["past_10_m"] = sled_m > 10.0
			flags["past_40_m"] = sled_m > 40.0
			flags["bogging"] = hud.rev_share() < GUIDE_BOGGING
			flags["on_the_bar"] = hud.front_state() == Hud.Front.BAR
			flags["ahead_of_the_hook"] = float(s.get("hitch_along_m", 0.0)) > 0.0 \
					and absf(float(s.get("hitch_across_m", INF))) < HITCH_ON_LINE_M
	return flags


# The garage's flags: which parts it has ("has_" and the part's name), and
# whether the pump's first stage is there to buy, or bought.
func _add_garage_flags(flags: Dictionary) -> void:
	for line: Dictionary in _garage.get("upgrades", []):
		flags["has_" + String(line.get("part", ""))] = true
	flags["engine_wears"] = GarageScreen.shows_engine(_garage.get("engine", {}))
	var pump := GarageScreen.upgrade_line(_garage, "engine_torque")
	if pump.is_empty():
		return
	flags["pump_built"] = int(pump["level"]) > 0
	flags["pump_waits"] = int(pump["level"]) == 0 and _garage.get("can_buy", false) \
			and int(pump["next_cost_eur"]) <= int(_garage.get("money_eur", 0))


# Where the control a step is about (Guide.STEPS's "target") is on the
# screen; an empty rect for none.
func _guide_target(target: String) -> Rect2:
	var about: Array[Control] = []
	if target.begins_with("pin_"):
		var pin := garage_screen.pin_for(target.trim_prefix("pin_"))
		return pin.get_global_rect() if pin != null else Rect2()
	match target:
		"start_garage":
			about = [start_screen.garage_button]
		"garage_dyno":
			about = [garage_screen.chart_panel]
		"garage_buy":
			about = [garage_screen.buy_button]
		"garage_back":
			about = [garage_screen.back_button]
		"dealer_models":
			about.assign(dealer_screen.model_buttons + dealer_screen.swatches)
		"dealer_buy":
			about = [dealer_screen.action_button]
		"start_event":
			about = [start_screen.event_button]
		"board_first":
			about = [board.first_button]
			if board.second_button.visible:
				about.append(board.second_button)
		"setup_track":
			about = [setup_screen.track_card]
		"setup_pressure":
			about = [setup_screen.pressure_slider.get_parent() as Control]
		"setup_ballast":
			about = [setup_screen.ballast_slider.get_parent() as Control]
		"setup_hitch":
			about = [setup_screen.hitch_slider.get_parent() as Control]
		"setup_engine":
			about = [setup_screen.engine_button]
		"setup_fuel_curve":
			about = [setup_screen.fuel_curve_slider.get_parent() as Control]
		"setup_wastegate":
			about = [setup_screen.wastegate_slider.get_parent() as Control]
		"setup_water":
			about = [setup_screen.water_slider.get_parent() as Control]
		"setup_map":
			about = [setup_screen.map_slider.get_parent() as Control]
		"garage_maintenance":
			about = [garage_screen.maintenance_button]
		"result_log":
			about = [result_screen.log_button]
		"setup_tip":
			about = [setup_screen.tip_box]
		"setup_pull":
			about = [setup_screen.pull_button]
		"steering":
			about = [controls.steering_slider]
		"gears":
			about = [controls.gear_up, controls.gear_down, controls.gear_readout]
		"gas":
			about = [controls.throttle_slider]
		"clutch":
			about = [controls.clutch_slider]
		"brake_left":
			about = [controls.brake_left_slider]
		"restart_row":
			about = [restart_screen.restart_button, restart_screen.finish_button]
		"result_continue":
			about = [result_screen.continue_button]
	if about.is_empty():
		return Rect2()
	var rect := about[0].get_global_rect()
	for control in about:
		rect = rect.merge(control.get_global_rect())
	return rect


func _show_settings() -> void:
	settings_screen.show_settings(pro, tilt, controls.tilt_steering.available(),
			hud.guidance, event.get_career().get("rungs", PackedStringArray()),
			engine_sound.enabled, hud.debug, Graphics.level, hud.show_fps, guide.on,
			language, Graphics.frame_rate)
	_show_privacy_choice()
	_set_screen(Screen.SETTINGS)


# The shop, with what Google Play says now.
func _show_shop() -> void:
	purchases.message = ""
	purchases.refresh()
	shop_screen.code_field.clear()
	shop_screen.show_shop(purchases)
	_set_screen(Screen.SHOP)


# The phone's back button or gesture, and the game leaving the screen (Godot would quit the game on it:
# quit_on_go_back is off in project.godot).
func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_GO_BACK_REQUEST and not go_back():
		_to_background()
	# Android may end a game in the background without a word.
	if what == NOTIFICATION_APPLICATION_PAUSED and is_node_ready() and _event_ready:
		_save_season()
	# A voucher redeemed in Google Play meanwhile, or a payment come through.
	if what == NOTIFICATION_APPLICATION_RESUMED and is_node_ready():
		purchases.refresh()


# One step back, as the player would tap it: what the screen's "‹ Back" does,
# and in a pull the exit menu up or down again. False if there is no way
# back from here (the start screen, the event's boards, a choice to make).
# A guide's card does not change it: the screen under one keeps working.
func go_back() -> bool:
	if loading_screen.visible:
		return true
	if screen == Screen.PULLING:
		if autoplay or _choosing:
			return false
		# From "Leave the event?" to the menu, from the menu to the pull.
		if _paused and not exit_screen.confirming:
			_close_exit()
		else:
			_open_exit()
		return true
	if screen == Screen.STANDINGS:
		standings_board.first_tapped.emit()
		return true
	if screen == Screen.RESULT:
		var on := result_screen.menu_button if practice else result_screen.continue_button
		on.tapped.emit()
		return true
	# In the tree's order: the last is on top (the track over the pit board),
	# as every screen is on the one CanvasLayer.
	var ways_back := get_tree().get_nodes_in_group(BackButton.GROUP).filter(
			func(button: BackButton) -> bool:
				return button.is_visible_in_tree() and not button.disabled)
	if ways_back.is_empty():
		return false
	(ways_back.back() as BackButton).tapped.emit()
	return true


# The game leaves the screen but stays as it is, as Android's own back does
# from an app's first screen. Nothing to do elsewhere: only Android asks.
func _to_background() -> void:
	if Engine.has_singleton("AndroidRuntime"): # not a text
		var android: Object = Engine.get_singleton("AndroidRuntime") # not a text
		android.call("getActivity").call("moveTaskToBack", true) # not a text


# The game ended by the player, saved first: the next launch goes on here.
func _quit() -> void:
	if _event_ready:
		_save_season()
	end_game.call()


# The exit menu over the pull; the run stands still. At an event Exit asks
# first, saying what leaving makes of the player (ExitScreen).
func _open_exit() -> void:
	if autoplay or screen != Screen.PULLING or _choosing:
		return
	_paused = true
	exit_screen.show_menu("" if practice else event.get_withdrawal(run, _hooked_on, _moved_back))
	exit_screen.visible = true
	controls.visible = false
	controls.reset_fingers()


func _close_exit() -> void:
	_paused = false
	exit_screen.visible = false
	exit_screen.release_buttons()
	controls.visible = screen == Screen.PULLING
	# A guide's card comes back at once, or the run would move on for a frame.
	_show_guide(0.0)


# Exit: practice back to the start screen; an event's pull leaves the
# event by TractorPullEvent.withdraw (a DNS, a DNF, or behind those still
# in the pull-off; a pull that has ended counts first, unless the player
# chose to move back from it), and the board shows the rivals pulling it to
# its end.
func _leave() -> void:
	_close_exit()
	if practice:
		show_start()
		return
	event.withdraw(run, _hooked_on, _moved_back)
	_save_season()
	_set_screen(Screen.EVENT)


func _end_choice() -> void:
	_choosing = false
	restart_screen.visible = false
	restart_screen.release_buttons()
	controls.visible = screen == Screen.PULLING


# The result, its log or the standings are up, and the pickup is still
# fetching or towing the tractor: the run goes on.
func _tow_goes_on() -> bool:
	return screen in TOW_SCREENS and _towed and not run.is_over()


# The event so far, this pull in it (the result's "Standings"), in short:
# each puller's last pull.
func _show_standings() -> void:
	var standings := event.get_standings()
	standings_board.set_title("Standings so far")
	standings_board.set_rows(EventTexts.short_standing_rows(standings),
			EventTexts.player_rows(standings), false)
	# A test pull is in them once it is kept.
	standings_board.set_status("" if not _player_line(standings).is_empty()
			else "Your pull is not in the standings yet.")
	standings_board.set_buttons("Back")
	standings_board.place(STANDINGS_SIZE, _towed)
	_set_screen(Screen.STANDINGS)


func _show_result() -> void:
	var entry := {}
	if not practice and _moved_back:
		entry = event.move_back()
	if not practice and entry.is_empty():
		# Towed back, the turn still goes on: the pull's result and its wear
		# are settled since the pull ended.
		entry = event.record_pull(run)
	if not practice:
		_save_season()
	_keep_pull_log()
	_towed = _snapshot.get("stage", "") in TOW_STAGES
	result_screen.show_result(_title, run.get_result(), entry, replay.has_pull(),
			has_data_logger(), _towed)
	# The standings again, now with this pull in them.
	_show_screen_standings()
	_set_screen(Screen.RESULT)


# The big screen's standings: the day's event so far (none outside an
# event).
func _show_screen_standings() -> void:
	_screen_standings = true
	venue_view.show_screen_standings(EventTexts.standing_rows(event.get_standings()))


# The event's board: the pulls so far, and what is up next.
func _show_event() -> void:
	var info := event.get_event()
	var turn: String = info.get("turn", "")
	var size := event.get_log_size()
	if size == _shown_log and turn == _shown_turn:
		return
	_shown_log = size
	_shown_turn = turn
	board.set_title(Texts.t("%s  ·  event %d of %d") % [_event_name(),
			int(info.get("index", 0)) + 1, info.get("count", 0)])
	var rows: Array[PackedStringArray] = []
	var mine := PackedInt32Array()
	var log := event.get_log(0)
	for entry: Dictionary in log:
		if int(entry.get("puller", entry.get("deciding", -1))) == 0:
			mine.append(rows.size())
		rows.append(EventTexts.log_row(entry))
	board.set_rows(rows, mine, true,
			EventTexts.leading_rows(log, int(info.get("pull_off_places", 0))))
	match turn:
		"rivals":
			board.set_status("The rivals choose their gears..." if size == 0
					else "The rivals pull...")
			board.set_buttons("")
		"player_pull":
			board.set_status(Texts.t("Your turn: %s") % EventTexts.pull_name(info.get("pull_kind", ""),
					info.get("pull_off_round", 0)).to_lower())
			board.set_buttons("Pull")
		"player_decision":
			board.set_status(("The sled has changed. Keep your test pull, or pull again? "
					+ "(Most would keep it.)") if event.get_suggested_keep()
					else ("The sled has changed. Keep your test pull, or pull again? "
					+ "(Most would pull again.)"))
			board.set_buttons("Keep", "Pull again")
		"finished":
			board.set_status("The event is over.")
			board.set_buttons("Results")
		_:
			board.set_status("The event cannot go on.")
			board.set_buttons("Menu")


func _show_event_end() -> void:
	var info := event.get_event()
	board.set_title(Texts.t("%s  ·  results") % _event_name())
	var standings := event.get_standings()
	var place := _player_place(standings)
	board.set_rows(EventTexts.standing_rows(standings), EventTexts.player_rows(standings), false)
	var prize := event.get_event_prize()
	var line := _player_line(standings)
	if line.get("did_not_start", false):
		board.set_status("You left before hooking on: a DNS, and no points.")
	else:
		var placed := Texts.t("You placed %d of %d") % [place, info.get("pullers", 0)]
		if line.get("withdrawn", false):
			placed += " (DNF)"
		if prize > 0:
			placed += Texts.t(" and won %s") % GarageScreen.euros(prize)
		board.set_status(placed + ".")
	board.set_buttons("Season")
	# Again: there may have been no internet at the event's start.
	_prepare_ad()


func _show_season() -> void:
	event.score_event()
	_save_season()
	# Once an event, also when the board is come back to.
	if _event_ready and not autoplay:
		ads.count_event()
	_event_ready = false
	var season := event.get_season()
	var over: bool = season.get("over", false)
	board.set_title("The season is over  ·  standings" if over
			else Texts.t("The season after event %d of %d  ·  standings")
			% [season.get("scored", 0), season.get("events", 0)])
	var standings := event.get_season_standings()
	board.set_rows(EventTexts.season_rows(standings), EventTexts.player_rows(standings), false)
	var sponsor := event.get_sponsor_money()
	var status := "" if sponsor <= 0 else Texts.t("A sponsor gives you %s for your garage.") \
			% GarageScreen.euros(sponsor)
	var career := event.get_career()
	if over and not standings.is_empty():
		var champion: Dictionary = standings[0]
		status += Texts.t(" You are the champion!") if int(champion["puller"]) == 0 \
				else Texts.t(" %s is the champion.") % champion["name"]
		# The places that move up (the career's promotion_place) are more
		# than the champion's: say the player made one.
		var place := _player_place(standings)
		status += EventTexts.season_prize(event.get_season_prize(), place)
		if place > 1 and place <= int(career.get("promotion_place", 1)):
			status += Texts.t(" You finished %s: a place that moves you up.") \
					% Texts.ordinal(place)
	var next: String = career.get("next_class", "") if career.get("next_is_new_class", false) \
			else career.get("next_level", "")
	next = Texts.t(next)
	var to_go: int = int(career.get("min_seasons", 0)) - int(career.get("seasons", 0))
	if over and not career.get("can_move_up", false) and career.get("title", false) \
			and not next.is_empty() and to_go > 0:
		# A title before the level's last required season: the level above
		# opens after it.
		status += Texts.t(" %s opens after another season here.") % next if to_go == 1 \
				else Texts.t(" %s opens after %d more seasons here.") % [next, to_go]
		board.set_buttons("New season")
	elif over and career.get("can_move_up", false):
		if career["next_is_new_class"]:
			status += Texts.t(" The %s class is open to you.") % next
		else:
			status += Texts.t(" %s is open to you.") % next
		board.set_buttons(Texts.t("Up to %s") % next,
				Texts.t("Stay in %s") % Texts.t(career["level_name"]))
	else:
		board.set_buttons("New season" if over else "Next event")
	board.set_status(status.strip_edges())


# The player's place in standings (event or season), 0 if not in them.
static func _player_place(standings: Array) -> int:
	return int(_player_line(standings).get("place", 0))


# The player's line in standings (event or season), {} if not in them.
static func _player_line(standings: Array) -> Dictionary:
	for line: Dictionary in standings:
		if int(line["puller"]) == 0:
			return line
	return {}


func _on_board_first() -> void:
	match screen:
		Screen.EVENT:
			match event.get_event().get("turn", ""):
				"player_pull":
					_show_setup(false)
				"player_decision":
					event.decide(true)
					_save_season()
				"finished":
					_set_screen(Screen.EVENT_END)
				"failed":
					_new_season()
		Screen.EVENT_END:
			_set_screen(Screen.SEASON)
		Screen.SEASON:
			var first_class := _in_first_class()
			if not event.get_season().get("over", false):
				show_start()
			elif event.get_career().get("can_move_up", false):
				_choose_season(int(event.get_career().get("rung", 0)) + 1)
			else:
				_choose_season()
			_show_ad(first_class)


func _on_board_second() -> void:
	if screen == Screen.EVENT and event.get_event().get("turn", "") == "player_decision":
		event.decide(false)
		_save_season()
	elif screen == Screen.SEASON and event.get_season().get("over", false):
		# Staying to defend the title: the class above stays open.
		_choose_season(int(event.get_career().get("rung", 0)))
		_show_ad(_in_first_class())


func _read_controls() -> void:
	if driver.is_valid():
		var c: Array = driver.call(run.get_snapshot())
		run.set_controls(c[0], c[1], c[2], c[3], c[4], c[5])
		return
	if autoplay:
		var go := _time_s >= SELECT_GEAR_S
		# The easy layout's assist ignores the clutch.
		var clutch := 0.0 if _time_s >= DROP_CLUTCH_S else 1.0
		run.set_controls(1.0 if go else 0.0, clutch, autoplay_gear if go else 0, 0.0, 0.0, 0.0)
		return
	# The easy layout's run ignores the clutch and the brakes: its assist
	# works them. Off the pull (once the sled stands after it) the brake
	# pedals are latched together.
	controls.look_for_tilt(absf(float(run.get_snapshot()["tractor_speed_m_s"])) >= Hud.STOPPED_M_S)
	controls.latch_brakes(not run.get_snapshot().get("pull_rules", true))
	run.set_controls(controls.throttle(), controls.clutch(), controls.gear, controls.steering(),
			controls.brake_left(), controls.brake_right())


func _show(delta: float) -> void:
	var replaying := screen == Screen.REPLAY
	var s := replay.next_frame(delta) if replaying else run.get_snapshot()
	if replaying and s.is_empty():
		# The replay is over: back to the result, the run as it is.
		_end_replay()
		replaying = false
		s = run.get_snapshot()
	_snapshot = s
	if s.is_empty():
		return
	if not replaying and s.get("chain_hooked", true):
		_hooked_on = true
	tractor_view.show_snapshot(s, delta)
	sled_view.show_snapshot(s, delta)
	pickup_view.show_pickup(s.get("pickup", {}), delta)
	tractor_view.set_dirt_room(sled_view.face_position(), bool(s.get("chain_hooked", false)))
	# After the pull its distance stays on the boards while the sled drives
	# back, until the turn is over.
	var pulled_m: float = s["pulled_m"]
	if s.get("stage", "pulling") in AFTER_PULL_STAGES:
		pulled_m = float(run.get_result().get("distance_m", pulled_m))
	venue_view.show_distance(pulled_m)
	if replaying:
		_show_replay_frame(s, pulled_m, delta)
		return
	controls.lowest_gear = s["lowest_gear"]
	controls.show_gear(s["gear"])
	hud.hold_distance(pulled_m)
	# The big screen: the TV camera on the tractor while the pull is on,
	# the day's standings once it is over.
	if s.get("stage", "pulling") in AFTER_PULL_STAGES:
		if not _screen_standings:
			_show_screen_standings()
	else:
		_screen_standings = false
		venue_view.show_screen_live(tractor_view.global_position, delta,
				TrackEnd.caption(_puller_name, pulled_m))
	track_marks.show_snapshot(s)
	# The cameras shake with the work: the throttle, more as the tires slip.
	cameras.rumble = clampf(RUMBLE_PER_THROTTLE * float(s["throttle"])
			+ RUMBLE_PER_SLIP * absf(float(s["slip_ratio"])), 0.0, 1.0) \
			if bool(s["engine_running"]) else 0.0
	var hook := _show_chain(s)
	var stage: String = s.get("stage", "pulling")
	_show_officials(s, delta)
	hitch_marker.visible = stage == "to_the_sled"
	if hitch_marker.visible:
		var forward := TrackSpace.point(cos(float(s["sled_heading_rad"])),
				sin(float(s["sled_heading_rad"])), 0.0)
		hitch_marker.position = Vector3(hook.x, 0.01, hook.z) + forward * _chain_m * MARKER_SHARE
		hitch_marker.rotation.y = float(s["sled_heading_rad"])
	hud.show_snapshot(s, _title, controls.pro)
	# Why the pull ended, read once as it ends (and cleared for a new run).
	var over := stage in AFTER_PULL_STAGES
	if over != _ended_shown:
		_ended_shown = over
		var result := run.get_result() if over else {}
		var full_pull := ResultScreen.ending_name(result) == "full_pull"
		hud.show_ending(ResultScreen.ending_text(result), full_pull)
		if full_pull:
			venue_view.celebrate()
		if over:
			crowd_sound.pull_ended(full_pull, crowd_share(result, _full_pull_m))
		else:
			crowd_sound.reset()


# How far a pull got for the crowd's applause, a share of the full pull: 0
# if it was put out (off the lane, the engine broken) [share].
static func crowd_share(result: Dictionary, full_pull_m: float) -> float:
	if ResultScreen.ending_name(result) in ResultScreen.PUT_OUT or full_pull_m <= 0.0:
		return 0.0
	return float(result.get("distance_m", 0.0)) / full_pull_m


# The officials' signal from the run's stage: "green" while the pull is
# on and good, "red" while the tractor must wait (taking up the slack,
# standing ready for the flag) or stop (the pull is over: until the chain is off), "off" otherwise.
# `turn` says the run is the whole turn; at the line it ends with the pull.
static func signal_for(s: Dictionary, turn: bool) -> String:
	match s.get("stage", "pulling"):
		"pulling":
			return "green"
		"taking_up_slack", "waiting_for_the_flag", "releasing":
			return "red"
		"parked":
			return "off" if turn else "red"
	return "off"


# Both officials, the gantry's light and the HUD's, from the snapshot.
func _show_officials(s: Dictionary, delta: float) -> void:
	var stage: String = s.get("stage", "pulling")
	# The start's official keeps the same room to the tractor's line: a
	# step aside for a sled started left of the middle, a step in for one
	# started right of it. The sled's place is the start until the pull.
	if stage in ["to_the_sled", "taking_up_slack", "waiting_for_the_flag"]:
		var start_y_m := float(s.get("sled_y_m", 0.0))
		if start_y_m != _start_y_m:
			_start_y_m = start_y_m
			flagman.stand(TrackSpace.point(FLAGMAN_X_M, _left_m + _start_y_m, 0.0),
					TrackSpace.point(0.0, _start_y_m, 0.0))
	var shown := signal_for(s, _whole_turn)
	var stop := shown == "red" and stage not in ["taking_up_slack", "waiting_for_the_flag"]
	# The start official: the red flag low, raised while the tractor stands
	# ready, green waved for the pull, red waved to stop.
	var raise := 0.0
	match stage:
		"waiting_for_the_flag":
			raise = float(s.get("flag_progress", 0.0))
		"pulling":
			raise = 1.0
	if stop:
		raise = 1.0
	flagman.show_signal(shown == "green", raise, stage == "pulling" or stop, delta, shown != "off")
	# The official down the track walks ahead of the tractor from 80 m,
	# the green flag up while the pull is good, and stops it.
	_end_flagman_m = end_flagman_at(s, _end_flagman_m, minf(END_FLAGMAN_FROM_M, _full_pull_m),
			_lane_m, delta)
	end_flagman.stand(TrackSpace.point(_end_flagman_m, _left_m, 0.0),
			TrackSpace.point(float(s["tractor_x_m"]), 0.0, 0.0))
	end_flagman.show_signal(shown == "green", 1.0 if shown != "off" else 0.0, stop, delta,
			shown != "off")
	_show_helpers(s, delta)
	venue_view.show_signal(shown)
	hud.show_signal(shown)


# The hook-man and the official who takes the chain off, each
# walked to where they should be now, facing the hook or the sled (on
# their way, where they go).
func _show_helpers(s: Dictionary, delta: float) -> void:
	var hook := _track_point(sled_view.hook_position())
	if str(s.get("stage", "")) == "to_the_sled":
		_hook_start = hook
	var to := hook_man_target(s, hook, hook_man_home(_hook_start, _lane_m))
	_hook_man_at = _hook_man_at.move_toward(to, HOOK_MAN_WALK_M_S * delta)
	_place_helper(hook_man, _hook_man_at, to, hook)
	to = unhooker_target(s, hook, unhooker_home(_full_pull_m, _lane_m))
	var pace := unhooker_pace_m_s(s, _unhooker_at.distance_to(to))
	_unhooker_at = _unhooker_at.move_toward(to, pace * delta)
	_place_helper(unhooker, _unhooker_at, to, hook)
	for helper: Flagman in [hook_man, unhooker]:
		helper.show_signal(false, 0.0, false, delta, false)


func _place_helper(helper: Flagman, at: Vector2, to: Vector2, hook: Vector2) -> void:
	var look := to if at.distance_to(to) > 0.05 else hook
	if look.is_equal_approx(at):
		look = at + Vector2(-1.0, 0.0)
	helper.stand(TrackSpace.point(at.x, at.y, 0.0), TrackSpace.point(look.x, look.y, 0.0))


# A point of the scene on the track: along it and across it [m].
static func _track_point(at: Vector3) -> Vector2:
	return Vector2(-at.z, -at.x)


# The hook-man's place between pulls: off the track beside the lane `lane_m`
# wide, a little behind the hook at the start [m].
static func hook_man_home(hook_start: Vector2, lane_m: float) -> Vector2:
	return Vector2(hook_start.x - HOOK_MAN_BEHIND_M, -(lane_m / 2.0 + OFF_TRACK_M))


# Where the hook-man goes: beside the hook while the tractor backs in and
# the chain goes on, to his place otherwise [m].
static func hook_man_target(s: Dictionary, hook: Vector2, home: Vector2) -> Vector2:
	if str(s.get("stage", "")) in ["to_the_sled", "taking_up_slack"]:
		return hook + Vector2(HOOK_MAN_AHEAD_M, -HOOK_MAN_ASIDE_M)
	return home


# How fast the unhooking official goes: at a run to the stopped sled's
# hook while far from it, walking otherwise (and back to his place) [m/s].
static func unhooker_pace_m_s(s: Dictionary, to_go_m: float) -> float:
	var to_the_hook := _chain_to_unhook(s)
	return UNHOOKER_RUN_M_S if to_the_hook and to_go_m > RUN_FROM_M else UNHOOKER_WALK_M_S


# The unhooking official's place: off the track beside the lane `lane_m`
# wide, at UNHOOKER_HOME_SHARE of the full-pull line [m].
static func unhooker_home(full_pull_m: float, lane_m: float) -> Vector2:
	return Vector2(full_pull_m * UNHOOKER_HOME_SHARE, -(lane_m / 2.0 + OFF_TRACK_M))


# Where the unhooking official goes: to the hook once the sled has stopped,
# until the chain is off (the tractor then backs away), his place beside
# the track otherwise, also while the sled is pulled [m].
static func unhooker_target(s: Dictionary, hook: Vector2, home: Vector2) -> Vector2:
	if _chain_to_unhook(s):
		return hook + UNHOOKER_AT_HOOK_M
	return home


# The sled has stopped and the chain is still on.
static func _chain_to_unhook(s: Dictionary) -> bool:
	return str(s.get("stage", "")) == "releasing" and bool(s.get("chain_hooked", false))


# The chain from the hitch to the hook, or lying on the track in front of
# the hook once off the hitch; the hook's position.
func _show_chain(s: Dictionary) -> Vector3:
	var hook := sled_view.hook_position()
	if s.get("chain_hooked", true):
		chain_view.show_between(tractor_view.hitch_position(), hook, s["chain_tension_n"])
	else:
		var ahead := TrackSpace.point(cos(float(s["sled_heading_rad"])),
				sin(float(s["sled_heading_rad"])), 0.0)
		chain_view.show_between(Vector3(hook.x, 0.03, hook.z) + ahead * _chain_m * CHAIN_LYING_SHARE,
				hook, 0.0)
	return hook


# Where the official down the track stands [m], from where he stands now
# (`now_m`) and his place (`home_m`): ahead of the tractor through the pull,
# past the full-pull line too, until it has stopped (the pull over, the
# chain off); there until the sled is back at the start and the tractor
# has gone (out of the lane, or well away from him), then walking back to
# his place. Before a pull he is at his place, or on his way there.
static func end_flagman_at(s: Dictionary, now_m: float, home_m: float, lane_m: float,
		delta: float) -> float:
	var tractor_m := float(s.get("tractor_x_m", 0.0))
	var ahead_m := maxf(tractor_m + END_FLAGMAN_AHEAD_M, home_m)
	match str(s.get("stage", "pulling")):
		"pulling":
			# Ahead of the tractor; still walking back from a pull before
			# (never behind his place ahead of it), not jumping there.
			return maxf(ahead_m, move_toward(now_m, home_m, END_FLAGMAN_WALK_M_S * delta))
		"releasing":
			return maxf(now_m, ahead_m)
		"to_the_parking", "clearing_the_sled", "picked_up", "towed_back", "parked":
			var gone := absf(float(s.get("tractor_y_m", 0.0))) > lane_m / 2.0 \
					or absf(tractor_m - now_m) > END_FLAGMAN_CLEAR_M
			if not (bool(s.get("sled_back", false)) and gone):
				return now_m
	return move_toward(now_m, home_m, END_FLAGMAN_WALK_M_S * delta)


# The replay's frame `s`, `pulled_m` down the track: the sled, the chain,
# the big screen, the officials and the track's marks as they were.
func _show_replay_frame(s: Dictionary, pulled_m: float, delta: float) -> void:
	replay_overlay.show_distance(pulled_m)
	track_marks.show_snapshot(s)
	venue_view.show_screen_live(tractor_view.global_position, delta,
			TrackEnd.caption(_puller_name, pulled_m))
	_show_chain(s)
	_show_officials(s, delta)


# The replay's trackside camera, for the frame shown (PullReplay.shot()).
func _show_replay_shot() -> void:
	if _snapshot.is_empty():
		return
	var shot := PullReplay.shot(_snapshot, _full_pull_m, _lane_m, replay.stop_m())
	var from: Vector3 = shot["from"]
	var at: Vector3 = shot["at"]
	_replay_camera.fov = float(shot["fov"])
	_replay_camera.position = TrackSpace.point(from.x, from.y, from.z)
	_replay_camera.look_at(TrackSpace.point(at.x, at.y, at.z), Vector3.UP)


# The tractor has a data logger (its class's garage says so), or the
# settings' debug line is on: the result offers the pull's log.
func has_data_logger() -> bool:
	if hud.debug:
		return true
	return bool(event.get_garage().get("data_logger", false))


# The pull's data log (the result's "Log"), with the crew chief's reading.
func _show_log() -> void:
	var reading := TractorPullRun.read_log(_pull_log, log_reading_path)
	if not String(reading.get("error", "")).is_empty():
		push_error(reading["error"])
	log_screen.show_log(_title, _pull_log, _previous_pull_log, reading.get("marks", []),
			bool(event.get_season().get("crew_advice", true)))
	_set_screen(Screen.LOG)


# The pull's data log with the engine settings it was pulled on (for the
# crew chief), the last one on its track before it to lay under it, and,
# where the tractor has a data logger, this one kept as the track's last.
func _keep_pull_log() -> void:
	_pull_log = run.get_pull_log()
	var tuning := event.get_tuning()
	# The settings as shares of their ranges (the "fuel_curve", "water" and
	# "mixture" keys of the tuning only say whether the engine has them).
	_pull_log["fuel_curve"] = float(tuning.get("fuel_curve_share", 0.0))
	_pull_log["water"] = float(tuning.get("water_share", 0.0))
	_pull_log["mixture"] = float(tuning.get("mixture_share", 0.0))
	_pull_log["map"] = float(tuning.get("map_share", 0.0))
	var key := LogStore.key(String(event.get_career().get("class_name", "")), _track_info())
	_previous_pull_log = _logs_by_track.get(key, {})
	if _previous_pull_log.is_empty() and not logs_dir.is_empty():
		_previous_pull_log = LogStore.fetch(key, logs_dir)
	if not has_data_logger():
		return
	_logs_by_track[key] = _pull_log
	if not logs_dir.is_empty():
		LogStore.store(key, _pull_log, logs_dir)


# The track of the pull just pulled: the event's, or the practice's.
func _track_info() -> Dictionary:
	var path := _practice_track_path() if practice else ""
	return event.get_track_info(path) if not path.is_empty() \
			else event.get_event().get("track", {})


# The last pull saved for diagnosis (the log's "Save", RunSave): where it
# went, "" if nowhere.
func save_pull() -> String:
	var save := RunSave.build(run, pull_context(), _pull_log, _previous_pull_log)
	return RunSave.write(RunSave.to_json(save), RunSave.file_name())


# A problem reported from the settings, with the career as it is saved where
# a file can go with it, else without. Returns what to tell the player.
func report_problem() -> String:
	if _event_ready:
		_save_season()
	if not can_attach or not FileAccess.file_exists(save_path):
		return ProblemReport.describe(_report("", ""))
	var outcome := _report_with(FileAccess.get_file_as_string(save_path),
			ProblemReport.CAREER_FILE)
	if outcome == ProblemReport.Outcome.NO_FILE:
		# The player cannot get at the career to attach it: the maker is told.
		outcome = _report("", "", "Career not attached: the file could not go along") # not a text
	return ProblemReport.describe(outcome)


# A problem with the last pull reported, with the pull as "Save" writes it:
# attached, or where it cannot be, saved for the player to attach. Returns
# what to tell them.
func report_pull() -> String:
	var text := RunSave.to_json(RunSave.build(run, pull_context(), _pull_log, _previous_pull_log))
	var file := RunSave.file_name()
	if can_attach:
		var outcome := _report_with(text, file)
		if outcome != ProblemReport.Outcome.NO_FILE:
			return ProblemReport.describe(outcome)
	var where := RunSave.write(text, file)
	# Android's own setting is open now: the player reports it again after.
	if where != RunSave.PERMISSION_ASKED:
		# Whether a mail app opened or not, what the player is told has the
		# address and the file.
		_report("" if where.is_empty() else file, "")
	return ProblemReport.describe_saved(where, file)


# The message with `text` attached as the file `file`.
func _report_with(text: String, file: String) -> ProblemReport.Outcome:
	var path := ProblemReport.keep(text, file)
	return ProblemReport.Outcome.NO_FILE if path.is_empty() else _report(file, path)


# The message, with the file `file`: attached from `path`, or if that is ""
# for the player to attach. `note` is a line more for the maker.
func _report(file: String, path: String, note: String = "") -> ProblemReport.Outcome:
	var career := event.get_career()
	var details := PackedStringArray([
		"%s, %s" % [career.get("class_name", ""), career.get("level_name", "")], # not a text
		"%s controls, %s steering" % ["pro" if pro else "easy", "tilt" if tilt else "slider"], # not a text
		"%s graphics, %d frames a second at most, language %s" % [Graphics.NAMES[Graphics.level], # not a text
				Graphics.frame_rate, TranslationServer.get_locale()],
		controls.tilt_steering.describe(),
	])
	if not note.is_empty():
		details.append(note)
	return send_report.call(ProblemReport.subject(),
			ProblemReport.body(details, file, not path.is_empty()), path)


# What the game knows of where the last pull was pulled and how it is
# played, for a saved pull.
func pull_context() -> Dictionary:
	var career := event.get_career()
	return {
		"title": _title,
		"practice": practice,
		"practice_track": _practice_track_path() if practice else "",
		"autoplay": autoplay,
		"class_name": career.get("class_name", ""),
		"level_name": career.get("level_name", ""),
		"rung": career.get("rung", -1),
		"season": event.get_season(),
		"garage": event.get_garage(),
		"settings": {"pro": pro, "tilt": tilt, "debug": hud.debug},
		"layout": run.get_layout(),
	}


# The pull again from beside the track (the result's "Replay").
func _start_replay() -> void:
	replay.start()
	if not replay.playing():
		return
	_end_flagman_m = minf(END_FLAGMAN_FROM_M, _full_pull_m)
	_set_screen(Screen.REPLAY)
	_replay_camera.make_current()
	# The track as it was before the pull: its marks are laid as it plays.
	track_marks.build(run.get_dimensions())


# Back to the result: the run's cameras and the run as it stands.
func _end_replay() -> void:
	# Stopped early ("Back"): the rest of the pull's marks laid at once.
	for s: Dictionary in replay.frames_left():
		track_marks.show_snapshot(s)
	replay.stop()
	cameras.current_camera().make_current()
	_set_screen(Screen.RESULT)


func _add_world() -> void:
	add_child(world)
	# Lit for the day until the first pull's event says otherwise.
	VenueView.light(world, sun, "day")
	# Shadows only near the camera, where the tractor and the sled are, as
	# the graphics level has them.
	Graphics.apply(Graphics.level, get_viewport(), sun)
	add_child(sun)
