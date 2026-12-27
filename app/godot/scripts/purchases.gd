# What the player bought: the game without ads, one product, once, from
# Google Play. Google keeps who owns it, and is asked at every launch and
# return to the game (a voucher redeemed in Google Play, a refund); the
# last answer is kept on the device for a launch without internet. Talks to
# the Google Play Billing plugin, which is only in the build for Google
# Play (scripts/godot_export.sh --play): elsewhere there is nothing to buy.
# A voucher is one of Google Play's promo codes for the same product, so
# Google Play itself redeems it.
class_name Purchases
extends RefCounted

# The state changed, or a message for the player came.
signal changed

enum State {
	UNAVAILABLE, # No Google Play here, or no answer from it.
	CONNECTING,
	READY, # To be bought, at `price`.
	PENDING, # Bought, the payment still to come through (cash, a bank).
	OWNED,
	INCLUDED, # Given to everyone who plays this build (INCLUDED_SETTING).
}

const PLUGIN := "GodotGooglePlayBilling" # not a text
# The product as it is called in the Play Console.
const PRODUCT := "ad_free"
const PRODUCT_TYPE := "inapp"
# In project.godot: this build gives everyone the game without ads, and
# sells nothing (the first closed test).
const INCLUDED_SETTING := "shop/ad_free_included"
const DEFAULT_PATH := "user://purchases.cfg"
const SECTION := "owned"
const REDEEM_URL := "https://play.google.com/redeem?code="
# Google Play Billing's answers (BillingResponseCode) and a purchase's
# states (PurchaseState).
const OK_CODE := 0
const CANCELLED_CODE := 1
const ALREADY_OWNED_CODE := 7
const PURCHASED_STATE := 1
const PENDING_STATE := 2
const NO_ANSWER := "Google Play does not answer. Try again later."

var state := State.UNAVAILABLE
# As Google Play writes it, in the player's own currency; "" until known.
var price := ""
# What went wrong or happens next, for the player, in English; "" nothing.
var message := ""
var _billing: Object = null
var _path := ""
var _purchase_option := ""


# `billing` is the plugin's singleton, or null without one; `included`
# whether this build gives the game without ads; `path` the file of the
# last answer, "" to keep none.
func _init(billing: Object, included: bool, path: String = DEFAULT_PATH) -> void:
	if included:
		state = State.INCLUDED
		return
	_path = path
	if billing == null:
		return
	_billing = billing
	state = State.OWNED if _read_owned() else State.CONNECTING
	_billing.connect("connected", _on_connected)
	_billing.connect("connect_error", _on_connect_error)
	_billing.connect("query_product_details_response", _on_products)
	_billing.connect("query_purchases_response", _on_purchases)
	_billing.connect("on_purchase_updated", _on_purchase_updated)
	_billing.call("initPlugin") # not a text
	_billing.call("startConnection") # not a text


# As this build has it: the plugin if it is there, and what it includes.
static func for_this_build() -> Purchases:
	return Purchases.new(Engine.get_singleton(PLUGIN) if Engine.has_singleton(PLUGIN) else null,
			bool(ProjectSettings.get_setting(INCLUDED_SETTING, false)))


func ad_free() -> bool:
	return state in [State.OWNED, State.INCLUDED]


# A voucher can be typed: there is a Google Play to redeem it.
func can_redeem() -> bool:
	return _billing != null and state != State.OWNED


# Asks Google Play again what the player owns: on coming back to the game.
func refresh() -> void:
	if _billing == null:
		return
	if bool(_billing.call("isReady")): # not a text
		_ask()
	else:
		_billing.call("startConnection") # not a text


# Opens Google Play's payment over the game; the answer comes later.
func buy() -> void:
	if state != State.READY:
		return
	_say("")
	var answer: Dictionary = _billing.call("purchase", PRODUCT, _purchase_option, "", false)
	_check_answer(int(answer.get("response_code", OK_CODE)))


