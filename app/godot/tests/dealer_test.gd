# The tractor dealer (DealerScreen), played with simulated fingers on the
# shipped career (data/careers/tractor_path.toml): a new career opens on
# the Sport 2.5 t dealer, with no way past it; a model and a colour
# picked turn on the turntable, bought they come off the money, go in the
# save and onto the tractor the game draws, the rivals in the dealer's
# other models. The garage's paint shop paints it another colour for the
# paint's price (the colour it has costs nothing and is not offered).
# Launched again, the career goes on with its tractor: no dealer. Exits
# non-zero if a check fails (scripts/godot_test.sh runs it). With a
# directory after `--` it also saves a screenshot of each screen there
# (that needs a display, or Xvfb, and a renderer).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/dealer_test.gd [-- /tmp/shots]
extends SceneTree

const SEED := 2026
const SETTINGS_PATH := "user://dealer_test_settings.cfg"
const SAVE_PATH := "user://dealer_test_season.toml"
const TAP_FINGER := 1
# data/garages/sport_2500.toml: the start money, the third model and
# the fourth paint, and a paint job.
const START_MONEY_EUR := 41000
const MODEL := 2
const MODEL_NAME := "Sprint High"
const MODEL_STYLE := "pull_high"
const MODEL_COST_EUR := 40000
const PAINT := 3
const PAINT_COLOUR := "#e3741c"
# How far a finger swipes the career's cards [px].
const SWIPE_PX := 400.0
# The career's classes.
const CLASSES := 6
# Enough for every part in the first class's garage.
const PARTS_MONEY_EUR := 1000000
const PAINT_COST_EUR := 500

var _pull: Node
var _failures := 0
var _shots := ""


func _initialize() -> void:
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SETTINGS_PATH))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(SAVE_PATH))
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
	_pull.set("guide_path", "")
	_pull.set("whole_turn", false)
	root.add_child(_pull)


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _frames(count: int) -> void:
	for i in count:
		await process_frame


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


func _shot(name: String) -> void:
	if _shots.is_empty():
		return
	await _frames(3)
	var path := "%s/%s.png" % [_shots, name]
	root.get_texture().get_image().save_png(path)
	print("saved ", path)


