# The settings, from the gear on the start screen, a page a topic (Page).
# Driving: the control layout (easy, with the clutch assist, or pro, every
# pedal on its own), the steering (the on-screen slider, or tilting the
# phone), the guidance (the HUD's line on what to do next in a turn), the
# guide (Guide: on starts it again from its first card) and "Debug", a line
# on the HUD with the rear wheels' speed against the ground's and their
# slip. Sound and picture: the engine heard or not, the Haptics menu
# (HapticsScreen), the graphics (Graphics: low for a slower phone, medium,
# high with the paint's clear coat and the steel's grain), the cap on the
# frames a second (Graphics.FRAME_RATES) and whether they show under the
# buttons at the top right. The game: its language, "Report a problem" (a
# message to the maker in the player's mail app, ProblemReport), the
# privacy policy and licences, the career kept online (AccountScreen, where
# the build can), and "New career", which starts over, the
# garage's start money and nothing bought, on a second tap: the first asks
# to be sure. Testing, a page a public build does not have
# (BuildInfo.is_for_testing): "Start" picks the rung of the career's ladder,
# a class at a level, a new career starts on, "Money: keep" lets it keep the
# money there is instead of the garage's start money, and "+ € 1000" puts
# that much in the bank. Each tap applies at once; the game keeps the
# settings on the device (GameSettings). The build (BuildInfo) shows small
# at the panel's bottom edge, so a tester can say which one they play.
class_name SettingsScreen
extends MenuPanel

signal changed(pro: bool, tilt: bool, guidance: bool)
signal sound_changed(on: bool)
signal debug_changed(on: bool)
signal fps_changed(on: bool)
signal graphics_changed(level: Graphics.Level)
# One of Graphics.FRAME_RATES.
signal frame_rate_changed(rate: int)
# Texts.AUTO or one of Texts.LANGUAGES.
signal language_changed(choice: String)
signal guide_changed(on: bool)
signal haptics_requested
signal done
signal new_career_requested(rung: int, keep_money: bool)
signal licences_requested
signal privacy_requested
signal report_requested
signal account_requested
signal money_requested(amount_eur: int)

# A page a topic, its button beside the title (as the licences'), its
# settings on one card, a row each: its name with a short note under it and
# its buttons at the right. The hint is under the card [px].
enum Page { DRIVING, SOUND_AND_PICTURE, GAME, TESTING }
const PAGES: Array[String] = ["Driving", "Sound, picture", "The game", "Testing"]
const SETTINGS_SIZE := Vector2(1180.0, 690.0)
const TITLE_SIZE := 34
const NAME_SIZE := 26
const NOTE_SIZE := 18
const HINT_SIZE := 20
const BUILD_SIZE := 15
const SETTING_FONT_SIZE := 24
# Where the title starts, clear of the way back.
const TITLE_X := 132.0
const PAGE_BUTTON := Vector2(173.0, 60.0)
const PAGE_GAP := 12.0
const CARD_RECT := Rect2(0.0, 84.0, 1108.0, 464.0)
const HINT_RECT := Rect2(0.0, 554.0, 1108.0, 56.0)
const CARD_PADDING := 24.0
# Five rows of a card fit.
const ROW_HEIGHT := 88.0
const ROWS_Y := 24.0
const BUTTON_HEIGHT := 64.0
# All of a row's buttons side by side.
const BUTTONS_WIDTH := 500.0
const BUTTON_GAP := 10.0
# What "+ € 1000" adds to the bank [EUR].
const TEST_MONEY_EUR := 1000

