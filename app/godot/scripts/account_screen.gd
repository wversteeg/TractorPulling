# The player's account, from the settings or a new career's dealer: what
# signing in with Google is for, and the button for it; signed in, how the
# career stands online, signing out, and deleting the online career with the
# account on a second tap (the first asks to be sure), by Google's page.
class_name AccountScreen
extends MenuPanel

signal sign_in_requested
signal sign_out_requested
signal delete_requested
signal privacy_requested
signal done

const ACCOUNT_SIZE := Vector2(980.0, 540.0)
const TITLE_SIZE := 40
const NAME_SIZE := 28
const NOTE_SIZE := 20
const MESSAGE_SIZE := 22
const WIDE_BUTTON := Vector2(440.0, 84.0)
const SMALL_BUTTON := Vector2(280.0, 64.0)
const SMALL_FONT_SIZE := 24

var sign_in_button: TouchButton
var sign_out_button: TouchButton
var delete_button: TouchButton
var privacy_button: TouchButton
var back_button: TouchButton
var _heading: Label
var _about: Label
var _message: Label
var _delete_asked := false


func _init() -> void:
	panel_size = ACCOUNT_SIZE


func _ready() -> void:
	super()
	add_title("Your career online", TITLE_SIZE)
	_heading = add_line(NAME_SIZE)
	_about = add_line(NOTE_SIZE, GarageArt.DIM)
	sign_in_button = add_button(add_button_row(), "Sign in with Google")
	sign_in_button.custom_minimum_size = WIDE_BUTTON
	sign_in_button.primary = true
	_message = add_line(MESSAGE_SIZE, GarageArt.ORANGE_LIGHT)
	var row := add_button_row()
	sign_out_button = add_button(row, "Sign out")
	delete_button = add_button(row, "")
	privacy_button = add_button(row, "Privacy  ›")
	for button: TouchButton in [sign_out_button, delete_button, privacy_button]:
		button.custom_minimum_size = SMALL_BUTTON
		button.font_size = SMALL_FONT_SIZE
	back_button = add_back_button()
	sign_in_button.tapped.connect(func() -> void: sign_in_requested.emit())
	sign_out_button.tapped.connect(func() -> void: sign_out_requested.emit())
	delete_button.tapped.connect(_ask_delete)
	privacy_button.tapped.connect(func() -> void: privacy_requested.emit())
	back_button.tapped.connect(func() -> void: done.emit())


func show_account(cloud: CloudCareer) -> void:
	_delete_asked = false
	var here := cloud.signed_in()
	sign_in_button.visible = not here
	sign_out_button.visible = here
	delete_button.visible = here
	delete_button.text = "Delete account"
	delete_button.disabled = cloud.state == CloudCareer.State.WORKING
	sign_out_button.disabled = delete_button.disabled
	delete_button.queue_redraw()
	sign_out_button.queue_redraw()
	_message.text = "Sign in in your browser, then come back here." if cloud.waiting() \
			else cloud.message
	if not here:
		_heading.text = "Play on, on any device"
		_about.text = ("Sign in and your career is kept online too: it comes back on another "
				+ "device, after installing the game again or when a browser clears its data. The game gets your e-mail "
				+ "address from Google, not your password. Under 16? Ask a parent first.")
		if cloud.state == CloudCareer.State.WORKING:
			_message.text = "Signing in…"
		return
	_heading.text = Texts.t("Signed in as %s") % cloud.email
	match cloud.state:
		CloudCareer.State.KEPT:
			_about.text = "Your career is online, as it is here."
		CloudCareer.State.FOUND:
			_about.text = "Another career is online: pick one on the start screen."
		CloudCareer.State.OFFLINE:
			_about.text = "No internet now: your career goes online when there is."
		CloudCareer.State.REFUSED:
			_about.text = "What you do now is kept on this device only."
		_:
			_about.text = "Your career is on its way…"


# The first tap asks to be sure; the second deletes.
func _ask_delete() -> void:
	if _delete_asked:
		_delete_asked = false
		delete_requested.emit()
		return
	_delete_asked = true
	delete_button.text = "Sure? Tap again"
	# A line each, as the lines they replace: the button stays under the finger.
	_about.text = "The career on this device stays."
	_message.text = "Sign in once more and your online career and account are deleted."
