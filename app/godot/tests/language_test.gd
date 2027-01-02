# The game's languages: how one is picked, how the numbers are written, that
# the choice is kept; and the menus in Dutch (scripts/check_translations.py
# checks that no text is missing): on each screen every text fits its button,
# or stays on its card. With a directory after `--` it also saves a
# screenshot of each screen there (that needs a display, or Xvfb), or only
# of the screens named after the directory.
# Run: godot --headless --fixed-fps 60 --path app/godot --script res://tests/language_test.gd
extends SceneTree

const SETTINGS_PATH := "user://language_test_settings.cfg"
const DUTCH := "nl"
const SEED := 2026
# A button's text may be drawn this much smaller to fit.
const LEAST_SHARE := 0.75
# Two lines' boxes may overlap this much: their font leaves room above and
# below the letters [px].
const LINES_MAY_TOUCH := 8.0
const CARD_SLACK := 4.0
const TOP_RUNG := 12
# An engine with every setting, as TractorPullEvent.get_tuning() has it.
const EVERY_SETTING := {"fuel_curve": true, "fuel_curve_share": -1.0, "fuel_curve_tilt": 0.3,
		"wastegate": true, "wastegate_share": 0.5, "boost_cap_bar": 4.2, "full_boost_bar": 7.0,
		"min_boost_cap_bar": 3.0, "water": true, "water_g_s": 10.0, "own_water_g_s": 10.0,
		"max_water_g_s": 45.0, "map": true, "map_share": 0.5, "map_torque_gain": 0.1,
		"map_gain_share": 0.05, "break_chance": 0.4, "break_chance_soft": 0.001, "mixture": true,
		"fuel_per_air": 0.3, "own_fuel_per_air": 0.3, "leanest_fuel_per_air": 0.2}
# The longest of the events' names.
const LONG_NAME := "Rainy day, covered heavy clay"

var _failures := 0
var _pull: Node
var _shots := ""
var _only: PackedStringArray = []