# One a page, in Page's order.
var page_buttons: Array[TouchButton] = []
var page := Page.DRIVING
var easy_button: TouchButton
var pro_button: TouchButton
var slider_button: TouchButton
var tilt_button: TouchButton
var guidance_on_button: TouchButton
var guidance_off_button: TouchButton
var guide_on_button: TouchButton
var guide_off_button: TouchButton
var language_button: TouchButton
var sound_on_button: TouchButton
var sound_off_button: TouchButton
var haptics_button: TouchButton
var licences_button: TouchButton
var report_button: TouchButton
var account_button: TouchButton
var privacy_button: TouchButton
var debug_on_button: TouchButton
var debug_off_button: TouchButton
var fps_on_button: TouchButton
var fps_off_button: TouchButton
var graphics_low_button: TouchButton
var graphics_medium_button: TouchButton
var graphics_high_button: TouchButton
# One a rate, in Graphics.FRAME_RATES' order.
var frame_rate_buttons: Array[TouchButton] = []
var new_career_button: TouchButton
var start_button: TouchButton
var money_button: TouchButton
var keep_money_button: TouchButton
var back_button: TouchButton
# The build, in the panel's bottom padding, below the last row.
var build_label := Label.new()
var _hint: Label
var _cards: Array[Panel] = []
var _pro := false
var _tilt := false
var _guidance := true
var _guide := false
var _sound := true
var _debug := false
var _language := Texts.ENGLISH
var _fps := false
var _graphics := Graphics.Level.HIGH
var _frame_rate := Graphics.DEFAULT_FRAME_RATE
var _tilt_available := true
# The first tap on "New career" made: the next one starts it.
var _career_asked := false
# The career's rungs ("class · level", TractorPullEvent.get_career()) and
# the one a new career starts on.
var _rungs := PackedStringArray()
var _start_rung := 0
# The last tap was on "Start": the hint names the rung.
var _start_shown := false
# The bank after the last tap on "+ € 1000", or -1: the hint shows it.
var _money_shown_eur := -1
# A new career keeps the money there is (for testing), not the garage's
# start money; the last tap was on it: the hint says which.
var _keep_money := false
var _keep_shown := false
# With the buttons for testing; set before it is in the tree.
var testing := BuildInfo.is_for_testing()


func _init() -> void:
	panel_size = SETTINGS_SIZE


func _ready() -> void:
	super()
	var layout := Control.new()
	layout.custom_minimum_size = panel_size - 2.0 * Vector2(PADDING, PADDING)
	layout.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_item(layout)
	_text(layout, "GAME", Rect2(TITLE_X, 0.0, 600.0, 22.0), MenuPanel.EYEBROW_SIZE, GarageArt.ORANGE)
	_text(layout, "Settings", Rect2(TITLE_X, 20.0, 600.0, 48.0), TITLE_SIZE, GarageArt.TEXT)
	back_button = add_back_button()
	# The last one shown ends at the card's right edge.
	var shown := PAGES.size() if testing else Page.TESTING
	var tabs_x := CARD_RECT.end.x + PAGE_GAP - shown * (PAGE_BUTTON.x + PAGE_GAP)
	for i in PAGES.size():
		var tab := _button(layout, PAGES[i], Rect2(Vector2(tabs_x
				+ i * (PAGE_BUTTON.x + PAGE_GAP), 4.0), PAGE_BUTTON))
		tab.tapped.connect(show_page.bind(i))
		tab.visible = testing or i != Page.TESTING
		page_buttons.append(tab)
		_cards.append(_card(layout))
	_add_driving(_cards[Page.DRIVING])
	_add_sound_and_picture(_cards[Page.SOUND_AND_PICTURE])
	_add_game(_cards[Page.GAME])
	_add_testing(_cards[Page.TESTING])
	_hint = _text(layout, "", HINT_RECT, HINT_SIZE, GarageArt.DIM)
	_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_hint.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	show_page(page)
	language_button.tapped.connect(_next_language)
	easy_button.tapped.connect(func() -> void: _pick(false, _tilt, _guidance))
	pro_button.tapped.connect(func() -> void: _pick(true, _tilt, _guidance))
	slider_button.tapped.connect(func() -> void: _pick(_pro, false, _guidance))
	tilt_button.tapped.connect(func() -> void: _pick(_pro, true, _guidance))
	guidance_on_button.tapped.connect(func() -> void: _pick(_pro, _tilt, true))
	guidance_off_button.tapped.connect(func() -> void: _pick(_pro, _tilt, false))
	guide_on_button.tapped.connect(func() -> void: _pick_guide(true))
	guide_off_button.tapped.connect(func() -> void: _pick_guide(false))
	sound_on_button.tapped.connect(func() -> void: _pick_sound(true))
	sound_off_button.tapped.connect(func() -> void: _pick_sound(false))
	haptics_button.tapped.connect(func() -> void: haptics_requested.emit())
	licences_button.tapped.connect(func() -> void: licences_requested.emit())
	account_button.tapped.connect(func() -> void: account_requested.emit())
	report_button.tapped.connect(func() -> void: report_requested.emit())
	privacy_button.tapped.connect(func() -> void: privacy_requested.emit())
	debug_on_button.tapped.connect(func() -> void: _pick_debug(true))
	debug_off_button.tapped.connect(func() -> void: _pick_debug(false))
	fps_on_button.tapped.connect(func() -> void: _pick_fps(true))
	fps_off_button.tapped.connect(func() -> void: _pick_fps(false))
	graphics_low_button.tapped.connect(func() -> void: _pick_graphics(Graphics.Level.LOW))
	graphics_medium_button.tapped.connect(func() -> void: _pick_graphics(Graphics.Level.MEDIUM))
	graphics_high_button.tapped.connect(func() -> void: _pick_graphics(Graphics.Level.HIGH))
	for i in frame_rate_buttons.size():
		frame_rate_buttons[i].tapped.connect(_pick_frame_rate.bind(Graphics.FRAME_RATES[i]))
	back_button.tapped.connect(func() -> void: done.emit())
	new_career_button.tapped.connect(_ask_new_career)
	start_button.tapped.connect(_next_start)
	money_button.tapped.connect(func() -> void: money_requested.emit(TEST_MONEY_EUR))
	keep_money_button.tapped.connect(_toggle_keep_money)
	build_label.text = BuildInfo.describe()
	build_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	build_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	build_label.add_theme_font_size_override("font_size", BUILD_SIZE)
	build_label.add_theme_color_override("font_color", GarageArt.DIM)
	build_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	build_label.set_anchors_preset(Control.PRESET_CENTER)
	build_label.offset_left = -panel_size.x / 2.0
	build_label.offset_right = panel_size.x / 2.0
	build_label.offset_top = panel_size.y / 2.0 - PADDING
	build_label.offset_bottom = panel_size.y / 2.0
	add_child(build_label)


