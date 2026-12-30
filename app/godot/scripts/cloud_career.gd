# The player's career kept online, for who signs in with Google: on any
# device, and when a browser clears what it keeps. The device's own save
# stays the one the game plays from, so it works the same without internet.
#
# Firebase keeps it, asked over plain HTTPS (no SDK, so the same on every
# platform): Firebase Authentication makes an account of Google's answer,
# and Firestore has one document an account, careers/<user>, with the save
# as the game writes it. Who may read and write it: firebase/firestore.rules.
#
# Never written over unseen: a write says which version it replaces, and
# where both the device's and the online career went on, the player picks.
class_name CloudCareer
extends Node

# The account or how its career stands changed.
signal changed
# The online career is another than the device's: found() has it, and it
# waits for take_found() or keep_own().
signal career_found
# At the launch: the player comes back from Google's page.
signal came_back

enum State {
	SIGNED_OUT,
	WORKING, # Asking or sending.
	KEPT, # Online as on the device.
	OFFLINE, # No answer: tried again later.
	FOUND, # Another career is online.
	REFUSED, # Something is wrong that waiting does not solve: `message`.
}

const SECTION := "account"
const API_KEY_SETTING := "cloud/firebase_api_key"
const PROJECT_SETTING := "cloud/firebase_project_id"
const CLIENT_SETTING := "cloud/google_client_id"
const DEFAULT_PATH := "user://account.cfg"
const ACCOUNTS := "https://identitytoolkit.googleapis.com/v1/accounts:%s?key=%s"
const TOKENS := "https://securetoken.googleapis.com/v1/token?key=%s"
const FIRESTORE := "https://firestore.googleapis.com/v1/"
# In the project (%s): all documents, and a player's career (%s, their id).
const DOCUMENTS := "projects/%s/databases/(default)/documents"
const DOCUMENT := DOCUMENTS + "/careers/%s"
const JSON_HEADER := "Content-Type: application/json"  # not a text
const FORM_HEADER := "Content-Type: application/x-www-form-urlencoded"  # not a text
const TIMEOUT_S := 20.0
# Several saves in a row (a round in the garage) are sent as one.
const SEND_AFTER_S := 5.0
const TRY_AGAIN_S := 60.0
# A token is renewed this long before it ends [s].
const TOKEN_MARGIN_S := 120.0
# How often a write that someone was ahead of looks again.
const TRIES := 3
const SIGN_IN_FAILED := "Signing in did not work. Try again."
const SIGN_IN_AGAIN := "Google asks you to sign in again."
const NOT_ALLOWED := "The online career cannot be reached. The game goes on with the one here."
const NEWER := "Your online career is from a newer version of the game. Close every tab of the game and open it again."
const DELETE_AGAIN := "To delete the account, Google asks you to sign in again first. Your online career is deleted already."
const NO_INTERNET := "No answer: is there internet? Try again."

var state := State.SIGNED_OUT
# What went wrong, for the player, in English; "" nothing.
var message := ""
var email := ""
# Sends a request: (method, url, headers, body) -> [the HTTP code (0 without
# an answer), the answer]. The tests stand in for it.
var send := _send
var sign_in_page: GoogleSignIn = GoogleSignIn.new()

var _api_key := ""
var _project := ""
var _client_id := ""
var _path := ""
var _user := ""
var _refresh_token := ""
var _token := ""
var _token_until_s := 0.0
# The online career's version when it was last the device's too, and that
# career (its hash); "" never.
var _synced_version := ""
var _synced_hash := ""
# The same career as the launch wrote it again (launched()).
var _same_hash := ""
# The online version was looked at since the launch.
var _looked := false
# The device's career, to send; whether the player has done nothing in it.
var _own := ""
var _own_is_new := true
var _to_send := false
var _busy := false
# {"text", "version", "saved_at"}
var _found := {}
var _timer := Timer.new()


# As project.godot has it: without a Firebase project there, or outside a
# browser (for now), there is no signing in.
static func for_this_build() -> CloudCareer:
	var cloud := CloudCareer.new()
	if OS.has_feature("web"):  # not a text
		cloud.set_up(String(ProjectSettings.get_setting(API_KEY_SETTING, "")),
				String(ProjectSettings.get_setting(PROJECT_SETTING, "")),
				String(ProjectSettings.get_setting(CLIENT_SETTING, "")), DEFAULT_PATH)
	return cloud