func _initialize() -> void:
	# The phone's screen, also headless: its window is square there.
	root.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_shots = args[0]
		_only = args.slice(1)
		# Drawn only for the screenshots: a software renderer is slow.
		# (Needs --fixed-fps, and nothing here moves by itself.)
		RenderingServer.render_loop_enabled = false
	_play.call_deferred()


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _play() -> void:
	_check_picking()
	_check_words()
	await _check_setting()
	await _check_menus()
	print("language test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _check_picking() -> void:
	_expect(Texts.resolve(Texts.AUTO, DUTCH) == DUTCH, "a Dutch phone: Dutch")
	_expect(Texts.resolve(Texts.AUTO, "fr") == Texts.ENGLISH, "no French yet: English")
	_expect(Texts.resolve(Texts.ENGLISH, DUTCH) == Texts.ENGLISH, "English picked on a Dutch phone")
	_expect(Texts.resolve("xx", "fr") == Texts.ENGLISH, "an unknown language kept: the device's")
	var choice := Texts.AUTO
	var seen := PackedStringArray()
	for i in Texts.LANGUAGES.size() + 1:
		seen.append(choice)
		choice = Texts.next_choice(choice)
	_expect(choice == Texts.AUTO and seen == PackedStringArray([Texts.AUTO, Texts.ENGLISH, DUTCH]),
			"round every language: %s" % [seen])


func _check_words() -> void:
	Texts.apply(Texts.ENGLISH)
	_expect(Texts.number(12.5, 2) == "12.50" and Texts.ordinal(2) == "2nd"
			and GarageScreen.euros(1250) == "€ 1,250", "numbers in English")
	_expect(EventTexts.points_text(1) == "1 point" and EventTexts.points_text(17) == "17 points",
			"points in English")
	Texts.apply(DUTCH)
	_expect(Texts.number(12.5, 2) == "12,50" and Texts.ordinal(1) == "1e" and Texts.ordinal(12) == "12e"
			and GarageScreen.euros(1250) == "€ 1.250", "numbers in Dutch: %s, %s, %s"
			% [Texts.number(12.5, 2), Texts.ordinal(1), GarageScreen.euros(1250)])
	_expect(EventTexts.points_text(1) == "1 punt" and EventTexts.points_text(17) == "17 punten",
			"points in Dutch: %s, %s" % [EventTexts.points_text(1), EventTexts.points_text(17)])
	_expect(Texts.t("Continue") == "Verder" and Texts.t("Piet") == "Piet" and Texts.t("").is_empty(),
			"a text, a name and nothing")
	var row := EventTexts.standing_row({"place": 1, "name": "You", "disqualified": false,
			"full_pull": false, "distance_m": 87.421, "points": 17})
	_expect(row == PackedStringArray(["1.", "Jij", "87,42 m", "17 punten"]), "a row: %s" % [row])
	Texts.apply(Texts.ENGLISH)


# Picked in the settings: at once, and at the next launch.
func _check_setting() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SETTINGS_PATH))
	await _launch()
	_expect(TranslationServer.get_locale() == Texts.resolve(Texts.AUTO, OS.get_locale_language()),
			"the default, the device's: %s" % TranslationServer.get_locale())
	# Other settings kept before one is picked pin none.
	_pull.call("_keep_settings")
	_expect(GameSettings.read(SETTINGS_PATH).language == Texts.AUTO, "kept as automatic")
	var settings: SettingsScreen = _pull.get("settings_screen")
	_pull.call("_show_settings")
	for i in Texts.LANGUAGES.size() + 1:
		if _pull.get("language") != DUTCH:
			settings.language_button.tapped.emit()
	_expect(TranslationServer.get_locale() == DUTCH
			and settings.language_button.text == "Nederlands"
			and settings.easy_button.shown_text() == "Makkelijk", "picked: Dutch at once")
	_pull.queue_free()
	await process_frame
	Texts.apply(Texts.ENGLISH)
	await _launch()
	_expect(TranslationServer.get_locale() == DUTCH, "Dutch at the next launch")


func _launch() -> void:
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	_pull.set("season_seed", SEED)
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("save_path", "")
	_pull.set("guide_path", "")
	root.add_child(_pull)
	for i in 2:
		await process_frame