func _add_driving(card: Panel) -> void:
	var buttons := _row(card, 0, "Controls", "Easy works the clutch for you", ["Easy", "Pro"])
	easy_button = buttons[0]
	pro_button = buttons[1]
	buttons = _row(card, 1, "Steering", "A slider, or tilt the phone", ["Slider", "Tilt"])
	slider_button = buttons[0]
	tilt_button = buttons[1]
	buttons = _row(card, 2, "Guidance", "What to do next, on screen", ["On", "Off"])
	guidance_on_button = buttons[0]
	guidance_off_button = buttons[1]
	buttons = _row(card, 3, "Guide", "Step by step; On starts it again", ["On", "Off"])
	guide_on_button = buttons[0]
	guide_off_button = buttons[1]
	buttons = _row(card, 4, "Debug", "Wheel speed and slip on screen", ["On", "Off"])
	debug_on_button = buttons[0]
	debug_off_button = buttons[1]


func _add_sound_and_picture(card: Panel) -> void:
	var buttons := _row(card, 0, "Engine", "Heard on the track", ["On", "Off"])
	sound_on_button = buttons[0]
	sound_off_button = buttons[1]
	haptics_button = _row(card, 1, "Haptics", "Vibrations in the pull", ["Choose  ›"])[0]
	buttons = _row(card, 2, "Graphics", "Low for a slower phone", ["Low", "Mid", "High"])
	graphics_low_button = buttons[0]
	graphics_medium_button = buttons[1]
	graphics_high_button = buttons[2]
	var rates: Array[String] = []
	for rate in Graphics.FRAME_RATES:
		rates.append(str(rate))
	frame_rate_buttons = _row(card, 3, "Frame rate", "Lower keeps the phone cooler", rates)
	buttons = _row(card, 4, "Show the frame rate", "Frames a second, top right", ["On", "Off"])
	fps_on_button = buttons[0]
	fps_off_button = buttons[1]


func _add_game(card: Panel) -> void:
	language_button = _row(card, 0, "Language", "Tap for the next one", [""])[0]
	report_button = _row(card, 1, "Report a problem", "A message in your mail app", ["Write  ›"])[0]
	# The ads' privacy choice only where there is one.
	var buttons := _row(card, 2, "Privacy and licences", "What the game keeps and is made of",
			["Ad privacy  ›", "Read  ›"])
	privacy_button = buttons[0]
	privacy_button.visible = false
	licences_button = buttons[1]
	buttons = _row(card, 3, "Career", "Start over from the first class",
			["Keep online  ›", "New career"])
	account_button = buttons[0]
	account_button.visible = false
	new_career_button = buttons[1]
	new_career_button.icon = "new"


func _add_testing(card: Panel) -> void:
	start_button = _row(card, 0, "Start", "The class a new career starts in", ["Start: 1"])[0]
	keep_money_button = _row(card, 1, "A new career's money", "The garage's, or what you have",
			["Money: start"])[0]
	money_button = _row(card, 2, "Money", "Into the bank", ["+ € %d" % TEST_MONEY_EUR])[0]


# Page `index` (Page), its button lit.
func show_page(index: int) -> void:
	page = index as Page
	for i in _cards.size():
		_cards[i].visible = i == index
		page_buttons[i].selected = i == index
	_forget_taps()
	_show()