# The page of Google Play that redeems voucher `code`, "" for no code: a
# code is letters and digits, however it was typed over.
static func redeem_url(code: String) -> String:
	var typed := ""
	for character in code.to_upper():
		if (character >= "A" and character <= "Z") or character.is_valid_int():
			typed += character
	return "" if typed.is_empty() else REDEEM_URL + typed


# Opens Google Play to redeem voucher `code`, with `open` (OS.shell_open).
func redeem(code: String, open: Callable) -> void:
	var url := redeem_url(code)
	if url.is_empty():
		_say("Type the voucher's code first.")
	elif int(open.call(url)) != OK:
		_say(NO_ANSWER)
	else:
		_say("Redeem it in Google Play, then come back here.")


func _ask() -> void:
	_billing.call("queryProductDetails", PackedStringArray([PRODUCT]), PRODUCT_TYPE) # not a text
	_billing.call("queryPurchases", PRODUCT_TYPE, false) # not a text


func _on_connected() -> void:
	_ask()


func _on_connect_error(_code: int, _debug: String) -> void:
	if state == State.CONNECTING:
		_set_state(State.UNAVAILABLE)


func _on_products(answer: Dictionary) -> void:
	for product: Dictionary in _list(answer, "product_details"):
		if product["product_id"] != PRODUCT:
			continue
		for offer: Dictionary in _list(product, "one_time_purchase_offer_details_list"):
			# The plain price: the others are for discounts.
			if offer.get("offer_id") == null:
				price = str(offer["formatted_price"])
				var option: Variant = offer.get("purchase_option_id")
				_purchase_option = "" if option == null else str(option)
				break
	if price.is_empty():
		if state in [State.CONNECTING, State.READY]:
			_set_state(State.UNAVAILABLE)
	elif state in [State.CONNECTING, State.UNAVAILABLE]:
		_set_state(State.READY)
	else:
		changed.emit()


# All the player owns, so without it here it is not theirs (any more).
func _on_purchases(answer: Dictionary) -> void:
	if int(answer.get("response_code", OK_CODE)) != OK_CODE:
		return
	if not _take(_list(answer, "purchases")) and state in [State.OWNED, State.PENDING]:
		_write_owned(false)
		_set_state(State.CONNECTING if price.is_empty() else State.READY)


func _on_purchase_updated(answer: Dictionary) -> void:
	var code := int(answer.get("response_code", OK_CODE))
	if code == OK_CODE:
		_take(_list(answer, "purchases"))
	_check_answer(code)


# Finds the product among `purchases`: whether it is there.
func _take(purchases: Array) -> bool:
	for purchase: Dictionary in purchases:
		if PRODUCT not in Array(purchase["product_ids"]):
			continue
		match int(purchase["purchase_state"]):
			PURCHASED_STATE:
				# Google gives the money back after three days without this.
				if not bool(purchase["is_acknowledged"]):
					_billing.call("acknowledgePurchase", purchase["purchase_token"]) # not a text
				_write_owned(true)
				message = ""
				_set_state(State.OWNED)
				return true
			PENDING_STATE:
				message = ""
				_set_state(State.PENDING)
				return true
	return false


# What a purchase's answer `code` means to the player.
func _check_answer(code: int) -> void:
	if code == ALREADY_OWNED_CODE:
		refresh()
	elif code not in [OK_CODE, CANCELLED_CODE]:
		_say(NO_ANSWER)


func _set_state(next: State) -> void:
	state = next
	changed.emit()


func _say(text: String) -> void:
	message = text
	changed.emit()


# The list under `key`, empty when missing or null, as the plugin sends it.
static func _list(from: Dictionary, key: String) -> Array:
	var list: Variant = from.get(key)
	return [] if list == null else Array(list)


func _read_owned() -> bool:
	var file := ConfigFile.new()
	return not _path.is_empty() and file.load(_path) == OK \
			and bool(file.get_value(SECTION, PRODUCT, false))


func _write_owned(owned: bool) -> void:
	if _path.is_empty() or owned == _read_owned():
		return
	var file := ConfigFile.new()
	file.set_value(SECTION, PRODUCT, owned)
	file.save(_path)