func _check_menus() -> void:
	var event: TractorPullEvent = _pull.get("event")
	var screens: Dictionary = _pull.Screen
	_pull.call("_show_settings")
	await _look("settings")
	var settings: SettingsScreen = _pull.get("settings_screen")
	settings.tilt_button.tapped.emit()
	await _look("settings_tilt")
	settings.privacy_button.visible = true
	settings.account_button.visible = true
	for page: int in SettingsScreen.Page.values():
		settings.show_page(page)
		await _look("settings_%d" % page)
	settings.keep_money_button.tapped.emit()
	await _look("settings_keep")
	settings.start_button.tapped.emit()
	await _look("settings_start")
	settings.show_page(SettingsScreen.Page.GAME)
	settings.new_career_button.tapped.emit()
	await _look("settings_sure")
	settings.privacy_button.visible = false
	for outcome: ProblemReport.Outcome in [ProblemReport.Outcome.OPENED,
			ProblemReport.Outcome.NO_MAIL_APP]:
		settings.show_words(ProblemReport.describe(outcome))
		await _look("settings_report")
	_pull.call("_set_screen", screens.HAPTICS)
	await _look("haptics")
	(_pull.get("licences_screen") as LicencesScreen).show_page(LicencesScreen.PAGES.size() - 1)
	_pull.call("_set_screen", screens.LICENCES)
	await _look("licences")
	# The account in every state, with the longest messages; the two careers.
	var account: AccountScreen = _pull.get("account_screen")
	_pull.call("_set_screen", screens.ACCOUNT)
	for signed_in: bool in [false, true]:
		for state: CloudCareer.State in CloudCareer.State.values():
			var cloud := CloudCareer.new()
			cloud.state = state
			cloud.set("_refresh_token", "token" if signed_in else "")
			cloud.email = "a.player.with.a.long.name@example.com"
			for message: String in ["", CloudCareer.NEWER, CloudCareer.OTHER_ACCOUNT]:
				cloud.message = message
				account.show_account(cloud)
				await _look("account_%d_%d" % [int(signed_in), state])
			cloud.free()
	var signed_in := CloudCareer.new()
	signed_in.state = CloudCareer.State.KEPT
	signed_in.set("_refresh_token", "token")
	account.show_account(signed_in)
	signed_in.free()
	await _look("account_kept")
	var stood := account.delete_button.global_position
	account.delete_button.tapped.emit()
	await _look("account_sure")
	_expect(account.delete_button.global_position == stood, "deleting: the button stays under the finger")
	var choice: CareerChoiceScreen = _pull.get("career_choice_screen")
	_pull.call("_set_screen", screens.CAREER_CHOICE)
	var described := CareerChoiceScreen.describe(event)
	choice.show_choice(described, described)
	await _look("career_choice")
	choice.online_button.tapped.emit()
	await _look("career_choice_sure")
	choice.show_failed()
	await _look("career_choice_failed")
	for newer: bool in [false, true]:
		for online: String in ["", described]:
			choice.show_unreadable(newer, online)
			await _look("career_unreadable_%d_%d" % [int(newer), int(not online.is_empty())])
	(_pull.get("dealer_screen") as DealerScreen).can_sign_in = true
	# The shop as it stands with Google Play, with each message it can give.
	var shop: ShopScreen = _pull.get("shop_screen")
	var google := Object.new()
	for state: Purchases.State in Purchases.State.values():
		var purchases := Purchases.new(null, false, "")
		purchases.state = state
		purchases.price = "€ 15,00"
		purchases.set("_billing", google)
		_pull.call("_set_screen", screens.SHOP)
		for message: String in ["", "Type the voucher's code first.", Purchases.NO_ANSWER,
				"Redeem it in Google Play, then come back here."]:
			purchases.message = message
			shop.show_shop(purchases)
			await _look("shop_%d" % state)
	google.free()
	# Every class's dealer: its models, bought and painted.
	for rung in TOP_RUNG + 1:
		if not event.new_career_at(rung, SEED).is_empty():
			break
		_pull.set("_event_ready", false)
		_pull.call("show_start")
		var dealer: DealerScreen = _pull.get("dealer_screen")
		for model in (event.get_dealer().get("models", []) as Array).size():
			dealer.pick_model(model)
			await _look("dealer_%d_%d" % [rung, model])
		_expect(event.buy_tractor(0, 0).is_empty(), "rung %d: a tractor" % rung)
		_pull.call("show_start")
		await _look_at_garage(event, "garage_%d" % rung)
	_pull.call("_show_dealer", true)
	await _look("paint_shop")
	_pull.call("show_start")
	await _look("start")
	var start: StartScreen = _pull.get("start_screen")
	await _look_at_event_names(event, start)
	start.show_choice(event.get_season(), event.get_career())
	start.new_career_button.tapped.emit()
	await _look("start_choice")
	_pull.call("_choose_season")
	await _look("career")
	await _look_at_boards(screens)
	await _look_at_results(screens)
	await _look_at_pull(screens)
	await _look_at_log(screens)
	await _look_at_guide(screens)