# The buttons are laid out by hand, not in the panel's rows.
func release_buttons() -> void:
	for button: TouchButton in [easy_button, pro_button, slider_button, tilt_button,
			guidance_on_button, guidance_off_button, guide_on_button, guide_off_button,
			language_button, sound_on_button, sound_off_button,
			haptics_button, licences_button, report_button, account_button, privacy_button, debug_on_button,
			debug_off_button,
			fps_on_button, fps_off_button,
			graphics_low_button,
			graphics_medium_button, graphics_high_button, new_career_button, start_button,
			money_button, keep_money_button, back_button]:
		button.release()
	for button: TouchButton in frame_rate_buttons + page_buttons:
		button.release()


func _card(parent: Control) -> Panel:
	var card := Panel.new()
	var style := StyleBoxFlat.new()
	style.bg_color = GarageArt.PANEL_LIGHT
	style.border_color = GarageArt.LINE
	style.set_border_width_all(1)
	style.set_corner_radius_all(TouchButton.CARD_CORNER)
	card.add_theme_stylebox_override("panel", style)
	card.position = CARD_RECT.position
	card.size = CARD_RECT.size
	card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(card)
	return card


# Row `row` of a card: its name and note on the left, a button for each of
# `texts` on the right, as wide as fits them. Returns the buttons.
func _row(card: Panel, row: int, name: String, note: String,
		texts: Array[String]) -> Array[TouchButton]:
	var y := ROWS_Y + row * ROW_HEIGHT
	var x := card.size.x - CARD_PADDING - BUTTONS_WIDTH
	_text(card, name, Rect2(CARD_PADDING, y - 2.0, x - 2.0 * CARD_PADDING, 36.0), NAME_SIZE,
			GarageArt.TEXT)
	_text(card, note, Rect2(CARD_PADDING, y + 35.0, x - 2.0 * CARD_PADDING, 28.0), NOTE_SIZE,
			GarageArt.DIM)
	var width := (BUTTONS_WIDTH - (texts.size() - 1) * BUTTON_GAP) / texts.size()
	var buttons: Array[TouchButton] = []
	for text in texts:
		buttons.append(_button(card, text, Rect2(x, y, width, BUTTON_HEIGHT)))
		x += width + BUTTON_GAP
	return buttons


func _text(parent: Control, text: String, rect: Rect2, font_size: int, colour: Color) -> Label:
	var label := Label.new()
	label.text = text
	label.position = rect.position
	label.size = rect.size
	label.add_theme_font_size_override("font_size", font_size)
	label.add_theme_color_override("font_color", colour)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(label)
	return label


func _button(parent: Control, text: String, rect: Rect2) -> TouchButton:
	var button := TouchButton.new()
	button.text = text
	button.rounded = true
	button.font_size = SETTING_FONT_SIZE
	button.fires_on_release = true
	button.position = rect.position
	button.size = rect.size
	parent.add_child(button)
	return button


# Shows the settings as they are; `tilt_available` whether the device can
# steer by tilting; `rungs` the career's rungs, lowest first.
func show_settings(pro: bool, tilt: bool, tilt_available: bool, guidance: bool = true,
		rungs := PackedStringArray(), sound: bool = true, debug: bool = false,
		graphics := Graphics.Level.HIGH, fps: bool = false, guide: bool = false,
		language: String = Texts.ENGLISH,
		frame_rate: int = Graphics.DEFAULT_FRAME_RATE) -> void:
	_frame_rate = frame_rate
	_language = language
	_guide = guide
	_sound = sound
	_fps = fps
	_graphics = graphics
	_debug = debug
	_pro = pro
	_tilt = tilt
	_guidance = guidance
	_tilt_available = tilt_available
	_rungs = rungs
	_start_rung = clampi(_start_rung, 0, maxi(rungs.size() - 1, 0))
	show_page(Page.DRIVING)


# The hint is about the last tap no more.
func _forget_taps() -> void:
	_career_asked = false
	_start_shown = false
	_money_shown_eur = -1
	_keep_shown = false


# A line in the hint's place, until the next tap.
func show_words(words: String) -> void:
	_hint.text = words


# The bank after "+ € 1000" added to it, `money_eur`.
func show_money(money_eur: int) -> void:
	_forget_taps()
	_money_shown_eur = money_eur
	_show()


# The rung a new career starts on, from "Start".
func start_rung() -> int:
	return _start_rung


# Whether a new career keeps the money there is, from "Money".
func keeps_money() -> bool:
	return _keep_money


func _toggle_keep_money() -> void:
	_keep_money = not _keep_money
	_forget_taps()
	_keep_shown = true
	_show()