func set_up(api_key: String, project: String, client_id: String, path: String) -> void:
	_api_key = api_key
	_project = project
	_client_id = client_id
	_path = path


func _ready() -> void:
	_timer.one_shot = true
	_timer.timeout.connect(func() -> void: _work())
	add_child(_timer)


# Whether this build can keep a career online.
func available() -> bool:
	return not (_api_key.is_empty() or _project.is_empty() or _client_id.is_empty())


func signed_in() -> bool:
	return not _refresh_token.is_empty()


# The file the account is kept in, for BrowserCopy.
func account_path() -> String:
	return _path if available() else ""


func sign_in() -> void:
	sign_in_page.ask(_client_id)


# At the launch: the account kept, or the one Google's page just answered
# with. `before` is the save as the launch found it and `after` as it is
# now: the launch itself may begin a new season, which is nothing the player
# did.
func launched(before: String, after: String, is_new: bool) -> void:
	if not available():
		return
	_read()
	if not before.is_empty() and before.sha256_text() == _synced_hash:
		_same_hash = after.sha256_text()
	_own = after
	_own_is_new = is_new
	var answer := sign_in_page.answer()
	if not answer.is_empty():
		came_back.emit()
		if String(answer.get("token", "")).is_empty():
			# Turned back on Google's page: nothing went wrong.
			message = "" if answer.get("error") == "access_denied" else SIGN_IN_FAILED
			changed.emit()
		else:
			await _enter(answer["token"])
	if signed_in():
		_to_send = true
		_work()


# The career saved on the device: sent a little later. `is_new` as in
# launched().
func saved(text: String, is_new: bool) -> void:
	_own = text
	_own_is_new = is_new
	if signed_in():
		_to_send = true
		if is_inside_tree() and state != State.FOUND:
			_timer.start(SEND_AFTER_S)


# Sends or asks now, as when the player looks.
func try_now() -> void:
	if signed_in() and state != State.FOUND:
		_to_send = true
		_work()


# The other career that is online: {"text", "saved_at"}, {} none.
func found() -> Dictionary:
	return _found


# Whether the device's career has nothing the online one lacks: as it was
# last online, or a new one nobody played.
func may_take_found() -> bool:
	return _own_is_new or _own.is_empty() \
			or _own.sha256_text() in [_synced_hash, _same_hash]


# The online career is the device's from now on; the caller plays on with
# found()'s text.
func take_found() -> void:
	_own = _found["text"]
	_own_is_new = false
	_synced(_found["version"], _own)
	_found = {}
	_to_send = false
	_set_state(State.KEPT)


# The device's career replaces the one found.
func keep_own() -> void:
	_synced(_found["version"], "")
	_found = {}
	_to_send = true
	_set_state(State.WORKING)
	_work()


# The game cannot read the online career: it stays as it is, and nothing is
# sent until the next launch.
func refuse_found() -> void:
	_found = {}
	_timer.stop()
	_set_state(State.REFUSED, NEWER)


# The career stays, here and online.
func sign_out() -> void:
	_forget()
	_set_state(State.SIGNED_OUT)


# The online career and then the account, for good; the device keeps its own.
func delete_account() -> void:
	if _busy or not signed_in():
		return
	_busy = true
	_timer.stop()
	_set_state(State.WORKING)
	var token := await _fresh_token()
	if not token.is_empty():
		var gone: Array = await send.call(HTTPClient.METHOD_DELETE, FIRESTORE + DOCUMENT % [_project, _user],
				_headers(token), "")
		if gone[0] == HTTPClient.RESPONSE_OK:
			var answer: Array = await _account_call("delete", {"idToken": token})  # not a text
			var why := _why(answer[1])
			_forget()
			# Google wants a recent sign-in for this.
			_set_state(State.SIGNED_OUT, "" if answer[0] == HTTPClient.RESPONSE_OK
					or why == "USER_NOT_FOUND" else DELETE_AGAIN)  # not a text
		else:
			_set_state(State.OFFLINE, NO_INTERNET)
	elif signed_in():
		_set_state(State.OFFLINE, NO_INTERNET)
	_busy = false


# ---------------------------------------------------------------- at work


