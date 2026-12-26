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
# A long name, as the events' and the pullers' get.
const LONG_NAME := "Autumn, covered heavy clay"

var _failures := 0
var _pull: Node
var _shots := ""
var _only: PackedStringArray = []


func _initialize() -> void:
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
	_expect(TranslationServer.get_locale() == (Texts.resolve(Texts.AUTO,
			OS.get_locale_language()) if Texts.OFFERED else Texts.ENGLISH), "the default: %s" % TranslationServer.get_locale())
	# Other settings kept before a language is offered pin none.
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
	settings.new_career_button.tapped.emit()
	settings.start_button.tapped.emit()
	settings.new_career_button.tapped.emit()
	await _look("settings_sure")
	_pull.call("_set_screen", screens.HAPTICS)
	await _look("haptics")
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
	start.show_choice(event.get_season())
	start.new_career_button.tapped.emit()
	await _look("start_choice")
	_pull.call("_choose_season")
	await _look("career")
	await _look_at_boards(screens)
	await _look_at_results(screens)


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
		setup.track_on.tapped.emit()
	# The engine's page with every setting bought, on water and on methanol.
	for methanol: bool in [false, true]:
		setup.show_setup("", event.get_tuning().merged(EVERY_SETTING.merged(
				{"methanol": methanol}), true), false, true)
		setup.show_engine_card(true)
		await _look("%s_pit_engine%s" % [what, "_methanol" if methanol else ""])
		setup.show_engine_card(false)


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
	board.set_title(Texts.t("%s  ·  event %d of %d") % [LONG_NAME, 10, 10])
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