# The garage: the workshop, every part's screen as bought and complete, every
# choice's; the engine's maintenance; then the pit board with all of it
# bought, its engine page, and every track to practise on.
func _look_at_garage(event: TractorPullEvent, what: String) -> void:
	_pull.call("_show_garage")
	var garage: GarageScreen = _pull.get("garage_screen")
	garage.show_workshop()
	await _look(what)
	for complete: bool in [false, true]:
		var bought: Dictionary = event.get_garage()
		if complete:
			for line: Dictionary in bought["upgrades"]:
				line["level"] = int(line["levels"]) - 1
				line["label"] = (line["labels"] as PackedStringArray)[line["level"]]
			garage.show_garage(bought)
			garage.show_workshop()
			await _look(what + "_built")
		for i in (bought["upgrades"] as Array).size():
			garage.open_upgrade(i)
			var line: LevelLine = garage.get("_line")
			for level in line.labels.size():
				var words := line.label_lines(level)
				_expect(not words[words.size() - 1].ends_with("…"), "%s: \"%s\" cut off"
						% [what, Texts.t(line.labels[level])])
			await _look("%s_part_%d%s" % [what, i, "_built" if complete else ""])
	for i in (event.get_garage()["choices"] as Array).size():
		garage.open_choice(i)
		await _look("%s_choice_%d" % [what, i])
	if GarageScreen.shows_engine(event.get_garage().get("engine", {})):
		garage.open_engine()
		await _look(what + "_maintenance")
	_pull.set("practice", true)
	_pull.call("_show_setup", true)
	var setup: SetupScreen = _pull.get("setup_screen")
	# The longest a practice sled gets.
	setup.show_sled_words({"steps": -10, "kg": 21000.0, "knives": 16, "knife_depth_m": 0.06,
			"pushdown_m": 105.0})
	await _look(what + "_sled")
	for i in 7:
		await _look("%s_pit_%d" % [what, i])
		setup.open_track()
		await _look("%s_track_%d" % [what, i])
		setup.close_track()
		setup.track_on.tapped.emit()
	# The engine's page with every setting bought, on water and on methanol.
	for methanol: bool in [false, true]:
		setup.show_setup("", event.get_tuning().merged(EVERY_SETTING.merged(
				{"methanol": methanol}), true), false, true)
		setup.show_engine_card(true)
		await _look("%s_pit_engine%s" % [what, "_methanol" if methanol else ""])
		setup.show_engine_card(false)


# The event's name in Dutch wherever it is read: by itself, and as a part of
# a title.
func _look_at_event_names(event: TractorPullEvent, start: StartScreen) -> void:
	var info := event.get_event()
	var dutch := Texts.t(String(info["name"]))
	_expect(dutch != String(info["name"]), "%s in Dutch" % info["name"])
	start.show_event(info.merged({"name": LONG_NAME}, true), "", event.get_career())
	await _look("start_long_name")
	var practice_track: int = _pull.get("_practice_track")
	_pull.set("_practice_track", 0)
	_pull.call("_show_setup", true)
	var setup: SetupScreen = _pull.get("setup_screen")
	_expect((setup.get("_title") as Label).text.ends_with(dutch)
			and (setup.get("_track_name") as Label).text.ends_with(dutch), "%s on the pit board" % dutch)
	await _look("pit_event")
	var loading: LoadingScreen = _pull.get("loading_screen")
	loading.show_loading("%s  ·  %s" % [Texts.t("Practice"), Texts.t(LONG_NAME)])
	await _look("loading")
	loading.visible = false
	_pull.set("_practice_track", practice_track)
	var board: BoardScreen = _pull.get("board")
	for show: String in ["_show_event", "_show_event_end"]:
		# As before its first showing: the board is drawn again.
		_pull.set("_shown_log", -1)
		_pull.call(show)
		_expect((board.get("_title") as Label).text.begins_with(dutch), "%s after %s" % [dutch, show])
	_pull.call("show_start")