# Google's token for an account of the game's.
func _enter(google_token: String) -> void:
	_set_state(State.WORKING)
	var answer: Array = await _account_call("signInWithIdp", {  # not a text
			"postBody": "id_token=%s&providerId=google.com" % google_token.uri_encode(),  # not a text
			"requestUri": "http://localhost", "returnSecureToken": true})  # not a text
	var who: Dictionary = answer[1]
	if answer[0] != HTTPClient.RESPONSE_OK or not who.has("refreshToken") or not who.has("localId"):  # not a text
		_set_state(State.OFFLINE if signed_in() else State.SIGNED_OUT, SIGN_IN_FAILED)
		return
	if String(who["localId"]) != _user:  # not a text
		_forget()
	_user = String(who["localId"])  # not a text
	_refresh_token = String(who["refreshToken"])  # not a text
	email = String(who.get("email", ""))
	_keep_token(String(who.get("idToken", "")), float(who.get("expiresIn", 0)))  # not a text
	_write()


# Until the device's career is online, another is found or there is no
# answer.
func _work() -> void:
	if _busy or not signed_in() or state in [State.FOUND, State.REFUSED]:
		return
	_busy = true
	_timer.stop()
	var tries := TRIES
	while _to_send and signed_in() and tries > 0:
		_to_send = false
		if not _looked or _synced_version.is_empty():
			_set_state(State.WORKING)
			if not await _look():
				break
		if _own.is_empty() or _own.sha256_text() == _synced_hash:
			_set_state(State.KEPT)
			continue
		_set_state(State.WORKING)
		if not await _put():
			break
		# Someone was ahead of it: look again.
		if _to_send and not _looked:
			tries -= 1
	_busy = false
	if tries <= 0:
		_no_answer()


# Looks at the online career; true to go on and send the device's.
func _look() -> bool:
	var token := await _fresh_token()
	if token.is_empty():
		return false
	var answer: Array = await send.call(HTTPClient.METHOD_GET, FIRESTORE + DOCUMENT % [_project, _user],
			_headers(token), "")
	if answer[0] == HTTPClient.RESPONSE_NOT_FOUND:
		_looked = true
		_synced("", "")
		return true
	if answer[0] != HTTPClient.RESPONSE_OK:
		return _failed(answer[0])
	var document: Dictionary = answer[1]
	var version := String(document.get("updateTime", ""))  # not a text
	var fields: Dictionary = document.get("fields", {})
	var text := String((fields.get("save", {}) as Dictionary).get("stringValue", ""))  # not a text
	_looked = true
	if version == _synced_version:
		return true
	if text == _own:
		_synced(version, text)
		return true
	_found = {"text": text, "version": version, "saved_at": version}
	_set_state(State.FOUND)
	career_found.emit()
	return false


# Sends the device's career in place of the version it goes on from; false
# without an answer.
func _put() -> bool:
	var token := await _fresh_token()
	if token.is_empty():
		return false
	var sent := _own
	var replaces := {"exists": false} if _synced_version.is_empty() \
			else {"updateTime": _synced_version}  # not a text
	var write := {"update": {"name": DOCUMENT % [_project, _user],
			"fields": {"save": {"stringValue": sent}}}, "currentDocument": replaces}  # not a text
	var answer: Array = await send.call(HTTPClient.METHOD_POST,
			FIRESTORE + DOCUMENTS % _project + ":commit", _headers(token),
			JSON.stringify({"writes": [write]}))
	if answer[0] == HTTPClient.RESPONSE_OK:
		var written: Array = (answer[1] as Dictionary).get("writeResults", [{}])  # not a text
		_synced(String((written[0] as Dictionary).get("updateTime", "")), sent)  # not a text
		_to_send = _to_send or _own != sent
		_set_state(State.KEPT)
		return true
	if answer[0] in [HTTPClient.RESPONSE_CONFLICT, HTTPClient.RESPONSE_NOT_FOUND] \
			or _why(answer[1]) == "FAILED_PRECONDITION":  # not a text
		_looked = false
		_to_send = true
		return true
	return _failed(answer[0])


func _failed(code: int) -> bool:
	_to_send = true
	if code in [HTTPClient.RESPONSE_FORBIDDEN, HTTPClient.RESPONSE_BAD_REQUEST]:
		_set_state(State.REFUSED, NOT_ALLOWED)
	else:
		if code == HTTPClient.RESPONSE_UNAUTHORIZED:
			_token = ""
		_no_answer()
	return false


