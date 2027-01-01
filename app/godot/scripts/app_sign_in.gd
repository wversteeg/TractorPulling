# Signing in with Google in the app on a phone: Google's page opens in the
# phone's own browser (Google allows no other), and a button there brings
# the player back to the game, with the answer.
#
# Google only sends an answer to the web game's address, which sees by the
# `state` that it is for the app and shows that button (web/signed_in.html).
# It opens a link of the app's own, which Android gives to this app only
# (tools/godot/app_link puts the link in the app's manifest).
class_name AppSignIn
extends GoogleSignIn

const WEB_GAME := "https://wversteeg.github.io/TractorPulling/"
# Marks a `state` as the app's, to answer by its link.
const APP_STATE := "app.link.%s"
const LINK := "tractorpulling://sign-in?"  # not a text
# What was asked: Android may end the game behind the browser.
const DEFAULT_PATH := "user://sign_in.json"

# Opens a page in the phone's browser, and the link the app was last opened
# by ("" none); the tests stand in for both.
var open_page := func(page: String) -> Error: return OS.shell_open(page)
var opened_by := _opened_by

var _path := DEFAULT_PATH
var _state_mark := APP_STATE
# As GoogleSignIn keeps it; {} nothing.
var _asked := {}


func _init(path: String = DEFAULT_PATH) -> void:
	_path = path


func ask(client_id: String, deletes: String = "") -> bool:
	var state := _state_mark % random_text()
	_asked = {"state": state, "nonce": random_text(), "deletes": deletes,
			"at_s": Time.get_unix_time_from_system()}
	var file := FileAccess.open(_path, FileAccess.WRITE)
	if file != null:
		file.store_string(JSON.stringify(_asked))
		file.close()
	if open_page.call(address(client_id, WEB_GAME, state, _asked["nonce"])) != OK:
		give_up()
		return false
	return true


# At the launch: Android had ended the game, and the link started it again.
# Started another way, nothing is waited for any more.
func answer() -> Dictionary:
	var kept: Variant = JSON.parse_string(FileAccess.get_file_as_string(_path)) \
			if FileAccess.file_exists(_path) else null
	_asked = kept if kept is Dictionary else {}
	var out := poll()
	give_up()
	return out


func waiting() -> bool:
	return not _asked.is_empty()


func give_up() -> void:
	_asked = {}
	if FileAccess.file_exists(_path):
		DirAccess.remove_absolute(_path)


func poll() -> Dictionary:
	if not waiting():
		return {}
	var now_s := Time.get_unix_time_from_system()
	var link := String(opened_by.call())
	var found := parse(link.trim_prefix(LINK)) if link.begins_with(LINK) else {}
	# Another's link, or that of an earlier time.
	if found.get("state") != _asked.get("state"):
		if now_s - float(_asked.get("at_s", 0.0)) <= ANSWER_WITHIN_S:
			return {}
		found = {}
	var out := answer_to(found, _asked, now_s) if not found.is_empty() else {"error": ""}
	give_up()
	return out


static func _opened_by() -> String:
	if not Engine.has_singleton("AndroidRuntime"):  # not a text
		return ""
	var activity: Object = Engine.get_singleton("AndroidRuntime").call("getActivity")  # not a text
	var intent: Object = activity.call("getIntent") if activity != null else null  # not a text
	var link: Variant = intent.call("getDataString") if intent != null else null  # not a text
	return link if link is String else ""