# The event's board, the results and the championship, with every kind of
# line on them.
func _look_at_boards(screens: Dictionary) -> void:
	var board: BoardScreen = _pull.get("board")
	var pulled := {"puller": 1, "name": "Wim van den Heuvel", "kind": "repull", "pull_off_round": 0,
			"disqualified": false, "full_pull": false, "reached_m": 87.42}
	var log: Array = [pulled.merged({"kind": "test", "change": "heavier", "steps": 3}),
			pulled.merged({"disqualified": true}, true), pulled.merged({"withdrew": true}),
			pulled.merged({"kind": "test", "change": "trouble"}, true),
			pulled.merged({"moved_back": 6, "name": "You"}, true),
			{"deciding": 0, "keep": true, "name": "You"}]
	var rows: Array[PackedStringArray] = []
	for entry: Dictionary in log:
		rows.append(EventTexts.log_row(entry))
	_pull.call("_set_screen", screens.SEASON)
	board.set_rows(rows)
	board.set_title(Texts.t("%s  ·  event %d of %d") % [Texts.t(LONG_NAME), 10, 10])
	board.set_status("The sled has changed. Keep your test pull, or pull again? "
			+ "(Most would pull again.)")
	board.set_buttons("Keep", "Pull again")
	await _look("event_board")
	var line := {"place": 12, "puller": 1, "name": "Wim van den Heuvel", "disqualified": false,
			"full_pull": true, "distance_m": 100.0, "points": 17}
	board.set_rows(EventTexts.standing_rows([
			line.merged({"pull_off_distances_m": PackedFloat64Array([101.12, 95.5])}),
			line.merged({"guest": true}), line.merged({"withdrawn": true, "disqualified": true}, true)]),
			PackedInt32Array(), false)
	board.set_title(Texts.t("The season after event %d of %d  ·  standings") % [9, 10])
	board.set_buttons(Texts.t("Up to %s") % "Supersport 3,6 t", Texts.t("Stay in %s") % "Promo")
	await _look("standings")


# The result, however the pull ended; the restart choice and the exit menu.
func _look_at_results(screens: Dictionary) -> void:
	var result_screen: ResultScreen = _pull.get("result_screen")
	var result := {"distance_m": 87.421, "time_s": 31.4, "top_speed_m_s": 6.2, "full_pull": false}
	_pull.call("_set_screen", screens.RESULT)
	for ending: String in ResultScreen.ENDINGS:
		for towed: bool in [false, true]:
			result_screen.show_result(Texts.t("Pull-off %d") % 2, result.merged({"ending": ending}),
					{"kind": "test", "change": "heavier", "steps": 3, "wear_before": 0.2,
					"wear_after": 0.5}, true, true, towed)
			await _look("result_%s%s" % [ending, "_towed" if towed else ""])
	result_screen.show_result("", result.merged({"ending": "engine_broke"}), {"wear_before": 0.2,
			"wear_after": 0.0, "breakage": "connecting rod"}, true, false)
	result_screen.show_saved(RunSave.PERMISSION_ASKED)
	await _look("result_broke")
	_pull.call("_start_practice")
	var restart: RestartScreen = _pull.get("restart_screen")
	restart.show_choice(ResultScreen.ENDINGS["stalled"], 12.5, 30.0, 6)
	restart.visible = true
	await _look("restart")
	restart.show_choice(ResultScreen.ENDINGS["out_of_bounds"], 12.5, 30.0, 6)
	await _look("restart_out")
	restart.visible = false
	var exit: ExitScreen = _pull.get("exit_screen")
	exit.visible = true
	exit.show_menu("")
	await _look("exit")
	for withdrawal: String in ExitScreen.WITHDRAWALS:
		exit.show_menu(withdrawal)
		exit.exit_button.tapped.emit()
		await _look("exit_" + withdrawal)
	exit.visible = false


