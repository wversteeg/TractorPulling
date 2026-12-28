# The advertising between events: none in a player's first three events, then
# one after every second event in the career's first class and after every
# event above it. Counted per player, over all their careers, and kept on
# the device. The events of a player who has the game without ads count too:
# with a purchase refunded, the ads start where they would have been. An ad is fetched before the event it may follow; without one
# (no internet, none on offer) the game goes on, and the next event's end
# tries again.
#
# Talks to AdMob through Poing Studios' Android library, which is only in a
# Google Play build that sells the game without ads (scripts/godot_export.sh
# --play): elsewhere there are none. Google is asked nothing before the
# first ad comes in sight. Then first whether the player's country asks for
# consent, and Google's own form asks the player, on the start screen only;
# no ad is fetched before that is settled.
class_name Ads
extends RefCounted

# Whether the privacy choice is offered may have changed.
signal changed

const PLUGIN := "PoingGodotAdMob" # not a text
const INTERSTITIAL := "PoingGodotAdMobInterstitialAd" # not a text
const CONSENT := "PoingGodotAdMobConsentInformation" # not a text
const FORMS := "PoingGodotAdMobUserMessagingPlatform" # not a text
const PLUGINS: Array[String] = [PLUGIN, INTERSTITIAL, CONSENT, FORMS]
# In project.godot: AdMob's number of the place an ad goes. Google's own test
# number until ours is there; its ads say "Test Ad" and pay nothing.
const UNIT_SETTING := "ads/after_event_unit"
const DEFAULT_PATH := "user://ads.cfg"
const SECTION := "ads"
const FREE_EVENTS := 3
const FIRST_CLASS_EVENTS := 2
# Google's consent status and privacy options status.
const CONSENT_NOT_REQUIRED := 1
const CONSENT_REQUIRED := 2
const CONSENT_OBTAINED := 3
const PRIVACY_REQUIRED := 2
# For players of 13 and up: nothing rated above teens.
const REQUEST_SETTINGS := {"max_ad_content_rating": "T"} # not a text
# Google takes an ad back an hour after it was fetched.
const FRESH_S := 55.0 * 60.0
const NO_AD := -1

# The events the player finished, and those since the last ad (or the free
# ones).
var events := 0
var events_since := 0
# The time [s], for how old an ad is; a test sets its own.
var clock := func() -> float: return Time.get_unix_time_from_system()

var _plugins: Dictionary = {}
var _unit := ""
var _path := ""
# Google's answer on consent came, in this launch.
var _consent_known := false
var _asking := false
# The consent form that waits for the start screen.
var _form := NO_AD
var _form_shows := false
var _started := false
var _starting := false
# The ad being fetched, and the one that can be shown, with its time.
var _loading := NO_AD
var _loaded := NO_AD
var _loaded_s := 0.0
# Where the player is: a form shows on the start screen only.
var _at_start := false
# The class of the event to come, as last prepared for.
var _first_class := true


# `plugins` are the library's singletons by name, {} for no ads; `path` the
# file that keeps the count, "" to keep none.
func _init(plugins: Dictionary, unit: String, path: String = DEFAULT_PATH) -> void:
	_plugins = plugins
	_unit = unit
	_path = path
	_read()
	if not available():
		return
	_connect(CONSENT, "on_consent_info_updated_success", _on_consent)
	_connect(CONSENT, "on_consent_info_updated_failure", func(_error: Dictionary) -> void:
		_on_consent())
	_connect(FORMS, "on_consent_form_load_success_listener", _on_form)
	_connect(FORMS, "on_consent_form_load_failure_listener", func(_error: Dictionary) -> void:
		_asking = false)
	_connect(FORMS, "on_consent_form_dismissed", func(_form_uid: int, _error: Dictionary) -> void:
		_form_shows = false
		changed.emit()
		_fetch())
	_connect(FORMS, "on_privacy_options_form_dismissed_listener", _on_privacy_changed)
	_connect(PLUGIN, "on_initialization_complete", func(_status: Dictionary) -> void:
		_started = true
		_fetch())
	_connect(INTERSTITIAL, "on_interstitial_ad_loaded", _on_loaded)
	_connect(INTERSTITIAL, "on_interstitial_ad_failed_to_load",
			func(uid: int, _error: Dictionary) -> void:
				if uid == _loading:
					_loading = NO_AD)
	_connect(INTERSTITIAL, "on_interstitial_ad_showed_full_screen_content",
			func(_uid: int) -> void:
				events_since = 0
				_write())
	# The start screen came before the ad, so the next one is prepared here.
	_connect(INTERSTITIAL, "on_interstitial_ad_dismissed_full_screen_content",
			func(_uid: int) -> void: prepare(_first_class, _at_start))
	_connect(INTERSTITIAL, "on_interstitial_ad_failed_to_show_full_screen_content",
			func(_uid: int, _error: Dictionary) -> void: prepare(_first_class, _at_start))


