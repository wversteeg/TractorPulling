# The shop with a stand-in for Google Play: the bag on the start screen, the
# price Google gives, a purchase paid, cancelled, still to be paid and given
# back, acknowledged as Google asks, kept for a launch without internet, a
# voucher's code sent to Google Play and found on coming back; and a build
# that includes the game without ads, or has no Google Play. The real
# plugin runs on a phone only. Exits non-zero if a check fails
# (scripts/godot_test.sh runs it).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/shop_test.gd
extends SceneTree

const TAP_FINGER := 1
const PATH := "user://shop_test_purchases.cfg"
const SETTINGS_PATH := "user://shop_test_settings.cfg"
const PRICE := "€ 15,00"
const TOKEN := "a token"
# Of Purchases' constants, as Google Play Billing numbers them.
const CANCELLED := 1
const NO_NETWORK := 12
const ALREADY_OWNED := 7


# The plugin as the game sees it; what it answers is the test's to say.
class FakeBilling:
	extends Object

	signal connected
	signal connect_error(code: int, debug: String)
	signal query_product_details_response(response: Dictionary)
	signal query_purchases_response(response: Dictionary)
	signal on_purchase_updated(response: Dictionary)

	var ready := false
	var purchases := []
	var bought: Array[PackedStringArray] = []
	var acknowledged: Array[String] = []

	func initPlugin() -> void:
		pass

	func startConnection() -> void:
		pass

	func isReady() -> bool:
		return ready

	func queryProductDetails(products: PackedStringArray, type: String) -> void:
		assert(type == "inapp")
		query_product_details_response.emit({"response_code": 0, "product_details": [{
			"product_id": products[0],
			"one_time_purchase_offer_details_list": [
				{"offer_id": "summer", "purchase_option_id": "buy", "formatted_price": "€ 9,00"},
				{"offer_id": null, "purchase_option_id": "buy", "formatted_price": PRICE}]}]})

	func queryPurchases(_type: String, _suspended: bool) -> void:
		query_purchases_response.emit({"response_code": 0, "purchases": purchases})

	func purchase(product: String, option: String, offer: String, _personal: bool) -> Dictionary:
		bought.append(PackedStringArray([product, option, offer]))
		return {"response_code": 0, "debug_message": ""}

	func acknowledgePurchase(token: String) -> void:
		acknowledged.append(token)

	func connect_now() -> void:
		ready = true
		connected.emit()


var _pull: Node
var _failures := 0
var _opened: Array[String] = []


func _initialize() -> void:
	_play.call_deferred()


func _play() -> void:
	_forget()
	_check_the_product()
	_check_kept()
	_check_codes()
	await _check_screen()
	await _check_included()
	_forget()
	print("shop test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _forget() -> void:
	for path: String in [PATH, SETTINGS_PATH]:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))


func _purchase(state: int, acknowledged: bool = false) -> Dictionary:
	return {"product_ids": PackedStringArray([Purchases.PRODUCT]), "purchase_state": state,
			"purchase_token": TOKEN, "is_acknowledged": acknowledged}


