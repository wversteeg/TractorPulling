# Before an event: the season's event to come (each on its own track), and
# "Event" to go to it, "Practice" for a free pull on its track first (the
# setup screen comes before every pull), or "Garage" to spend the prize
# money on the tractor. The gear in the top right
# corner opens the settings, the bag under it the shop (has_shop). At launch, with a season saved, it first asks
# whether to continue it, start a new season (the career, money and
# upgrades, carries over) or a new career (show_choice), which starts over
# on a second tap: the first asks to be sure. With a class above opened by
# a title and nothing pulled in the season yet, "Move up" takes the player
# there (the season board asks first, at the end of the season that won it).
class_name StartScreen
extends MenuPanel

signal practice_requested
signal event_requested
signal garage_requested
signal settings_requested
signal shop_requested
signal continue_requested
signal new_season_requested
signal new_career_requested
signal move_up_requested

const TITLE_SIZE := 44
const LINE_SIZE := 28
# The gear's size and its distance from the screen's top right corner, in
# the 1280×720 base layout.
const GEAR_SIZE := 96.0
const GEAR_MARGIN := 24.0
# Between the gear and the shop's button under it.
const SHOP_GAP := 16.0
# Wider than the panel's other buttons: "New season" fits on one line;
# the panel is wider too, for three of them in a row: 3 × 280 + 2 gaps of
# MenuPanel.GAP + 2 × MenuPanel.PADDING = 960, so a wider button needs a
# wider panel.
const CHOICE_BUTTON_SIZE := Vector2(280.0, 90.0)
const START_PANEL_SIZE := Vector2(960.0, 470.0)

var practice_button: TouchButton
var event_button: TouchButton
var garage_button: TouchButton
var continue_button: TouchButton
var new_season_button: TouchButton
var new_career_button: TouchButton
var move_up_button: TouchButton
var settings_button := GearButton.new()
var shop_button := ShopButton.new()
# Where the game can be bought anything in: on Android.
var has_shop := false
var _event: Label
var _name: Label
var _error: Label
# The first tap on "New career" made: the next one starts it.
var _career_asked := false


func _init() -> void:
	panel_size = START_PANEL_SIZE


func _ready() -> void:
	super()
	add_title("Tractor Pulling", TITLE_SIZE)
	_event = add_line(LINE_SIZE - 6, GarageArt.DIM)
	_name = add_line(LINE_SIZE)
	var go := add_button_row()
	practice_button = add_button(go, "Practice", "practice")
	garage_button = add_button(go, "Garage", "garage")
	event_button = add_button(go, "Event", "event")
	event_button.primary = true
	var choice := add_button_row()
	new_career_button = add_button(choice, "New career", "new")
	new_season_button = add_button(choice, "New season", "new")
	continue_button = add_button(choice, "Continue", "continue")
	continue_button.primary = true
	move_up_button = add_button(choice, "Move up", "move_up")
	move_up_button.primary = true
	for button: TouchButton in [new_career_button, new_season_button, continue_button,
			move_up_button]:
		button.custom_minimum_size = CHOICE_BUTTON_SIZE
	_error = add_line(LINE_SIZE)
	practice_button.tapped.connect(func() -> void: practice_requested.emit())
	event_button.tapped.connect(func() -> void: event_requested.emit())
	garage_button.tapped.connect(func() -> void: garage_requested.emit())
	continue_button.tapped.connect(func() -> void: continue_requested.emit())
	new_season_button.tapped.connect(func() -> void: new_season_requested.emit())
	new_career_button.tapped.connect(_ask_new_career)
	move_up_button.tapped.connect(func() -> void: move_up_requested.emit())
	settings_button.fires_on_release = true
	settings_button.rounded = true
	settings_button.anchor_left = 1.0
	settings_button.anchor_right = 1.0
	settings_button.offset_left = -GEAR_MARGIN - GEAR_SIZE
	settings_button.offset_right = -GEAR_MARGIN
	settings_button.offset_top = GEAR_MARGIN
	settings_button.offset_bottom = GEAR_MARGIN + GEAR_SIZE
	add_child(settings_button)
	shop_button.fires_on_release = true
	shop_button.rounded = true
	shop_button.anchor_left = 1.0
	shop_button.anchor_right = 1.0
	shop_button.offset_left = settings_button.offset_left
	shop_button.offset_right = settings_button.offset_right
	shop_button.offset_top = settings_button.offset_bottom + SHOP_GAP
	shop_button.offset_bottom = shop_button.offset_top + GEAR_SIZE
	add_child(shop_button)
	shop_button.tapped.connect(func() -> void: shop_requested.emit())
	settings_button.tapped.connect(func() -> void: settings_requested.emit())


func release_buttons() -> void:
	super()
	settings_button.release()
	shop_button.release()


# `event` is TractorPullEvent.get_event() for the event to come; `error`
# what went wrong setting it up, if anything; `career`
# TractorPullEvent.get_career(), {} without one.
func show_event(event: Dictionary, error: String, career: Dictionary = {}) -> void:
	_show_class(career)
	if event.is_empty():
		_event.text = ""
		_name.text = ""
	else:
		_event.text = Texts.t("Event %d of %d") % [int(event["index"]) + 1, event["count"]]
		_name.text = event["name"]
	var can_move_up: bool = error.is_empty() and career.get("can_move_up", false)
	move_up_button.visible = can_move_up
	practice_button.visible = error.is_empty()
	event_button.visible = error.is_empty()
	garage_button.visible = error.is_empty()
	continue_button.visible = false
	new_season_button.visible = false
	new_career_button.visible = false
	settings_button.visible = true
	shop_button.visible = has_shop
	_error.text = error


# The class and level of `career` (TractorPullEvent.get_career()) over the title.
func _show_class(career: Dictionary) -> void:
	eyebrow_label.text = "%s  ·  %s" % [Texts.t(career["class_name"]),
			Texts.t(career["level_name"])] \
			if career.has("class_name") else ""
	eyebrow_label.visible = not eyebrow_label.text.is_empty()


# A saved season to continue, or a new one: `season` is
# TractorPullEvent.get_season() of the saved season, picked up again, and
# `career` its get_career().
func show_choice(season: Dictionary, career: Dictionary) -> void:
	_show_class(career)
	_event.text = Texts.t("A season saved after event %d of %d") % [season.get("scored", 0),
			season.get("events", 0)]
	_name.text = "Continue it, or start a new season or career?"
	practice_button.visible = false
	event_button.visible = false
	garage_button.visible = false
	continue_button.visible = true
	new_season_button.visible = true
	new_career_button.visible = true
	move_up_button.visible = false
	_career_asked = false
	new_career_button.text = "New career"
	# The settings and the shop wait for the choice.
	settings_button.visible = false
	shop_button.visible = false
	_error.text = ""


# The first tap asks to be sure; the second starts the new career.
func _ask_new_career() -> void:
	if _career_asked:
		_career_asked = false
		new_career_button.text = "New career"
		new_career_requested.emit()
		return
	_career_asked = true
	new_career_button.text = "Sure? Tap again"
	_name.text = "A new career starts over: the garage's start money, nothing bought."