func _play() -> void:
	await _frames(3)
	var event: TractorPullEvent = _pull.get("event")
	var dealer_screen: DealerScreen = _pull.get("dealer_screen")
	var start: StartScreen = _pull.get("start_screen")
	var dealer := event.get_dealer()
	_expect(dealer_screen.visible and dealer_screen.mode == DealerScreen.Mode.BUY,
			"a new career opens at the dealer")
	_expect(not dealer_screen.back_button.visible, "no way past the dealer")
	_expect(dealer.get("needs_tractor", false) and int(dealer["money_eur"]) == START_MONEY_EUR,
			"the tractor not bought, the start money there: %s" % dealer)
	_expect(dealer_screen.model_buttons.size() == 5 and dealer_screen.swatches.size() == 8,
			"five models, eight paints")
	await _shot("dealer_buy")
	_tap(dealer_screen.model_buttons[MODEL])
	_tap(dealer_screen.swatches[PAINT])
	await _frames(2)
	_expect(dealer_screen.preview.look.style_id == MODEL_STYLE
			and dealer_screen.preview.look.paint.is_equal_approx(Color(PAINT_COLOUR)),
			"the turntable shows the model and paint picked")
	_expect(dealer_screen.preview.get_child_count() > 0, "the turntable's tractor is built")
	await _shot("dealer_picked")
	_tap(dealer_screen.action_button)
	await _frames(2)
	dealer = event.get_dealer()
	_expect(start.visible and not dealer_screen.visible, "bought, the start screen")
	_expect(int(dealer["model"]) == MODEL and int(dealer["paint"]) == PAINT
			and int(dealer["money_eur"]) == START_MONEY_EUR - MODEL_COST_EUR,
			"the model and paint bought for its price: %s" % dealer)
	var save := FileAccess.get_file_as_string(SAVE_PATH)
	_expect(save.contains("model = \"%s\"" % MODEL_NAME), "the save keeps the model")
	var look: TractorLook = _pull.call("class_look", event.get_tractor_dimensions())
	_expect(look.style_id == MODEL_STYLE and look.paint.is_equal_approx(Color(PAINT_COLOUR)),
			"the game draws the tractor bought")
	var rival := look.rival(0)
	_expect(rival.style_id != MODEL_STYLE and not rival.style_id.is_empty(),
			"the rivals in the dealer's other models: %s" % rival.style_id)
	await _paint_shop(event, dealer_screen)
	# Launched again: the career goes on with its tractor.
	_pull.queue_free()
	await _frames(2)
	_launch()
	await _frames(3)
	event = _pull.get("event")
	dealer = event.get_dealer()
	_expect(not (_pull.get("dealer_screen") as DealerScreen).visible
			and (_pull.get("start_screen") as StartScreen).visible,
			"launched again, no dealer")
	_expect(int(dealer["model"]) == MODEL and int(dealer["paint"]) == 0,
			"launched again, the tractor as it was: %s" % dealer)
	await _check_pit_board_tractor(event)
	await _check_career_cards(event)
	await _check_class_gone()
	print("dealer test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


# The garage's paint shop: the colour the tractor has is not offered,
# another costs the paint job.
func _paint_shop(event: TractorPullEvent, dealer_screen: DealerScreen) -> void:
	var start: StartScreen = _pull.get("start_screen")
	var garage: GarageScreen = _pull.get("garage_screen")
	start.garage_requested.emit()
	await _frames(2)
	_expect(garage.visible and garage.paint_shop_button.visible, "the garage has a paint shop")
	_check_workshop_tractor(garage)
	_tap(garage.paint_shop_button)
	await _frames(2)
	_expect(dealer_screen.visible and dealer_screen.mode == DealerScreen.Mode.PAINT
			and dealer_screen.back_button.visible, "the paint shop, with a way back")
	_expect(dealer_screen.action_button.disabled, "the colour it has is not for sale")
	_tap(dealer_screen.swatches[0])
	await _frames(1)
	_expect(not dealer_screen.action_button.disabled, "another colour is")
	await _shot("paint_shop")
	var money := int(event.get_dealer()["money_eur"])
	_tap(dealer_screen.action_button)
	await _frames(2)
	var dealer := event.get_dealer()
	_expect(garage.visible and int(dealer["paint"]) == 0
			and int(dealer["money_eur"]) == money - PAINT_COST_EUR,
			"painted for the paint job's price: %s" % dealer)
	_expect(garage.showroom.tractor.look.paint
			== Color(String(dealer["paints"][0]["paint"])), "the workshop's tractor repainted")
	_tap(garage.paint_shop_button)
	await _frames(2)
	_tap(dealer_screen.back_button)
	await _frames(2)
	_expect(garage.visible, "back from the paint shop to the garage")


# A save from the Standard 3.5 t, which the career no longer has: its first
# class's dealer, with enough money to buy there.
func _check_class_gone() -> void:
	var save := FileAccess.get_file_as_string(SAVE_PATH)
	_expect(save.contains("class = \"Sport 2.5 t\"") and save.contains("sport_2500_promo.toml"),
			"a save in the first class")
	# Too little to buy with: the save may hold this test's money for the
	# parts, if the rivals were done (on a fast machine) after it came.
	var money := RegEx.create_from_string("(?m)^money_eur = \\d+$")
	_expect(money.search(save) != null, "the save has the money")
	var file := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	file.store_string(money.sub(save, "money_eur = 500").replace("Sport 2.5 t", "Standard 3.5 t")
			.replace("sport_2500_promo.toml", "standard_3500.toml"))
	file.close()
	_pull.queue_free()
	await _frames(2)
	_launch()
	await _frames(3)
	var event: TractorPullEvent = _pull.get("event")
	var dealer := event.get_dealer()
	_expect((_pull.get("dealer_screen") as DealerScreen).visible
			and event.get_career()["class_name"] == "Sport 2.5 t"
			and dealer.get("needs_tractor", false)
			and int(dealer["money_eur"]) == START_MONEY_EUR,
			"at the first class's dealer, able to buy: %s" % dealer)


# On the career screen every word stays on its class's card, whatever the
# cards say: all open or all locked, with a tractor there or without.
func _check_career_cards(event: TractorPullEvent) -> void:
	var careers: CareerScreen = _pull.get("career_screen")
	# In the pit board's place, left open by the check before.
	(_pull.get("setup_screen") as SetupScreen).visible = false
	for case in 4:
		var career := event.get_career().duplicate(true)
		for choice: Dictionary in career["choices"]:
			choice["open"] = case & 1 == 0 or int(choice["rung"]) == 0
			choice["current"] = true
			choice["tractor"] = "Its tractor" if case & 2 else ""
			choice["stages_bought"] = 88
			choice["stages"] = 88
		careers.show_career(career)
		careers.visible = true
		await _frames(2)
		await _shot("career_cards_%d" % case)
		var words := 0
		for label: Label in careers.find_children("*", "Label", true, false):
			var card := label.get_parent() as Panel
			if card == null:
				continue
			words += 1
			var room := Rect2(Vector2.ZERO, card.size)
			_expect(room.encloses(Rect2(label.position,
					label.size.max(label.get_minimum_size()))),
					"\"%s\" on its card: %s in %s" % [label.text, label.get_rect(), card.size])
		var names := careers.find_children("*", "Label", true, false).filter(
				func(l: Label) -> bool: return l.text == "Supersport 4.5 t")
		_expect(names.size() == 1 and (names[0] as Label).get_theme_font_size("font_size")
				== CareerScreen.NAME_SIZE, "the longest name in full size")
		# Each card has at least its class, name, tractor and note.
		_expect(words >= CLASSES * 4, "the career's class cards: %d words" % words)
		for button in careers.level_buttons:
			_expect(button.content_width() <= button.size.x,
					"\"%s\" within its button: %s in %s" % [button.text, button.content_width(),
					button.size.x])
	await _check_career_swipe(event, careers)
	careers.visible = false


# The career's cards are more than fit: a finger swipes them. A swipe from
# a level's button moves the row and picks nothing; the first and the last
# card come all the way into view, and a tap there picks.
func _check_career_swipe(event: TractorPullEvent, careers: CareerScreen) -> void:
	var career := event.get_career().duplicate(true)
	for choice: Dictionary in career["choices"]:
		choice["open"] = true
	careers.show_career(career, 0)
	await _frames(2)
	var first := careers.level_buttons[0]
	var last: TouchButton = careers.level_buttons.back()
	var screen := careers.get_viewport_rect()
	_expect(screen.encloses(first.get_global_rect()) and not screen.intersects(
			last.get_global_rect()), "the first class in view, the last not")
	await _shot("career_first")
	for i in 4:
		await _swipe(first.get_global_rect().get_center() if i == 0
				else screen.get_center(), -SWIPE_PX)
	_expect(careers.picked_rung() == 0, "a swipe from a level's button picks nothing")
	_expect(screen.encloses(last.get_global_rect()), "swiped, the last class in view: %s"
			% last.get_global_rect())
	await _shot("career_last")
	_tap(last)
	_expect(careers.picked_rung() == careers.level_buttons.size() - 1, "a tap picks there")
	for i in 5:
		await _swipe(screen.get_center(), SWIPE_PX)
	_expect(screen.encloses(first.get_global_rect()), "swiped back, the first class in view")


# A finger down at `at`, moved `by` sideways over some frames and lifted;
# then the row's glide.
func _swipe(at: Vector2, by: float) -> void:
	_touch(at, true)
	for i in 10:
		var drag := InputEventScreenDrag.new()
		drag.index = TAP_FINGER
		drag.position = at + Vector2(by * (i + 1) / 10.0, 0.0)
		drag.relative = Vector2(by / 10.0, 0.0)
		root.push_input(drag, true)
		await _frames(1)
	_touch(at + Vector2(by, 0.0), false)
	await _frames(30)


# The pit board's tractor is the player's, and follows its settings: its
# weights, the hitch's hole and the rear tires' footprint, all of it in
# view and the view still.
func _check_pit_board_tractor(event: TractorPullEvent) -> void:
	event.add_money(PARTS_MONEY_EUR)
	for i in (event.get_garage()["upgrades"] as Array).size():
		while event.buy_upgrade(i):
			pass
	_pull.call("_show_setup", true)
	await _frames(2)
	var setup: SetupScreen = _pull.get("setup_screen")
	var showroom := setup.showroom
	var tractor := showroom.tractor
	_expect(tractor.look.style_id == MODEL_STYLE, "the pit board's tractor as bought")
	var camera_at := showroom.camera.transform
	var frame := Rect2(Vector2.ZERO, showroom.size)
	var at_front := PackedInt32Array()
	var hitches := PackedFloat64Array()
	var patches := PackedFloat64Array()
	for at_end: bool in [false, true]:
		setup.ballast_slider.value = 1.0 if at_end else 0.0
		setup.hitch_slider.value = setup.hitch_slider.end_value if at_end \
				else setup.hitch_slider.start_value
		setup.pressure_slider.value = setup.pressure_slider.start_value if at_end \
				else setup.pressure_slider.end_value
		await _frames(3)
		at_front.append((tractor.get("_front_weights") as Node3D).get_child_count())
		# On the tractor: let down, its tires lower all of it.
		hitches.append(tractor.part_point("hitch_height_m").y
				- tractor.part_point("rear_tire").y)
		var patch := tractor.footprint()
		patches.append(patch[0].distance_to(patch[1]))
		_expect(setup.marks.hole_set() == (setup.marks.hole_count() - 1 if at_end else 0),
				"the hitch's hole marked: %d" % setup.marks.hole_set())
	# However the settings are combined.
	for corner in 8:
		setup.ballast_slider.value = float(corner & 1)
		setup.hitch_slider.value = setup.hitch_slider.end_value if corner & 2 \
				else setup.hitch_slider.start_value
		setup.pressure_slider.value = setup.pressure_slider.end_value if corner & 4 \
				else setup.pressure_slider.start_value
		await _frames(3)
		for point in tractor.corners():
			_expect(frame.has_point(showroom.point_px(point)),
					"in view with the settings combined, %d" % corner)
	_expect(setup.marks.hole_count() > 1, "the bought drawbar's holes")
	_expect(at_front[1] > at_front[0], "more weights hang at the front: %s" % at_front)
	_expect(hitches[1] > hitches[0], "the hitch moves up on the tractor: %s" % hitches)
	_expect(patches[1] > patches[0], "let down, a longer footprint: %s" % patches)
	_expect(showroom.camera.transform == camera_at, "the view stands still")


# The workshop's tractor is the player's, the model and colour bought, all
# of it in view, with each pin's line ending on it; every screen's way
# back is the same button in the same place.
func _check_workshop_tractor(garage: GarageScreen) -> void:
	var showroom := garage.showroom
	var drawn := showroom.tractor.look
	_expect(drawn.style_id == MODEL_STYLE and drawn.paint == Color(PAINT_COLOUR),
			"the workshop's tractor as bought: %s, %s" % [drawn.style_id, drawn.paint])
	var frame := Rect2(Vector2.ZERO, showroom.size)
	var box := showroom.tractor.extent()
	for i in 8:
		var corner := showroom.point_px(box.get_endpoint(i))
		_expect(frame.has_point(corner), "all of the tractor in view: %s" % corner)
	for pin: PartPin in garage.upgrade_pins + garage.choice_pins:
		var at := showroom.part_px(pin.part)
		_expect(frame.has_point(at), "%s on the tractor: %s" % [pin.part, at])
		_expect(box.grow(0.01).has_point(showroom.tractor.part_point(pin.part)),
				"%s within the tractor" % pin.part)
	for name: String in ["dealer_screen", "career_screen", "setup_screen"]:
		var back: Control = _pull.get(name).get("back_button")
		_expect(back is BackButton and back.global_position == garage.back_button.global_position,
				"%s's way back where the garage's is: %s" % [name, back.global_position])