# Rung `rung` ("class · level") in the game's language.
func _rung_words(rung: int) -> String:
	if rung >= _rungs.size():
		return ""
	return " · ".join(Array(_rungs[rung].split(" · ")).map(Texts.t))


# The next rung up, round to the first after the top.
func _next_start() -> void:
	_start_rung = 0 if _rungs.is_empty() else (_start_rung + 1) % _rungs.size()
	_forget_taps()
	_start_shown = true
	_show()


# Whether the device can steer by tilting, as its sensor may report only
# after the screen was opened.
func set_tilt_available(available: bool) -> void:
	if available != _tilt_available:
		_tilt_available = available
		_show()


func _pick(pro: bool, tilt: bool, guidance: bool) -> void:
	_pro = pro
	_tilt = tilt
	_guidance = guidance
	_forget_taps()
	_show()
	changed.emit(pro, tilt, guidance)


# On starts the guide again, also while it is on.
func _pick_guide(on: bool) -> void:
	if not on and not _guide:
		return
	_guide = on
	_forget_taps()
	_show()
	guide_changed.emit(on)


# The next language, round to the device's own after the last: at once, so
# the settings show it.
func _next_language() -> void:
	_language = Texts.next_choice(_language)
	language_changed.emit(_language)
	_show()


func _pick_sound(on: bool) -> void:
	_sound = on
	_forget_taps()
	_show()
	sound_changed.emit(on)


func _pick_debug(on: bool) -> void:
	_debug = on
	_forget_taps()
	_show()
	debug_changed.emit(on)


func _pick_fps(on: bool) -> void:
	_fps = on
	_forget_taps()
	_show()
	fps_changed.emit(on)


func _pick_frame_rate(rate: int) -> void:
	_frame_rate = rate
	_forget_taps()
	_show()
	frame_rate_changed.emit(rate)


func _pick_graphics(level: Graphics.Level) -> void:
	_graphics = level
	_forget_taps()
	_show()
	graphics_changed.emit(level)


func _show() -> void:
	easy_button.selected = not _pro
	pro_button.selected = _pro
	slider_button.selected = not _tilt
	tilt_button.selected = _tilt
	guidance_on_button.selected = _guidance
	guidance_off_button.selected = not _guidance
	guide_on_button.selected = _guide
	guide_off_button.selected = not _guide
	language_button.text = Texts.language_name(_language)
	sound_on_button.selected = _sound
	sound_off_button.selected = not _sound
	debug_on_button.selected = _debug
	debug_off_button.selected = not _debug
	fps_on_button.selected = _fps
	fps_off_button.selected = not _fps
	graphics_low_button.selected = _graphics == Graphics.Level.LOW
	graphics_medium_button.selected = _graphics == Graphics.Level.MEDIUM
	graphics_high_button.selected = _graphics == Graphics.Level.HIGH
	for i in frame_rate_buttons.size():
		frame_rate_buttons[i].selected = Graphics.FRAME_RATES[i] == _frame_rate
	new_career_button.text = "Sure? Tap again" if _career_asked else "New career"
	start_button.text = Texts.t("Start: %d") % (_start_rung + 1)
	keep_money_button.text = "Money: keep" if _keep_money else "Money: start"
	keep_money_button.selected = _keep_money
	var start_at := _rung_words(_start_rung)
	if _career_asked:
		_hint.text = "A new career starts over: the money you have, nothing bought." \
				if _keep_money \
				else "A new career starts over: the garage's start money, nothing bought."
		if _start_rung > 0:
			_hint.text = Texts.t(_hint.text) + Texts.t(" It starts at %s.") % start_at
		return
	if _keep_shown:
		_hint.text = "For testing: a new career keeps the money you have." if _keep_money \
				else "A new career starts with the garage's start money."
		return
	if _start_shown:
		_hint.text = Texts.t("For testing: a new career starts at %s.") % start_at
		return
	if _money_shown_eur >= 0:
		_hint.text = Texts.t("For testing: %s added. Money: %s.") % [GarageScreen.euros(TEST_MONEY_EUR),
				GarageScreen.euros(_money_shown_eur)]
		return
	if page != Page.DRIVING:
		_hint.text = ""
	elif _tilt:
		_hint.text = ("Hold the phone like a steering wheel. However you hold it when you "
				+ "tap Pull is straight ahead.") if _tilt_available \
				else "This device has no motion sensor: the slider steers."
	else:
		_hint.text = "Steer with the slider under your left thumb."


# The first tap asks to be sure; the second starts the new career.
func _ask_new_career() -> void:
	if _career_asked:
		_career_asked = false
		_show()
		new_career_requested.emit(_start_rung, _keep_money)
		return
	_forget_taps()
	_career_asked = true
	_show()