# The pull: every line of what to do next in its band, the numbers clear of
# the lamp's and the buttons' places, both layouts' controls.
func _look_at_pull(screens: Dictionary) -> void:
	_pull.call("_set_screen", screens.PULLING)
	# The run stands still: what is shown here stays.
	_pull.set_process(false)
	var hud: Hud = _pull.get("hud")
	var controls: DriveControls = _pull.get("controls")
	var font := hud.get_theme_default_font()
	var s: Dictionary = (_pull.get("run") as TractorPullRun).get_snapshot()
	var to_go := {"hitch_along_m": 12.0, "hitch_to_hook_m": 12.0, "hitch_across_m": -1.0}
	var stages: Array[Dictionary] = [
		to_go.merged({"stage": "to_the_sled", "hitch_along_m": -1.0}, true),
		to_go.merged({"stage": "to_the_sled"}),
		to_go.merged({"stage": "to_the_sled", "hitch_across_m": 1.0}, true),
		to_go.merged({"stage": "to_the_sled", "hitch_to_hook_m": 0.1}, true),
		{"stage": "taking_up_slack", "chain_slack_m": 1.25},
		{"stage": "waiting_for_the_flag", "flag_progress": 0.5},
		{"stage": "waiting_for_the_flag", "flag_progress": 0.0, "chain_slack_m": 0.0},
		{"stage": "releasing", "gear": -1},
		{"stage": "releasing", "gear": 3, "tractor_speed_m_s": 2.0},
		{"stage": "releasing", "gear": 3, "tractor_speed_m_s": 0.0, "throttle": 1.0},
		{"stage": "releasing", "gear": 3, "tractor_speed_m_s": 0.0, "throttle": 0.0},
		{"stage": "clearing_the_sled", "clear_to_go_m": 12.0},
		{"stage": "clearing_the_sled", "clear_to_go_m": 0.0},
		{"stage": "clearing_the_sled", "make_room_m": 12.0, "tractor_heading_rad": 0.0},
		{"stage": "clearing_the_sled", "make_room_m": 12.0, "tractor_heading_rad": PI},
		{"stage": "clearing_the_sled", "make_room_m": 12.0, "engine_running": false},
		{"stage": "picked_up"}, {"stage": "towed_back"}, {"stage": "to_the_parking"},
		{"stage": "parked"},
	]
	hud.set_parking(Vector2(-140.0, -20.0))
	for pro: bool in [false, true]:
		for stage in stages:
			hud.show_snapshot(s.merged(stage, true), "", pro)
			var told := hud.turn_text(s.merged(stage, true))
			_expect(not told.is_empty() and font.get_string_size(told, HORIZONTAL_ALIGNMENT_LEFT,
					-1, Hud.TURN_FONT_SIZE).x <= Hud.TURN_WIDTH, "%s: \"%s\" in its band"
					% [stage["stage"], told])
	_expect(hud.turn_text(s.merged(stages[1], true)) == "Achteruit: %s m · stuur links"
			% Texts.number(12.0 - float((_pull.get("run") as TractorPullRun).get_dimensions()[
			"chain_length_m"]), 1), "told in Dutch: %s" % hud.turn_text(s.merged(stages[1], true)))
	# Pulling, the push-down on, the nose up: the longest numbers.
	var pulling := s.merged({"stage": "pulling", "pushdown": 0.55, "front_axle_load_n": 0.0,
			"tractor_pitch_rad": 0.1, "tractor_speed_m_s": 8.0, "gear": 12}, true)
	for pro: bool in [false, true]:
		_pull.set("pro", pro)
		controls.set_layout(pro)
		hud.debug = true
		hud.show_signal("red" if pro else "green")
		hud.hold_distance(100.12)
		hud.show_snapshot(pulling, Texts.t("Pull-off %d") % 2, pro)
		await _look("pull_pro" if pro else "pull_easy")
		for pushdown: float in [0.55, 1.0]:
			hud.show_snapshot(pulling.merged({"pushdown": pushdown}, true), "", pro)
			var words: Label = hud.get("_pushdown_label")
			_expect(words.position.x + words.get_minimum_size().x
					<= Hud.LAMP_CENTRE.x - Hud.LAMP_RADIUS, "\"%s\" clear of the lamp"
					% Texts.t(words.text))
	hud.debug = false
	var overlay: ReplayOverlay = _pull.get("replay_overlay")
	_pull.call("_set_screen", screens.REPLAY)
	overlay.show_distance(87.42)
	await _look("replay")
	_pull.set_process(true)
	_expect(TrackEnd.caption("", 87.42) == "87,42 m", "the big screen's caption")


