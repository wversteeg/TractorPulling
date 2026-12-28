# The shop, from the bag on the start screen: the game without ads, bought
# once at Google Play's own price, and under it a voucher's code to type,
# which Google Play redeems for the same (Purchases). Bought, or included in
# this build, it says so and sells nothing.
class_name ShopScreen
extends MenuPanel

signal buy_requested
signal redeem_requested(code: String)
signal done

const SHOP_SIZE := Vector2(860.0, 520.0)
const TITLE_SIZE := 40
const NAME_SIZE := 30
const NOTE_SIZE := 20
const MESSAGE_SIZE := 22
const BUY_BUTTON_SIZE := Vector2(380.0, 84.0)
const CODE_SIZE := Vector2(480.0, 64.0)
const REDEEM_BUTTON_SIZE := Vector2(220.0, 64.0)
const CODE_FONT_SIZE := 26
const FIELD_MARGIN := 18.0
# Longer than any of Google Play's codes, dashes and spaces typed with them.
const CODE_MAX_LENGTH := 40
# Between the code's field and the phone's keyboard under it [px].
const KEYBOARD_GAP := 16.0

var buy_button: TouchButton
var redeem_button: TouchButton
var back_button: TouchButton
var code_field := LineEdit.new()
var _about: Label
var _voucher_heading: Label
var _message: Label


func _init() -> void:
	panel_size = SHOP_SIZE


func _ready() -> void:
	super()
	add_title("Shop", TITLE_SIZE)
	add_line(NAME_SIZE).text = "Tractor Pulling without ads"
	_about = add_line(NOTE_SIZE, GarageArt.DIM)
	buy_button = add_button(add_button_row(), "", "")
	buy_button.custom_minimum_size = BUY_BUTTON_SIZE
	buy_button.primary = true
	_voucher_heading = add_heading("A voucher")
	var voucher := add_button_row()
	code_field.placeholder_text = "Voucher code"
	code_field.max_length = CODE_MAX_LENGTH
	code_field.custom_minimum_size = CODE_SIZE
	code_field.add_theme_font_size_override("font_size", CODE_FONT_SIZE)
	for name: String in ["normal", "focus"]:
		code_field.add_theme_stylebox_override(name, _field_box(name == "focus"))
	voucher.add_child(code_field)
	redeem_button = add_button(voucher, "Redeem")
	redeem_button.custom_minimum_size = REDEEM_BUTTON_SIZE
	redeem_button.font_size = CODE_FONT_SIZE
	_message = add_line(MESSAGE_SIZE, GarageArt.ORANGE_LIGHT)
	back_button = add_back_button()
	buy_button.tapped.connect(func() -> void: buy_requested.emit())
	redeem_button.tapped.connect(_redeem)
	code_field.text_submitted.connect(func(_text: String) -> void: _redeem())
	back_button.tapped.connect(func() -> void: done.emit())


# The code's field, as the buttons beside it; typed in, its rim lights up.
static func _field_box(focused: bool) -> StyleBoxFlat:
	var box := StyleBoxFlat.new()
	box.bg_color = GarageArt.PANEL_LIGHT
	box.border_color = GarageArt.ORANGE if focused else GarageArt.LINE
	box.set_border_width_all(TouchButton.CARD_BORDER)
	box.set_corner_radius_all(TouchButton.CARD_CORNER)
	box.content_margin_left = FIELD_MARGIN
	box.content_margin_right = FIELD_MARGIN
	return box


func show_shop(purchases: Purchases) -> void:
	var redeemable := purchases.can_redeem()
	_voucher_heading.visible = redeemable
	code_field.visible = redeemable
	redeem_button.visible = redeemable
	buy_button.disabled = purchases.state != Purchases.State.READY
	match purchases.state:
		Purchases.State.READY:
			_about.text = "Pay once, for good: on every phone with your Google account."
			if not Sponsors.all().is_empty():
				# What stays: say so before they pay.
				_about.text = Texts.t(_about.text) + " " \
						+ Texts.t("The sponsors along the track and on the sled stay.")
			buy_button.text = Texts.t("Buy: %s") % purchases.price
		Purchases.State.PENDING:
			_about.text = "Your payment is on its way. The ads go once it is in."
			buy_button.text = "Waiting"
		Purchases.State.OWNED:
			_about.text = "Thank you for supporting the game!"
			buy_button.text = "Yours"
		Purchases.State.INCLUDED:
			_about.text = "Included in this test version: there is nothing to pay."
			buy_button.text = "Included"
		Purchases.State.CONNECTING:
			_about.text = "Asking Google Play for the price…"
			buy_button.text = "Buy"
		Purchases.State.UNAVAILABLE:
			_about.text = "The shop needs Google Play and the internet."
			buy_button.text = "Buy"
	buy_button.queue_redraw()
	_message.text = purchases.message


func _redeem() -> void:
	code_field.release_focus()
	redeem_requested.emit(code_field.text)


# The phone's keyboard covers the lower half of a screen on its side: the
# panel moves up as far as it takes to see the code typed.
func _process(_delta: float) -> void:
	if not visible:
		return
	var keyboard_px := DisplayServer.virtual_keyboard_get_height() if code_field.has_focus() else 0
	position.y = -lift(code_field.get_global_rect().end.y - position.y, get_viewport_rect().size.y,
			keyboard_px * get_viewport_rect().size.y / maxf(DisplayServer.window_get_size().y, 1.0))


# How far up a field ending at `field_end` goes, over a keyboard `keyboard`
# high on a screen `screen` high, all in the screen's own units.
static func lift(field_end: float, screen: float, keyboard: float) -> float:
	return 0.0 if keyboard <= 0.0 else maxf(field_end + KEYBOARD_GAP - (screen - keyboard), 0.0)
