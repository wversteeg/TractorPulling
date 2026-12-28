# The advertising with a stand-in for AdMob: which events an ad follows, the
# consent asked first and on the start screen only, an ad fetched ahead and
# shown between an event's last board and the start screen, none without
# internet or for who has the game without ads, one an hour old not shown,
# and the privacy choice in the settings. The real library runs on a phone
# only. Exits non-zero if a check fails (scripts/godot_test.sh runs it).
#
#   godot --fixed-fps 60 --path app/godot --script res://tests/ads_test.gd
extends SceneTree

const PATH := "user://ads_test.cfg"
const SETTINGS_PATH := "user://ads_test_settings.cfg"
const UNIT := "a unit"
const HOUR_S := 3600.0


# The four parts of the library as the game sees them; what they answer is
# the test's to say.
class FakeMobileAds:
	extends Object

	signal on_initialization_complete(status: Dictionary)

	var settings := {}

	func set_request_configuration(configuration: Dictionary, _ids: PackedStringArray) -> void:
		settings = configuration

	func initialize() -> void:
		on_initialization_complete.emit({})


class FakeInterstitial:
	extends Object

	signal on_interstitial_ad_loaded(uid: int)
	signal on_interstitial_ad_failed_to_load(uid: int, error: Dictionary)
	signal on_interstitial_ad_showed_full_screen_content(uid: int)
	signal on_interstitial_ad_dismissed_full_screen_content(uid: int)
	signal on_interstitial_ad_failed_to_show_full_screen_content(uid: int, error: Dictionary)

	var online := true
	# A slow connection: the ad comes when the test says so.
	var slow := false
	var created := 0
	var units: Array[String] = []
	var shown: Array[int] = []
	# Whether an ad can be shown, and the ads let go of.
	var shows := true
	var destroyed: Array[int] = []

	func create() -> int:
		created += 1
		return created - 1

	func load(unit: String, _request: Dictionary, _keywords: PackedStringArray, uid: int) -> void:
		units.append(unit)
		if slow:
			return
		if online:
			on_interstitial_ad_loaded.emit(uid)
		else:
			on_interstitial_ad_failed_to_load.emit(uid, {})

	func show(uid: int) -> void:
		if not shows:
			on_interstitial_ad_failed_to_show_full_screen_content.emit(uid, {})
			return
		shown.append(uid)
		on_interstitial_ad_showed_full_screen_content.emit(uid)
		on_interstitial_ad_dismissed_full_screen_content.emit(uid)

	func destroy(uid: int) -> void:
		destroyed.append(uid)


class FakeConsent:
	extends Object

	signal on_consent_info_updated_success
	signal on_consent_info_updated_failure(error: Dictionary)

	var online := true
	var status := 0
	# What an update makes of the status.
	var answer := Ads.CONSENT_NOT_REQUIRED
	var privacy := 1
	var updates := 0

	func update(_parameters: Dictionary) -> void:
		updates += 1
		if online:
			if status != Ads.CONSENT_OBTAINED:
				status = answer
			on_consent_info_updated_success.emit()
		else:
			on_consent_info_updated_failure.emit({})

	func get_consent_status() -> int:
		return status

	func get_is_consent_form_available() -> bool:
		return true

	func get_privacy_options_requirement_status() -> int:
		return privacy


class FakeForms:
	extends Object

	signal on_consent_form_load_success_listener(uid: int)
	signal on_consent_form_load_failure_listener(error: Dictionary)
	signal on_consent_form_dismissed(uid: int, error: Dictionary)
	signal on_privacy_options_form_dismissed_listener(error: Dictionary)

	var loads := 0
	var shown := 0
	var privacy_shown := 0

	func load_consent_form() -> void:
		loads += 1

	func show(_uid: int) -> void:
		shown += 1

	func show_privacy_options_form() -> void:
		privacy_shown += 1


# AdMob's four parts, freed together.
class Google:
	extends RefCounted

	var mobile := FakeMobileAds.new()
	var interstitial := FakeInterstitial.new()
	var consent := FakeConsent.new()
	var forms := FakeForms.new()

	func plugins() -> Dictionary:
		return {Ads.PLUGIN: mobile, Ads.INTERSTITIAL: interstitial, Ads.CONSENT: consent,
				Ads.FORMS: forms}

	func done() -> void:
		for part: Object in plugins().values():
			part.free()


var _pull: Node
var _failures := 0


func _initialize() -> void:
	_play.call_deferred()


func _play() -> void:
	_forget()
	_check_rhythm()
	_check_kept()
	_check_offline()
	_check_old()
	_check_next()
	_check_consent()
	_check_privacy()
	await _check_event(false)
	await _check_event(true)
	_forget()
	print("ads test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _forget() -> void:
	for path: String in [PATH, SETTINGS_PATH]:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))