# The data log's every page, with every trace and mark there is.
func _look_at_log(screens: Dictionary) -> void:
	var data := {"stages": 3, "engine_wears": true, "water_adjustable": true,
			"mixture_adjustable": true, "tractor_weight_n": 40000.0}
	for channel: String in ["time_s", "pulled_m", "wheel_speed_m_s", "ground_speed_m_s",
			"slip_ratio", "engine_power_w", "drawbar_power_w", "engine_omega_rad_s",
			"front_axle_load_n", "rear_axle_load_n", "wheelie_bar_load_n", "pitch_rad",
			"throttle", "clutch_pedal", "boost_pa", "stage_1_pa", "stage_2_pa", "charge_air_k",
			"drowned_share", "pull_wear"]:
		var values := PackedFloat32Array()
		for i in 101:
			values.append(0.01 * i * {"pulled_m": 100.0, "time_s": 20.0, "engine_power_w": 9e5,
					"drawbar_power_w": 6e5, "engine_omega_rad_s": 400.0, "boost_pa": 9e5,
					"stage_1_pa": 3e5, "stage_2_pa": 6e5, "charge_air_k": 500.0,
					"rear_axle_load_n": 5e4, "front_axle_load_n": 1e4}.get(channel, 1.0))
		data[channel] = values
	var gears := PackedInt32Array()
	gears.resize(101)
	data["gear"] = gears
	var log_screen: LogScreen = _pull.get("log_screen")
	_pull.call("_set_screen", screens.LOG)
	for sight: String in LogScreen.SIGHT_WORDS:
		for advice: String in LogScreen.ADVICE_WORDS:
			log_screen.show_log(Texts.t(LONG_NAME), data, data, [{"sight": sight, "advice": advice,
					"from_m": 60.0, "to_m": 90.0}])
			await _look("log_%s_%s" % [sight, advice])
	var file := RunSave.file_name()
	for words: String in [ProblemReport.describe(ProblemReport.Outcome.OPENED),
			ProblemReport.describe_saved("", file),
			ProblemReport.describe_saved(RunSave.PERMISSION_ASKED, file), ProblemReport.describe_saved(
			"/home/me/Downloads/TractorPulling".path_join(file), file)]:
		log_screen.show_words(words)
		await _look("log_report")
	var chart := log_screen.chart
	var font := chart.get_theme_default_font()
	for page in LogChart.PAGES.size():
		log_screen.show_page(page)
		await _look("log_page_%d" % page)
		for across: float in [-1.0, 0.99]:
			chart.set("_cursor", across)
			var line: String = chart.legend_text()
			_expect(font.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1,
					LogChart.LEGEND_SIZE).x <= chart.legend_width(), "log page %d: \"%s\" cut off"
					% [page, line])


# The guide: every card and hint on the screen, with its buttons' words.
func _look_at_guide(screens: Dictionary) -> void:
	_pull.call("_set_screen", screens.PULLING)
	var card: GuideCard = _pull.get("guide_card")
	_pull.set_process(false)
	var controls: DriveControls = _pull.get("controls")
	for pro: bool in [false, true]:
		controls.set_layout(pro)
		await process_frame
		card.hint_end_x = controls.gear_readout.get_global_rect().position.x
		await _look_at_steps(card, controls)
	card.show_step({}, {}, Rect2())
	_pull.set_process(true)


func _look_at_steps(card: GuideCard, controls: DriveControls) -> void:
	for step in Guide.STEPS:
		card.show_step(step, {"gear": 12, "gear_words": Texts.t(" (your crew says %d)") % 12,
				"money": GarageScreen.euros(12500), "power": 1250,
				"sponsor": GarageScreen.euros(12500)}, Rect2())
		await _look("guide_" + String(step["id"]))
		if step.get("hint", false):
			_expect(not card.hint_rect().intersects(controls.gear_readout.get_global_rect())
					and not card.hint_rect().intersects(controls.clutch_slider.get_global_rect()),
					"%s clear of the gear and the clutch: %s" % [step["id"], card.hint_rect()])
		else:
			_expect(root.get_visible_rect().encloses(card.card_rect()), "%s on the screen: %s"
					% [step["id"], card.card_rect()])