# As this build has it: the library if it is there.
static func for_this_build() -> Ads:
	var found := {}
	for name in PLUGINS:
		if Engine.has_singleton(name):
			found[name] = Engine.get_singleton(name)
	return Ads.new(found, str(ProjectSettings.get_setting(UNIT_SETTING, "")))


func available() -> bool:
	return _plugins.size() == PLUGINS.size()


# An event's end counted, in a build that has ads.
func count_event() -> void:
	if not available():
		return
	events += 1
	if events > FREE_EVENTS:
		events_since += 1
	_write()


# Whether an ad is due now, or `ahead` events from now, in the career's first
# class or above it.
func due(first_class: bool, ahead: int = 0) -> bool:
	var since := events_since + mini(ahead, maxi(events + ahead - FREE_EVENTS, 0))
	return since >= (FIRST_CLASS_EVENTS if first_class else 1)


# Gets an ad ready if one is due after the event to come; `at_start` on the
# start screen, where the consent form may show.
func prepare(first_class: bool, at_start: bool) -> void:
	_at_start = at_start
	_first_class = first_class
	if not available() or not due(first_class, 1):
		return
	if not _consent_known:
		if not _asking:
			_asking = true
			_plugins[CONSENT].call("update", {})
		return
	_go_on()


# The start screen left: a form that comes now waits for the next time.
func leave_start() -> void:
	_at_start = false


# Shows the ad over the game if one is due and there: whether it does.
func show(first_class: bool) -> bool:
	if not available() or not due(first_class) or not _has_fresh():
		return false
	var ad := _loaded
	_loaded = NO_AD
	_plugins[INTERSTITIAL].call("show", ad)
	return true


# The player's country lets them change their choice on ads, any time.
func has_privacy_choice() -> bool:
	return available() and int(_plugins[CONSENT].call(
			"get_privacy_options_requirement_status")) == PRIVACY_REQUIRED # not a text


# Google's form again, to change that choice.
func show_privacy_choice() -> void:
	if has_privacy_choice():
		_plugins[FORMS].call("show_privacy_options_form") # not a text


func _connect(plugin: String, signal_name: String, to: Callable) -> void:
	(_plugins[plugin] as Object).connect(signal_name, to)


# Without an answer (no internet) an earlier launch's still holds.
func _on_consent() -> void:
	_asking = false
	_consent_known = _consent() != 0
	changed.emit()
	if _consent_known:
		_go_on()


func _consent() -> int:
	return int(_plugins[CONSENT].call("get_consent_status")) # not a text


# From consent to an ad: the next step that is open.
func _go_on() -> void:
	if _consent() != CONSENT_REQUIRED:
		_fetch()
	elif _form != NO_AD:
		_show_form()
	elif not _asking and not _form_shows \
			and bool(_plugins[CONSENT].call("get_is_consent_form_available")): # not a text
		_asking = true
		_plugins[FORMS].call("load_consent_form") # not a text


func _on_form(uid: int) -> void:
	_asking = false
	_form = uid
	_show_form()


func _show_form() -> void:
	if not _at_start:
		return
	_form_shows = true
	_plugins[FORMS].call("show", _form)
	_form = NO_AD


# Fetches an ad, Google's library started first; not without consent.
func _fetch() -> void:
	if _consent() not in [CONSENT_NOT_REQUIRED, CONSENT_OBTAINED]:
		return
	if not _started:
		if not _starting:
			_starting = true
			_plugins[PLUGIN].call("set_request_configuration", REQUEST_SETTINGS, # not a text
					PackedStringArray())
			_plugins[PLUGIN].call("initialize")
		return
	if _loading != NO_AD or _has_fresh():
		return
	_drop()
	_loading = int(_plugins[INTERSTITIAL].call("create"))
	_plugins[INTERSTITIAL].call("load", _unit, {"extras": {}, "mediation_extras": {}},
			PackedStringArray(), _loading)


func _on_loaded(uid: int) -> void:
	if uid != _loading:
		_plugins[INTERSTITIAL].call("destroy", uid)
		return
	_loading = NO_AD
	_loaded = uid
	_loaded_s = clock.call()


# Lets go of the ad that is there: the library keeps one until it is shown.
func _drop() -> void:
	if _loaded != NO_AD:
		_plugins[INTERSTITIAL].call("destroy", _loaded)
		_loaded = NO_AD


func _has_fresh() -> bool:
	return _loaded != NO_AD and float(clock.call()) - _loaded_s < FRESH_S


# An ad fetched under the old choice is not shown.
func _on_privacy_changed(_error: Dictionary) -> void:
	_loading = NO_AD
	_drop()
	changed.emit()
	_fetch()


func _read() -> void:
	var file := ConfigFile.new()
	if not _path.is_empty() and file.load(_path) == OK:
		events = int(file.get_value(SECTION, "events", 0))
		events_since = int(file.get_value(SECTION, "events_since", 0)) # not a text


func _write() -> void:
	if _path.is_empty():
		return
	var file := ConfigFile.new()
	file.set_value(SECTION, "events", events)
	file.set_value(SECTION, "events_since", events_since) # not a text
	file.save(_path)