# One event: the start screen before it, its end, and on to the next.
# Whether an ad followed.
func _event(ads: Ads, first_class: bool) -> bool:
	ads.prepare(first_class, true)
	ads.leave_start()
	ads.prepare(first_class, false)
	ads.count_event()
	return ads.show(first_class)


func _check_rhythm() -> void:
	var google := Google.new()
	var ads := Ads.new(google.plugins(), UNIT, "")
	var followed: Array[int] = []
	for number in range(1, 10):
		if _event(ads, true):
			followed.append(number)
		if number == 3:
			_expect(google.consent.updates == 0 and google.interstitial.created == 0,
					"Google asked nothing before an ad is in sight")
	_expect(followed == [5, 7, 9], "the first class, after events %s" % [followed])
	followed.clear()
	for number in range(10, 13):
		if _event(ads, false):
			followed.append(number)
	_expect(followed == [10, 11, 12], "above it, after events %s" % [followed])
	_expect(google.interstitial.units[0] == UNIT and google.consent.updates == 1
			and google.mobile.settings.get("max_ad_content_rating") == "T",
			"our place for an ad, consent looked up once, ads for teens")
	google.done()
	# A player who climbs at once: every event from the fourth.
	google = Google.new()
	ads = Ads.new(google.plugins(), UNIT, "")
	followed.clear()
	for number in range(1, 6):
		if _event(ads, false):
			followed.append(number)
	_expect(followed == [4, 5], "three free events in any class: %s" % [followed])
	google.done()


# The free events are a player's, not a launch's.
func _check_kept() -> void:
	var google := Google.new()
	var ads := Ads.new(google.plugins(), UNIT, PATH)
	for i in 4:
		_event(ads, true)
	ads = null
	google.done()
	google = Google.new()
	ads = Ads.new(google.plugins(), UNIT, PATH)
	_expect(ads.events == 4 and _event(ads, true), "the count kept for the next launch")
	google.done()
	var none := Ads.new({}, UNIT, PATH)
	none.count_event()
	_expect(none.events == 5 and not none.show(false) and not none.has_privacy_choice(),
			"a build without the library: nothing")


# Without internet the game goes on, and the ad comes an event later.
func _check_offline() -> void:
	var google := Google.new()
	var ads := Ads.new(google.plugins(), UNIT, "")
	google.consent.online = false
	google.interstitial.online = false
	for i in 5:
		_expect(not _event(ads, true), "no internet: no ad after event %d" % (i + 1))
	_expect(google.interstitial.created == 0, "nor one asked for, consent unknown")
	google.consent.online = true
	_expect(not _event(ads, true), "none to be had")
	google.interstitial.online = true
	_expect(_event(ads, true) and google.interstitial.shown.size() == 1, "one once there is")
	_expect(not _event(ads, true), "and not two for the missed")
	google.done()


func _check_old() -> void:
	var google := Google.new()
	var ads := Ads.new(google.plugins(), UNIT, "")
	var now := [0.0]
	ads.clock = func() -> float: return now[0]
	ads.events = 4
	ads.events_since = 1
	ads.prepare(true, true)
	ads.count_event()
	now[0] = HOUR_S
	_expect(not ads.show(true), "an ad an hour old is not shown")
	ads.prepare(true, true)
	_expect(google.interstitial.destroyed == [0], "but let go of")
	_expect(google.interstitial.created == 2 and ads.show(true), "and a new one is")
	google.done()


# The game goes to the start screen, then shows the ad over it: the ad after
# the event to come is fetched once that one is closed, not at its end.
func _check_next() -> void:
	for first_class: bool in [false, true]:
		var google := Google.new()
		var ads := Ads.new(google.plugins(), UNIT, "")
		ads.events = 5
		ads.events_since = 2
		ads.prepare(first_class, true)
		_expect(ads.show(first_class), "an ad")
		_expect(google.interstitial.created == (1 if first_class else 2),
				"the next one fetched at once, if the next event has one: %d made"
				% google.interstitial.created)
		google.done()
	# One that would not show: another for the next time, still due.
	var google := Google.new()
	google.interstitial.shows = false
	var ads := Ads.new(google.plugins(), UNIT, "")
	ads.events = 5
	ads.events_since = 2
	ads.prepare(true, true)
	ads.show(true)
	_expect(google.interstitial.created == 2 and ads.due(true), "another after one that failed")
	google.done()