func _no_answer() -> void:
	_to_send = true
	_set_state(State.OFFLINE)
	if is_inside_tree():
		_timer.start(TRY_AGAIN_S)


# A token to read and write with, renewed if need be; "" if there is none.
func _fresh_token() -> String:
	if not _token.is_empty() and Time.get_unix_time_from_system() < _token_until_s:
		return _token
	var answer: Array = await send.call(HTTPClient.METHOD_POST, TOKENS % _api_key,
			PackedStringArray([FORM_HEADER]),
			"grant_type=refresh_token&refresh_token=%s" % _refresh_token.uri_encode())
	var given: Dictionary = answer[1]
	if answer[0] == HTTPClient.RESPONSE_OK and given.has("id_token"):
		_refresh_token = String(given.get("refresh_token", _refresh_token))
		_keep_token(String(given["id_token"]), float(given.get("expires_in", 0)))
		_write()
		return _token
	if answer[0] == HTTPClient.RESPONSE_BAD_REQUEST:
		# The account was deleted, or its access taken back.
		_forget()
		_set_state(State.SIGNED_OUT, SIGN_IN_AGAIN)
	else:
		_no_answer()
	return ""


func _keep_token(token: String, lasts_s: float) -> void:
	_token = token
	_token_until_s = Time.get_unix_time_from_system() + lasts_s - TOKEN_MARGIN_S


func _account_call(what: String, body: Dictionary) -> Array:
	return await send.call(HTTPClient.METHOD_POST, ACCOUNTS % [what, _api_key],
			PackedStringArray([JSON_HEADER]), JSON.stringify(body))


static func _headers(token: String) -> PackedStringArray:
	return PackedStringArray([JSON_HEADER, "Authorization: Bearer %s" % token])  # not a text


# Google's name for what is wrong, "" none: Firestore's status, or
# Authentication's message.
static func _why(answer: Dictionary) -> String:
	var error: Variant = answer.get("error")
	if error is not Dictionary:
		return ""
	var status := String(error.get("status", ""))
	return status if not status in ["", "INVALID_ARGUMENT"] else String(error.get("message", ""))  # not a text


func _send(method: HTTPClient.Method, url: String, headers: PackedStringArray, body: String) -> Array:
	var request := HTTPRequest.new()
	request.timeout = TIMEOUT_S
	add_child(request)
	if request.request(url, headers, method, body) != OK:
		request.queue_free()
		return [0, {}]
	var done: Array = await request.request_completed
	request.queue_free()
	if done[0] != HTTPRequest.RESULT_SUCCESS:
		return [0, {}]
	var answer: Variant = JSON.parse_string((done[3] as PackedByteArray).get_string_from_utf8())
	return [done[1], answer if answer is Dictionary else {}]


func _set_state(next: State, why: String = "") -> void:
	state = next
	message = why
	changed.emit()


# ---------------------------------------------------------- kept on the device


func _synced(version: String, text: String) -> void:
	_synced_version = version
	_synced_hash = "" if text.is_empty() else text.sha256_text()
	_same_hash = ""
	_write()


func _forget() -> void:
	_user = ""
	email = ""
	_refresh_token = ""
	_token = ""
	_synced_version = ""
	_synced_hash = ""
	_same_hash = ""
	_looked = false
	_found = {}
	_to_send = false
	_timer.stop()
	_write()


func _read() -> void:
	var file := ConfigFile.new()
	if file.load(_path) != OK:
		return
	_user = String(file.get_value(SECTION, "user", ""))
	email = String(file.get_value(SECTION, "email", ""))
	_refresh_token = String(file.get_value(SECTION, "refresh_token", ""))
	_synced_version = String(file.get_value(SECTION, "version", ""))
	_synced_hash = String(file.get_value(SECTION, "hash", ""))


func _write() -> void:
	var file := ConfigFile.new()
	file.set_value(SECTION, "user", _user)
	file.set_value(SECTION, "email", email)
	file.set_value(SECTION, "refresh_token", _refresh_token)
	file.set_value(SECTION, "version", _synced_version)
	file.set_value(SECTION, "hash", _synced_hash)
	if file.save(_path) == OK:
		BrowserCopy.keep(_path)
	else:
		push_warning("cannot keep the account")