# One product, from no answer to bought and given back.
func _check_the_product() -> void:
	var google := FakeBilling.new()
	var shop := Purchases.new(google, false, PATH)
	_expect(shop.state == Purchases.State.CONNECTING and not shop.ad_free(), "asked at once")
	google.connect_error.emit(NO_NETWORK, "")
	_expect(shop.state == Purchases.State.UNAVAILABLE, "no answer: nothing to buy")
	shop.buy()
	_expect(google.bought.is_empty(), "and nothing bought")
	google.connect_now()
	_expect(shop.state == Purchases.State.READY and shop.price == PRICE,
			"the plain price, not a discount's: %s" % shop.price)
	shop.buy()
	_expect(google.bought == [PackedStringArray([Purchases.PRODUCT, "buy", ""])],
			"bought as offered: %s" % [google.bought])
	google.on_purchase_updated.emit({"response_code": CANCELLED})
	_expect(shop.state == Purchases.State.READY and shop.message.is_empty(), "cancelled: as it was")
	google.on_purchase_updated.emit({"response_code": NO_NETWORK})
	_expect(shop.state == Purchases.State.READY and not shop.message.is_empty(), "failed: said so")
	google.purchases = [_purchase(Purchases.PENDING_STATE)]
	google.on_purchase_updated.emit({"response_code": 0, "purchases": google.purchases})
	_expect(shop.state == Purchases.State.PENDING and not shop.ad_free()
			and google.acknowledged.is_empty(), "not paid yet: not theirs yet")
	google.purchases = [_purchase(Purchases.PURCHASED_STATE)]
	shop.refresh()
	_expect(shop.ad_free() and google.acknowledged == [TOKEN], "paid: theirs, acknowledged")
	google.purchases = [_purchase(Purchases.PURCHASED_STATE, true)]
	shop.refresh()
	_expect(shop.ad_free() and google.acknowledged.size() == 1, "acknowledged once")
	google.query_purchases_response.emit({"response_code": NO_NETWORK})
	_expect(shop.ad_free(), "no answer takes nothing away")
	google.purchases = []
	shop.refresh()
	_expect(shop.state == Purchases.State.READY and not shop.ad_free(), "given back: gone")
	# Bought on another phone meanwhile.
	google.purchases = [_purchase(Purchases.PURCHASED_STATE, true)]
	google.on_purchase_updated.emit({"response_code": ALREADY_OWNED})
	_expect(shop.ad_free(), "owned already: found")
	google.free()


# The last answer holds without internet; another one replaces it.
func _check_kept() -> void:
	var google := FakeBilling.new()
	var shop := Purchases.new(google, false, PATH)
	_expect(shop.ad_free(), "kept from the last launch")
	google.connect_error.emit(NO_NETWORK, "")
	_expect(shop.ad_free(), "and without internet")
	google.connect_now()
	_expect(shop.state == Purchases.State.READY, "until Google Play says it is not theirs")
	google.free()
	google = FakeBilling.new()
	_expect(not Purchases.new(google, false, PATH).ad_free(), "nor at the next launch")
	google.free()
	_expect(Purchases.new(null, false, PATH).state == Purchases.State.UNAVAILABLE,
			"no Google Play: nothing to buy")


func _check_codes() -> void:
	_expect(Purchases.redeem_url(" abcd-1234 efgh\n")
			== "https://play.google.com/redeem?code=ABCD1234EFGH", "a code typed over")
	_expect(Purchases.redeem_url("a&b=c/ü") == "https://play.google.com/redeem?code=ABC",
			"nothing but letters and digits in the page's address")
	_expect(Purchases.redeem_url(" - ").is_empty(), "no code")
	_expect(ShopScreen.lift(400.0, 720.0, 0.0) == 0.0 and ShopScreen.lift(200.0, 720.0, 400.0) == 0.0
			and is_equal_approx(ShopScreen.lift(500.0, 720.0, 400.0), 180.0 + ShopScreen.KEYBOARD_GAP),
			"the code's field above the phone's keyboard")


func _launch(purchases: Purchases, has_shop: bool = true) -> void:
	if _pull != null:
		_pull.queue_free()
		await _frames(1)
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	for path: String in ["save_path", "guide_path", "logs_dir"]:
		_pull.set(path, "")
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("career_path", "res://tests/data/practice_career.toml")
	_pull.set("purchases", purchases)
	_pull.set("has_shop", has_shop)
	_pull.set("open_page", func(url: String) -> Error:
		_opened.append(url)
		return OK)
	root.add_child(_pull)
	await _frames(3)