# Where Google asks for consent: its form, on the start screen, first.
func _check_consent() -> void:
	var google := Google.new()
	google.consent.answer = Ads.CONSENT_REQUIRED
	var ads := Ads.new(google.plugins(), UNIT, "")
	ads.events = 4
	ads.events_since = 1
	ads.prepare(true, true)
	ads.prepare(true, true)
	_expect(google.forms.loads == 1 and google.interstitial.created == 0, "the form fetched once")
	ads.leave_start()
	google.forms.on_consent_form_load_success_listener.emit(0)
	_expect(google.forms.shown == 0, "not over a pull")
	ads.prepare(true, false)
	_expect(google.forms.shown == 0, "nor over the results")
	ads.prepare(true, true)
	_expect(google.forms.shown == 1 and google.interstitial.created == 0,
			"on the start screen, no ad before the answer")
	google.consent.status = Ads.CONSENT_OBTAINED
	google.forms.on_consent_form_dismissed.emit(0, {})
	_expect(google.interstitial.created == 1, "answered: an ad fetched")
	google.done()
	# Closed without an answer: none, and asked again next time.
	google = Google.new()
	google.consent.answer = Ads.CONSENT_REQUIRED
	ads = Ads.new(google.plugins(), UNIT, "")
	ads.events = 4
	ads.events_since = 1
	ads.prepare(true, true)
	google.forms.on_consent_form_load_success_listener.emit(0)
	google.forms.on_consent_form_dismissed.emit(0, {})
	_expect(google.interstitial.created == 0, "no answer: no ad")
	ads.prepare(true, true)
	_expect(google.forms.loads == 2, "asked again")
	google.done()


func _check_privacy() -> void:
	var google := Google.new()
	var ads := Ads.new(google.plugins(), UNIT, "")
	_expect(not ads.has_privacy_choice(), "no choice where none is asked for")
	google.consent.privacy = Ads.PRIVACY_REQUIRED
	ads.events = 4
	ads.events_since = 1
	ads.prepare(true, true)
	ads.show_privacy_choice()
	_expect(google.forms.privacy_shown == 1, "Google's form again")
	google.forms.on_privacy_options_form_dismissed_listener.emit({})
	_expect(google.interstitial.created == 2 and google.interstitial.destroyed == [0],
			"the ad fetched under the old choice dropped")
	google.done()
	# One still on its way at the new choice is let go of as it comes.
	google = Google.new()
	google.interstitial.slow = true
	ads = Ads.new(google.plugins(), UNIT, "")
	ads.events = 5
	ads.events_since = 2
	ads.prepare(true, true)
	google.forms.on_privacy_options_form_dismissed_listener.emit({})
	google.interstitial.on_interstitial_ad_loaded.emit(0)
	_expect(google.interstitial.created == 2 and google.interstitial.destroyed == [0]
			and not ads.show(true), "also one that comes later")
	google.interstitial.on_interstitial_ad_loaded.emit(1)
	_expect(ads.show(true) and google.interstitial.shown == [1], "the new choice's is shown")
	google.done()


# In the game: over the start screen after an event's last board, or never
# for who has the game without ads.
func _check_event(ad_free: bool) -> void:
	var google := Google.new()
	google.consent.privacy = Ads.PRIVACY_REQUIRED
	var ads := Ads.new(google.plugins(), UNIT, "")
	ads.events = 4
	ads.events_since = 1
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	for path: String in ["save_path", "guide_path", "logs_dir"]:
		_pull.set(path, "")
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("career_path", "res://tests/data/practice_career.toml")
	_pull.set("purchases", Purchases.new(null, ad_free, ""))
	_pull.set("ads", ads)
	root.add_child(_pull)
	await _frames(3)
	var screens: Dictionary = _pull.Screen
	var board: BoardScreen = _pull.get("board")
	_expect(bool(_pull.call("_in_first_class")), "the career starts in its first class")
	_expect(google.interstitial.created == (0 if ad_free else 1), "fetched before the event")
	# The settings hold the privacy choice, while there are ads.
	_pull.call("_show_settings")
	var settings: SettingsScreen = _pull.get("settings_screen")
	_expect(settings.privacy_button.visible != ad_free, "the privacy choice in the settings")
	if not ad_free:
		settings.privacy_button.tapped.emit()
		_expect(google.forms.privacy_shown == 1, "opens Google's form")
	_pull.call("show_start")
	# The player leaves the event; the rivals pull it to its end.
	_pull.call("_set_screen", screens.EVENT)
	var event: TractorPullEvent = _pull.get("event")
	for i in 6000:
		match str(event.get_event().get("turn", "")):
			"player_pull":
				_pull.call("_start_event_pull")
				_pull.call("_leave")
			"finished":
				break
		await process_frame
	board.first_tapped.emit()
	_expect(_pull.get("screen") == screens.EVENT_END, "the event's results")
	board.first_tapped.emit()
	_expect(_pull.get("screen") == screens.SEASON and google.interstitial.shown.is_empty(),
			"no ad over the boards")
	board.first_tapped.emit()
	_expect(_pull.get("screen") == screens.START, "on to the start screen")
	_expect(google.interstitial.shown.size() == (0 if ad_free else 1),
			"an ad over it: %s" % [google.interstitial.shown])
	_expect(ads.events == 5, "one event counted")
	_pull.queue_free()
	await _frames(2)
	google.done()


func _frames(count: int) -> void:
	for i in count:
		await process_frame


func _expect(ok: bool, what: String) -> void:
	if not ok:
		_failures += 1
		printerr("FAILED: ", what)
