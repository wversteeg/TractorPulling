# Two careers that both went on, the device's and the online one: the player
# picks which to play on with. The other is gone, so it says how far each
# is, and asks again. Or the device's cannot be read (show_unreadable()): the
# online one then, or a new one.
class_name CareerChoiceScreen
extends MenuPanel

signal chosen(online: bool)

const CHOICE_SIZE := Vector2(1000.0, 520.0)
const TITLE_SIZE := 38
const NOTE_SIZE := 20
const LINE_SIZE := 22
const COLUMN := Vector2(440.0, 0.0)
const PICK_BUTTON := Vector2(440.0, 84.0)
const TITLE := "Which career do you play on with?"
const UNREADABLE_TITLE := "Your career cannot be read"
const NEWER := "It is from a newer version of the game. Update the game to play on with it; in a browser, close every tab of the game and open it again."
const DAMAGED := "Its file on this device is damaged."

var device_button: TouchButton
var online_button: TouchButton
var _title: Label
var _device: Label
var _online: Label
var _note: Label
# Tapped once: 1 the online one, 0 the device's, -1 none.
var _asked := -1
# The device's cannot be read: its button begins a new one.
var _unreadable := false


func _init() -> void:
	panel_size = CHOICE_SIZE


func _ready() -> void:
	super()
	_title = add_title(TITLE, TITLE_SIZE)
	var words := HBoxContainer.new()
	words.alignment = BoxContainer.ALIGNMENT_CENTER
	words.add_theme_constant_override("separation", int(MenuPanel.GAP))
	words.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_item(words)
	_device = add_line(LINE_SIZE)
	_online = add_line(LINE_SIZE)
	for label: Label in [_device, _online]:
		label.reparent(words)
		label.custom_minimum_size = COLUMN
	var row := add_button_row()
	device_button = add_button(row, "")
	online_button = add_button(row, "")
	for button: TouchButton in [device_button, online_button]:
		button.custom_minimum_size = PICK_BUTTON
	_note = add_line(NOTE_SIZE, GarageArt.ORANGE_LIGHT)
	device_button.tapped.connect(_tap.bind(0))
	online_button.tapped.connect(_tap.bind(1))


# `device` and `online` as describe() has them.
func show_choice(device: String, online: String) -> void:
	_title.text = TITLE
	_show_careers(device, online, false)


# The save on the device cannot be read, as a `newer` game wrote it or it is
# damaged. `online` as describe() has the online career, "" if there is none
# (yet): only then a new one may begin, as the online one comes first.
func show_unreadable(newer: bool, online: String) -> void:
	_title.text = UNREADABLE_TITLE
	_show_careers(NEWER if newer else DAMAGED, online, true)


func _show_careers(device: String, online: String, unreadable: bool) -> void:
	_device.text = device
	_online.text = online
	_online.visible = not online.is_empty()
	online_button.visible = not online.is_empty()
	device_button.visible = not unreadable or online.is_empty()
	_unreadable = unreadable
	_asked = -1
	_show()


# The online one, picked, could not be kept on the device.
func show_failed() -> void:
	_note.text = "The online career cannot be saved on this device. Is its storage full?"


func _show() -> void:
	device_button.text = "Sure? Tap again" if _asked == 0 \
			else ("New career" if _unreadable else "The one here")
	online_button.text = "Sure? Tap again" if _asked == 1 else "The online one"
	if _unreadable:
		_note.text = "Its file stays on this device, whatever you play on with."
		return
	_note.text = "You played on in both. The other one is gone after this." if _asked < 0 \
			else ("The online career is then replaced by the one here." if _asked == 0
			else "The career here is then replaced by the online one.")


func _tap(online: int) -> void:
	if _asked != online:
		_asked = online
		_show()
		return
	_asked = -1
	chosen.emit(online == 1)


# How far the career in `event` is, a line each: its class, its money, its
# season.
static func describe(event: TractorPullEvent) -> String:
	var career := event.get_career()
	var season := event.get_season()
	return "\n".join([
			"%s · %s" % [Texts.t(career.get("class_name", "")), Texts.t(career.get("level_name", ""))],
			GarageScreen.euros(int(career.get("money_eur", 0))),
			Texts.t("Event %d of %d") % [mini(int(season.get("scored", 0)) + 1,
					int(season.get("events", 1))), int(season.get("events", 1))]])
