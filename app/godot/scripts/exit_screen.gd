# Over the pull, from the exit button: settings, exit or cancel. Exit at an
# event asks first what leaving makes of the player (TractorPullEvent.
# get_withdrawal()): a DNS, a DNF, an out-of-bounds pull that stands, or
# behind those still in the pull-off; in practice it leaves at once. The run
# stands still while the screen is up.
class_name ExitScreen
extends MenuPanel

signal settings_requested
signal leave_requested
signal cancel_requested

const EXIT_SIZE := Vector2(900.0, 360.0)
const TITLE_SIZE := 34
const LINE_SIZE := 24
const CHOICE_BUTTON := Vector2(250.0, 90.0)
# What leaving the event means, by TractorPullEvent.get_withdrawal().
const WITHDRAWALS := {
	"dns": "You haven't hooked on yet: a DNS, and no points for this event.",
	"dnf": "You get a DNF: last place in this event, and the points for it.",
	"dq": "Your pull went out of bounds and stands: last place, and no points.",
	"recorded": "Your pull counts as it ended; you have no more pulls at this event.",
	"pull_off": "You finish behind those still in the pull-off, with the points for that place.",
}
# Under the menu: the settings changed mid-pull that wait for the next one.
const SETTINGS_NOTE := "A new layout or steering applies from the next pull."


var settings_button: TouchButton
var exit_button: TouchButton
var cancel_button: TouchButton
var leave_button: TouchButton
var stay_button: TouchButton
# Whether the confirmation is shown (else the menu), and what leaving means
# ("" in practice: no confirmation).
var confirming := false
var withdrawal := ""
var _title: Label
var _line: Label
var _menu_row: HBoxContainer
var _confirm_row: HBoxContainer


func _init() -> void:
	panel_size = EXIT_SIZE


func _ready() -> void:
	super()
	_title = add_title("", TITLE_SIZE, "Paused")
	_line = add_line(LINE_SIZE, GarageArt.DIM)
	_line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_menu_row = add_button_row()
	settings_button = add_button(_menu_row, "Settings")
	exit_button = add_button(_menu_row, "Exit")
	cancel_button = add_button(_menu_row, "Cancel")
	cancel_button.primary = true
	_confirm_row = add_button_row()
	leave_button = add_button(_confirm_row, "Leave")
	stay_button = add_button(_confirm_row, "Stay")
	stay_button.primary = true
	for button: TouchButton in [settings_button, exit_button, cancel_button, leave_button,
			stay_button]:
		button.custom_minimum_size = CHOICE_BUTTON
	settings_button.tapped.connect(func() -> void: settings_requested.emit())
	exit_button.tapped.connect(_on_exit)
	cancel_button.tapped.connect(func() -> void: cancel_requested.emit())
	leave_button.tapped.connect(func() -> void: leave_requested.emit())
	stay_button.tapped.connect(func() -> void: cancel_requested.emit())
	show_menu("")


# The menu; `what_leaving_means` is TractorPullEvent.get_withdrawal()'s
# ("" in practice: Exit leaves without asking).
func show_menu(what_leaving_means: String) -> void:
	withdrawal = what_leaving_means
	_show(false)


func _on_exit() -> void:
	if withdrawal.is_empty():
		leave_requested.emit()
	else:
		_show(true)


func _show(confirm: bool) -> void:
	confirming = confirm
	release_buttons()
	_menu_row.visible = not confirm
	_confirm_row.visible = confirm
	if confirm:
		_title.text = "Leave the pull-off?" if withdrawal == "pull_off" else "Leave the event?"
		_line.text = String(WITHDRAWALS.get(withdrawal, ""))
	else:
		_title.text = "Pull paused"
		_line.text = SETTINGS_NOTE