# The way in and out, buying, and a voucher redeemed in Google Play.
func _check_screen() -> void:
	var google := FakeBilling.new()
	var purchases := Purchases.new(google, false, PATH)
	google.connect_now()
	await _launch(purchases)
	var start: StartScreen = _pull.get("start_screen")
	var shop: ShopScreen = _pull.get("shop_screen")
	var bag := start.shop_button.get_global_rect()
	_expect(start.shop_button.is_visible_in_tree() and root.get_visible_rect().encloses(bag)
			and not bag.intersects(start.settings_button.get_global_rect())
			and not bag.intersects(start._panel.get_global_rect()),
			"the bag beside the start screen's panel: %s" % bag)
	_tap(start.shop_button)
	await _frames(2)
	_expect(shop.visible and not start.visible, "the shop from the start screen")
	for control: Control in [shop.buy_button, shop.code_field, shop.redeem_button]:
		_expect(control.is_visible_in_tree()
				and shop._panel.get_global_rect().encloses(control.get_global_rect()),
				"%s on the panel" % control)
	_expect(not shop.buy_button.disabled and shop.buy_button.text.contains(PRICE),
			"for sale at Google's price: %s" % shop.buy_button.text)
	# What stays is said before they pay, and still fits.
	_expect(not shop._about.text.contains("sponsors") or not Sponsors.all().is_empty(),
			"no word of sponsors without any")
	Sponsors.use("res://tests/data/sponsors/sponsors.cfg")
	shop.show_shop(purchases)
	await _frames(2)
	_expect(shop._about.text.contains("sponsors along the track and on the sled stay")
			and root.get_visible_rect().encloses(shop._panel.get_global_rect())
			and shop._panel.get_global_rect().encloses(shop.redeem_button.get_global_rect()),
			"the sponsors stay, said before buying: %s" % shop._about.text)
	Sponsors.use(Sponsors.LIST)
	_tap(shop.buy_button)
	_expect(google.bought.size() == 1, "bought by a tap")
	_tap(shop.redeem_button)
	_expect(_opened.is_empty() and not shop._message.text.is_empty(), "a code asked for first")
	shop.code_field.text = "abcd 1234"
	_tap(shop.redeem_button)
	_expect(_opened == ["https://play.google.com/redeem?code=ABCD1234"],
			"Google Play opened on the code: %s" % [_opened])
	# Redeemed there; back in the game.
	google.purchases = [_purchase(Purchases.PURCHASED_STATE)]
	_pull.notification(NOTIFICATION_APPLICATION_RESUMED)
	await _frames(2)
	_expect(purchases.ad_free() and google.acknowledged == [TOKEN] and shop.buy_button.disabled
			and not shop.code_field.visible, "found on coming back: theirs, nothing more to buy")
	_expect(bool(_pull.call("go_back")) and start.visible and not shop.visible,
			"the phone's back: the start screen")
	google.free()


# A build that includes it says so and sells nothing; no bag off Android.
func _check_included() -> void:
	await _launch(Purchases.new(null, true, PATH))
	var purchases: Purchases = _pull.get("purchases")
	var start: StartScreen = _pull.get("start_screen")
	var shop: ShopScreen = _pull.get("shop_screen")
	_expect(purchases.ad_free(), "without ads for everyone")
	_tap(start.shop_button)
	await _frames(2)
	_expect(shop.visible and shop.buy_button.disabled and not shop.redeem_button.visible
			and shop.buy_button.text == "Included", "nothing to buy in a build that includes it")
	_tap(shop.back_button)
	await _frames(2)
	_expect(start.visible, "Back: the start screen")
	await _launch(Purchases.new(null, false, PATH), false)
	_expect(not (_pull.get("start_screen") as StartScreen).shop_button.visible,
			"no shop where there is no Google Play")


func _tap(control: Control) -> void:
	var at := control.get_global_rect().get_center()
	for pressed: bool in [true, false]:
		var touch := InputEventScreenTouch.new()
		touch.index = TAP_FINGER
		touch.position = root.get_final_transform() * at
		touch.pressed = pressed
		Input.parse_input_event(touch)
		Input.flush_buffered_events()


func _frames(count: int) -> void:
	for i in count:
		await process_frame


func _expect(ok: bool, what: String) -> void:
	if not ok:
		_failures += 1
		printerr("FAILED: ", what)