# The screen as it is now: every button's text fits it without shrinking
# much and the button is on its panel, every other text is on the panel or
# card it belongs to, and none runs into another or into a button.
func _look(what: String) -> void:
	for i in 2:
		await process_frame
	if _shots != "" and (_only.is_empty() or _only.has(what)):
		RenderingServer.render_loop_enabled = true
		for i in 3:
			await process_frame
		await RenderingServer.frame_post_draw
		RenderingServer.render_loop_enabled = false
		root.get_texture().get_image().save_png("%s/%s.png" % [_shots, what])
	for node: Node in _pull.find_children("*", "PartPin", true, false):
		var pin := node as PartPin
		if pin.is_visible_in_tree():
			for text: String in [Texts.t(pin.title), pin.shown_note()]:
				_expect(pin.fitted_size(text, PartPin.NOTE_SIZE) >= PartPin.NOTE_SIZE * LEAST_SHARE,
						"%s: \"%s\" at its pin" % [what, text])
	for node: Node in _pull.find_children("*", "Control", true, false):
		var button := node as TouchButton
		var label := node as Label
		if button != null and button.is_visible_in_tree() and not button.text.is_empty():
			var share := float(button.fitted_font_size()) / button.font_size
			_expect(share >= LEAST_SHARE and button.content_width() <= button.size.x,
					"%s: \"%s\" on its button at %.2f of its size" % [what, button.shown_text(), share])
			if button.get_parent() is Container:
				_expect(_card_of(button).grow(1.0).encloses(button.get_global_rect()),
						"%s: \"%s\" off its panel" % [what, button.shown_text()])
		elif label != null and label.is_visible_in_tree() and not label.text.is_empty() \
				and not _rolls(label):
			var card := _card_of(label)
			_expect(card.grow(CARD_SLACK).encloses(_drawn(label)), "%s: \"%s\" on its card: %s in %s"
					% [what, Texts.t(label.text), _drawn(label), card])
			for other: Node in label.get_parent().get_children():
				var near := other as Control
				if near == null or near == label or not near.is_visible_in_tree():
					continue
				var taken := near.get_global_rect()
				if near is Label:
					if (near as Label).text.is_empty() or near.get_index() < label.get_index():
						continue
					taken = _drawn(near as Label)
				elif not (near is TouchButton or near is TouchSlider) or label.text == "NOW":
					# (The tag on the player's level sits on its button.)
					continue
				_expect(_drawn(label).intersection(taken).size.y <= LINES_MAY_TOUCH,
						"%s: \"%s\" runs into \"%s\"" % [what, Texts.t(label.text),
						Texts.t(str(near.get("text" if not near is TouchSlider else "label")))])


# Where the label's text is drawn: a label may be wider than its text.
func _drawn(label: Label) -> Rect2:
	var rect := label.get_global_rect()
	if label.autowrap_mode != TextServer.AUTOWRAP_OFF:
		return rect
	var width := label.get_minimum_size().x
	var room := rect.size.x - width
	match label.horizontal_alignment:
		HORIZONTAL_ALIGNMENT_CENTER:
			rect.position.x += room / 2.0
		HORIZONTAL_ALIGNMENT_RIGHT:
			rect.position.x += room
	rect.size.x = width
	return rect


# The panel or card a text or button is on, or the screen.
func _card_of(control: Control) -> Rect2:
	var node := control.get_parent()
	while node != null and not node is Panel:
		node = node.get_parent()
	return (node as Panel).get_global_rect() if node != null else root.get_visible_rect()


# In a list or a row that scrolls: as long as it is.
func _rolls(label: Label) -> bool:
	var node := label.get_parent()
	while node != null and not node is ScrollContainer and not node is Panel:
		if node.get_parent() is CareerScreen or node.get_parent() == null:
			return false
		if node == (_pull.get("career_screen") as CareerScreen).get("_cards"):
			return true
		node = node.get_parent()
	return node is ScrollContainer
