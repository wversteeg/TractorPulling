# The career kept online (CloudCareer), with a stand-in for Google's page
# and for Firebase: signing in, sending the career, playing on elsewhere, a
# career on both sides, no internet, signing out and deleting the account;
# in the game and on its own. With "--emulator" after `--` the same is
# asked of Firebase's own emulator, on this machine, with the rules in
# firebase/ (scripts/firebase_test.sh).
# Exits non-zero if a check fails (scripts/godot_test.sh runs it).
#
#   godot --headless --fixed-fps 60 --path app/godot --script res://tests/cloud_test.gd
extends SceneTree

const SETTINGS_PATH := "user://cloud_test_settings.cfg"
const SAVE_PATH := "user://cloud_test_season.toml"
const ACCOUNT_PATH := "user://cloud_test_account.cfg"
const PROJECT := "demo-tractor-pulling"
const SEED := 2026
const EMAIL := "piet@example.com"
const AUTH_EMULATOR := "http://127.0.0.1:9099/"
const FIRESTORE_EMULATOR := "http://127.0.0.1:8085/"


# Google's page: what it answered at this launch.
class FakePage extends GoogleSignIn:
	var answers := {}
	var asked := 0
	var deletes := ""

	func ask(_client_id: String, for_account: String = "") -> bool:
		asked += 1
		deletes = for_account
		return true

	func answer() -> Dictionary:
		var now := answers
		answers = {}
		return now


# Firebase, as far as the game asks it.
class FakeFirebase:
	var online := true
	var save := ""
	var version := 0
	var account := true
	# Who Google's page has signed in.
	var user := "user1"
	# The token it takes: others have ended.
	var token := "token"
	# Why a token is not renewed, "" it is.
	var renewal_error := ""
	var deleted: Array[String] = []
	# Why an account is not deleted, "" it is.
	var delete_error := ""
	var writes := 0
	# Called once, before the next write: someone else is ahead of it.
	var before_write := Callable()

	func stamp() -> String:
		return "2026-12-30T10:00:%02d.000000Z" % version

	func document() -> Dictionary:
		return {"fields": {"save": {"stringValue": save}}, "updateTime": stamp()}

	func put(text: String) -> void:
		save = text
		version += 1

	func send(method: HTTPClient.Method, url: String, headers: PackedStringArray, body: String) -> Array:
		await Engine.get_main_loop().process_frame
		if not online:
			return [0, {}]
		if url.contains("signInWithIdp"):
			var is_new := user != "user1" or not account
			account = account or user == "user1"
			return [200, {"localId": user, "email": EMAIL, "idToken": token, "isNewUser": is_new,
					"refreshToken": "refresh", "expiresIn": "3600"}]
		if url.contains("securetoken"):
			if not renewal_error.is_empty():
				return [400, {"error": {"message": renewal_error, "status": "INVALID_ARGUMENT"}}]
			return [200, {"id_token": token, "refresh_token": "refresh", "expires_in": "3600"}] \
					if account else [400, {"error": {"message": "USER_NOT_FOUND"}}]
		if url.contains("accounts:delete"):
			if not delete_error.is_empty():
				return [400, {"error": {"message": delete_error}}]
			deleted.append(user)
			account = account and user != "user1"
			return [200, {}]
		if not "Authorization: Bearer %s" % token in headers:
			return [401, {}]
		match method:
			HTTPClient.METHOD_GET:
				return [404, {}] if save.is_empty() else [200, document()]
			HTTPClient.METHOD_DELETE:
				save = ""
				return [200, {}]
		if before_write.is_valid():
			before_write.call()
			before_write = Callable()
		var write: Dictionary = JSON.parse_string(body)["writes"][0]
		var replaces: Dictionary = write["currentDocument"]
		if replaces.has("exists") and not save.is_empty():
			return [409, {"error": {"status": "ALREADY_EXISTS"}}]
		if replaces.has("updateTime") and replaces["updateTime"] != stamp():
			return [400, {"error": {"status": "FAILED_PRECONDITION"}}]
		writes += 1
		put(write["update"]["fields"]["save"]["stringValue"])
		return [200, {"writeResults": [{"updateTime": stamp()}]}]


var _failures := 0
var _firebase := FakeFirebase.new()
var _page := FakePage.new()
var _emulator := false
var _pull: Node


func _initialize() -> void:
	_emulator = "--emulator" in OS.get_cmdline_user_args()
	_play.call_deferred()


func _play() -> void:
	if _emulator:
		await _check_emulator()
	else:
		_check_answers()
		await _check_app_page()
		await _check_windows_page()
		_check_packed_answers()
		await _check_syncing()
		await _check_trouble()
		await _check_deleting()
		await _check_game()
		await _check_unreadable_save()
	_remove([SAVE_PATH, ACCOUNT_PATH, SETTINGS_PATH])
	print("cloud test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _remove(paths: Array) -> void:
	for path: String in paths:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(ProjectSettings.globalize_path(path))


# A device's launch: `account` the file it keeps the account in.
func _device(account: String = ACCOUNT_PATH) -> CloudCareer:
	var cloud := CloudCareer.new()
	cloud.set_up("key", PROJECT, "client", account)
	cloud.send = _send_to_emulator.bind(cloud) if _emulator else _firebase.send
	cloud.sign_in_page = _page
	root.add_child(cloud)
	return cloud


func _settle(cloud: CloudCareer) -> void:
	for i in 1000:
		await process_frame
		if not cloud.get("_busy") and cloud.state != CloudCareer.State.WORKING:
			return
	_expect(false, "it settles")


func _launch(cloud: CloudCareer, save: String, is_new := false, after := "") -> void:
	cloud.launched(save, save if after.is_empty() else after, is_new)
	await _settle(cloud)


func _save(cloud: CloudCareer, save: String) -> void:
	cloud.saved(save, false)
	cloud.try_now()
	await _settle(cloud)


func _google_token(claims: Dictionary) -> String:
	var middle := Marshalls.utf8_to_base64(JSON.stringify(claims))
	return "head.%s.signature" % middle.replace("+", "-").replace("/", "_").trim_suffix("=").trim_suffix("=")


# Google's answer in the page's address: only to what this browser asked.
func _check_answers() -> void:
	var address := GoogleSignIn.address("id.apps", "https://a.b/Game/", "s1", "n1")
	_expect(address.contains("redirect_uri=https%3A%2F%2Fa.b%2FGame%2F&")
			and address.contains("&state=s1&nonce=n1"), "Google's page: %s" % address)
	var asked := {"state": "s1", "nonce": "n1", "at_s": 1000.0}
	for name: String in ["P", "Pi", "Pië", "Piet?>"]:
		var token := _google_token({"nonce": "n1", "name": name})
		var answer := GoogleSignIn.parse("#state=s1&id_token=%s&authuser=0" % token.uri_encode())
		_expect(GoogleSignIn.token_of(answer, asked, 1060.0) == token, "an answer: %s" % name)
	var token := _google_token({"nonce": "n1"})
	var answer := {"state": "s1", "id_token": token}
	_expect(GoogleSignIn.token_of(answer, asked, 5000.0).is_empty(), "too late")
	_expect(GoogleSignIn.token_of(answer, {}, 1060.0).is_empty(), "nothing asked")
	_expect(GoogleSignIn.token_of({"state": "s2", "id_token": token}, asked, 1060.0).is_empty(),
			"to another question")
	_expect(GoogleSignIn.token_of({"state": "s1", "id_token": _google_token({"nonce": "n2"})},
			asked, 1060.0).is_empty(), "for another sign-in")
	_expect(GoogleSignIn.token_of({"state": "s1", "id_token": "nonsense"}, asked, 1060.0).is_empty(),
			"no token")
	_expect(GoogleSignIn.parse("").is_empty() and GoogleSignIn.parse("#top").is_empty(),
			"a page not come back from Google")


# In the app: a link from the phone's browser opens the game with the answer.
func _check_app_page() -> void:
	const KEPT := "user://cloud_test_sign_in.json"
	_remove([ACCOUNT_PATH, KEPT])
	_firebase = FakeFirebase.new()
	var opened: Array[String] = []
	var link := [""]
	var new_page := func() -> AppSignIn:
		var page := AppSignIn.new(KEPT)
		page.open_page = func(address: String) -> Error:
			opened.append(address)
			return OK
		page.opened_by = func() -> String: return link[0]
		return page
	# The link web/signed_in.html makes of Google's answer to what was asked last.
	var link_back := func(answer: Dictionary) -> String:
		var parts: PackedStringArray = ["state=%s" % opened[-1].get_slice("&state=", 1).get_slice("&", 0)]
		for key: String in answer:
			parts.append("%s=%s" % [key, String(answer[key]).uri_encode()])
		return "tractorpulling://sign-in?" + "&".join(parts)
	var google := func() -> String:
		return _google_token({"nonce": opened[-1].get_slice("&nonce=", 1).get_slice("&", 0), "name": "Pië"})
	var phone := _device()
	var page: AppSignIn = new_page.call()
	phone.sign_in_page = page
	await _launch(phone, "career 1")
	phone.sign_in()
	_expect(phone.waiting() and opened.size() == 1
			and opened[0].contains("redirect_uri=%s&" % AppSignIn.WEB_GAME.uri_encode()),
			"Google's page in the phone's browser: %s" % str(opened))
	var state := opened[0].get_slice("&state=", 1).get_slice("&", 0)
	_expect(RegEx.create_from_string("^app\\.link\\.[0-9a-f]{32}$").search(state) != null,
			"a state the web page knows: %s" % state)
	# Another app may open the link too, but not with what was asked.
	for wrong: String in ["tractorpulling://sign-in?", "https://example.com/?state=%s&id_token=x" % state,
			"tractorpulling://sign-in?state=app.link.guess&id_token=%s" % google.call().uri_encode()]:
		link[0] = wrong
		await process_frame
		await process_frame
		_expect(phone.waiting() and not phone.signed_in(), "not an answer: %s" % wrong)
	link[0] = link_back.call({"id_token": google.call()})
	await process_frame
	await _settle(phone)
	_expect(phone.signed_in() and not phone.waiting() and _firebase.save == "career 1",
			"signed in, and the career online")
	_expect(not FileAccess.file_exists(KEPT), "nothing asked is kept")
	# Deleting goes the same way; the link of before is no answer to it.
	phone.delete_account()
	await process_frame
	await process_frame
	_expect(phone.waiting() and phone.signed_in(), "an old link deletes nothing")
	link[0] = link_back.call({"id_token": google.call()})
	await process_frame
	await _settle(phone)
	_expect(not phone.signed_in() and _firebase.save.is_empty() and not _firebase.account, "deleted")
	# Turned back at Google; gone on without; too late; no browser.
	phone.sign_in()
	link[0] = link_back.call({"error": "access_denied"})
	await process_frame
	await process_frame
	_expect(not phone.waiting() and not phone.signed_in() and phone.message.is_empty(), "turned back")
	phone.sign_in()
	phone.give_up_sign_in()
	_expect(not phone.waiting() and not FileAccess.file_exists(KEPT), "gone on without")
	phone.sign_in()
	(page.get("_asked") as Dictionary)["at_s"] = 0.0
	await process_frame
	await process_frame
	_expect(not phone.waiting() and phone.message == CloudCareer.SIGN_IN_FAILED, "too late")
	page.open_page = func(_address: String) -> Error: return ERR_UNAVAILABLE
	phone.sign_in()
	_expect(not phone.waiting() and phone.message == CloudCareer.SIGN_IN_FAILED
			and not FileAccess.file_exists(KEPT), "no browser")
	# Android ends the game behind the browser, and the link starts it again;
	# or the player does, by its icon, and is not signed in.
	for by_link: bool in [true, false]:
		_firebase = FakeFirebase.new()
		_remove([ACCOUNT_PATH])
		phone.sign_in_page = new_page.call()
		phone.sign_in()
		_expect(FileAccess.file_exists(KEPT), "what was asked is kept")
		phone.free()
		link[0] = link_back.call({"id_token": google.call()}) if by_link else ""
		phone = _device()
		phone.sign_in_page = new_page.call()
		await _launch(phone, "career 1")
		await _settle(phone)
		_expect(phone.signed_in() == by_link and not phone.waiting() and phone.message.is_empty()
				and not FileAccess.file_exists(KEPT), "started again, by the link: %s" % by_link)
	phone.queue_free()


# On Windows a link starts the program anew, which leaves it for the game.
func _check_windows_page() -> void:
	const KEPT := "user://cloud_test_sign_in.json"
	const LINK := "user://cloud_test_link.txt"
	_remove([ACCOUNT_PATH, KEPT, LINK])
	_firebase = FakeFirebase.new()
	var opened: Array[String] = []
	var registry: Array[String] = []
	var did := {"forward": 0, "started": 0, "ended": 0, "played": 0}
	var new_page := func() -> WindowsSignIn:
		var page := WindowsSignIn.new(KEPT, LINK)
		page.open_page = func(address: String) -> Error:
			opened.append(address)
			return OK
		page.change_registry = func(lines: String) -> bool:
			registry.append(lines)
			return true
		page.come_forward = func() -> void: did["forward"] += 1
		return page
	var link_back := func() -> String:
		var asked := opened[-1]
		return "tractorpulling://sign-in?state=%s&id_token=%s" % [
				asked.get_slice("&state=", 1).get_slice("&", 0),
				_google_token({"nonce": asked.get_slice("&nonce=", 1).get_slice("&", 0)}).uri_encode()]
	# The program, started with `arguments`.
	var launch := func(arguments: PackedStringArray, waits: bool) -> void:
		var launcher := LinkLauncher.new()
		launcher.arguments = arguments
		launcher.link_path = LINK
		# Linux deletes an open file: Windows' answer, in its place.
		launcher.game_waits = func() -> bool: return waits
		launcher.start_game = func() -> void: did["started"] += 1
		launcher.play = func() -> void: did["played"] += 1
		launcher.end = func() -> void:
			did["ended"] += 1
			launcher.queue_free()
		root.add_child(launcher)
	var game := _device()
	var page: WindowsSignIn = new_page.call()
	game.sign_in_page = page
	await _launch(game, "career 1")
	_expect(registry.is_empty(), "nothing in the registry before")
	game.sign_in()
	_expect(game.waiting() and opened[-1].contains("&state=app.windows."), "Google's page: %s" % str(opened))
	_expect(registry.size() == 1 and registry[0].contains("--headless -- \\\"%1\\\"\""),
			"the link in the registry: %s" % str(registry))
	_expect(FileAccess.file_exists(WindowsSignIn.WAITING_PATH), "it waits")
	launch.call(PackedStringArray([link_back.call()]), true)
	for i in 1000:
		if not game.waiting():
			break
		await process_frame
		OS.delay_msec(1)
	await _settle(game)
	_expect(game.signed_in() and did["forward"] == 1 and did["ended"] == 1 and did["started"] == 0
			and _firebase.save == "career 1", "signed in, in the game that waited: %s" % str(did))
	_expect(registry.size() == 2 and registry[1].contains("[-%s]" % WindowsSignIn.REGISTRY_KEY)
			and not FileAccess.file_exists(LINK)
			and not FileAccess.file_exists(WindowsSignIn.WAITING_PATH), "and nothing is left behind: %s" % str(registry))
	# Closed meanwhile: started again, it finds the link.
	_firebase = FakeFirebase.new()
	_remove([ACCOUNT_PATH])
	game.free()
	game = _device()
	game.sign_in_page = new_page.call()
	game.sign_in()
	game.free()
	launch.call(PackedStringArray([link_back.call()]), false)
	_expect(did["started"] == 1 and did["ended"] == 2, "the game is started again: %s" % str(did))
	game = _device()
	game.sign_in_page = new_page.call()
	await _launch(game, "career 1")
	await _settle(game)
	_expect(game.signed_in() and registry.size() == 4 and not FileAccess.file_exists(LINK),
			"and signed in: %s" % game.message)
	# No registry, no page that cannot come back.
	page = new_page.call()
	page.change_registry = func(_lines: String) -> bool: return false
	_expect(not page.ask("client") and not page.waiting() and opened.size() == 2, "refused")
	# Started as always: the game.
	for arguments: PackedStringArray in [PackedStringArray(), PackedStringArray(["https://example.com"])]:
		launch.call(arguments, false)
	await process_frame
	_expect(did["played"] == 2 and did["ended"] == 2, "no link: the game: %s" % str(did))
	_expect(WindowsSignIn.registered("C:/My games/é/Tractor.exe").contains(
			"@=\"\\\"C:\\\\My games\\\\é\\\\Tractor.exe\\\" --headless"), "the program's path")
	game.queue_free()


# Google packs its answers; in a browser they come unpacked already.
func _check_packed_answers() -> void:
	for in_browser: bool in [true, false]:
		var request := CloudCareer.new_request(in_browser)
		_expect(request.accept_gzip != in_browser, "unpacked once, in a browser: %s" % in_browser)
		request.free()


func _check_syncing() -> void:
	_remove([ACCOUNT_PATH])
	_firebase = FakeFirebase.new()
	var phone := _device()
	await _launch(phone, "career 1")
	_expect(not phone.signed_in() and _firebase.writes == 0, "nothing is sent without an account")
	phone.queue_free()
	_page.answers = {"token": "google"}
	phone = _device()
	await _launch(phone, "career 1")
	_expect(phone.signed_in() and phone.email == EMAIL and phone.state == CloudCareer.State.KEPT
			and _firebase.save == "career 1", "signed in: the career goes online")
	await _save(phone, "career 2")
	_expect(_firebase.save == "career 2" and _firebase.writes == 2, "a save follows")
	phone.queue_free()
	phone = _device()
	await _launch(phone, "career 2")
	_expect(phone.signed_in() and phone.state == CloudCareer.State.KEPT and _firebase.writes == 2,
			"the next launch: still signed in, nothing to send")
	# Played on elsewhere: the device's has nothing more, also where the
	# launch began a season of its own.
	_firebase.put("career 3")
	phone.queue_free()
	phone = _device()
	await _launch(phone, "career 2", false, "career 2 and a season")
	_expect(phone.state == CloudCareer.State.FOUND and phone.may_take_found()
			and phone.found()["text"] == "career 3", "played on elsewhere: it is found")
	phone.take_found()
	await _save(phone, "career 4")
	_expect(_firebase.save == "career 4", "and played on from here")
	# On both sides.
	_firebase.put("career 5 elsewhere")
	phone.queue_free()
	phone = _device()
	await _launch(phone, "career 5 here")
	_expect(phone.state == CloudCareer.State.FOUND and not phone.may_take_found(),
			"played on in both: the player picks")
	await _save(phone, "career 6 here")
	_expect(_firebase.save == "career 5 elsewhere", "nothing is written over before that")
	phone.keep_own()
	await _settle(phone)
	_expect(_firebase.save == "career 6 here" and phone.state == CloudCareer.State.KEPT,
			"the one here picked")
	# Someone ahead of a write, in the same session.
	_firebase.before_write = _firebase.put.bind("career 7 elsewhere")
	await _save(phone, "career 7 here")
	_expect(phone.state == CloudCareer.State.FOUND and _firebase.save == "career 7 elsewhere",
			"a write that came second writes over nothing")
	phone.queue_free()
	# A browser that lost everything: a new career, signed in again.
	_remove([ACCOUNT_PATH])
	_page.answers = {"token": "google"}
	phone = _device()
	await _launch(phone, "a new career", true)
	_expect(phone.state == CloudCareer.State.FOUND and phone.may_take_found(),
			"signed in with a new career: the old one comes back")
	phone.queue_free()


func _check_trouble() -> void:
	_remove([ACCOUNT_PATH])
	_firebase = FakeFirebase.new()
	_page.answers = {"error": "access_denied"}
	var phone := _device()
	await _launch(phone, "career 1")
	_expect(not phone.signed_in() and phone.message.is_empty(), "turned back at Google: no fuss")
	_page.answers = {"error": ""}
	await _launch(phone, "career 1")
	_expect(not phone.signed_in() and phone.message == CloudCareer.SIGN_IN_FAILED, "a wrong answer")
	_page.answers = {"token": "google"}
	await _launch(phone, "career 1")
	_firebase.online = false
	await _save(phone, "career 2")
	_expect(phone.signed_in() and phone.state == CloudCareer.State.OFFLINE, "no internet")
	_firebase.online = true
	phone.try_now()
	await _settle(phone)
	_expect(_firebase.save == "career 2", "and there it is again")
	# A token that ended before the device thought: renewed at once.
	_firebase.token = "token2"
	await _save(phone, "career 3")
	_expect(_firebase.save == "career 3" and phone.state == CloudCareer.State.KEPT,
			"a token that ended is renewed")
	phone.queue_free()
	# Something wrong at the game's side does not sign the player out.
	_firebase.renewal_error = "API key not valid."
	phone = _device()
	await _launch(phone, "career 3")
	_expect(phone.signed_in() and phone.message == CloudCareer.NOT_ALLOWED,
			"no token for the game's own fault: still signed in")
	phone.queue_free()
	_firebase.renewal_error = ""
	_firebase.account = false
	phone = _device()
	await _launch(phone, "career 2")
	_expect(not phone.signed_in() and phone.message == CloudCareer.SIGN_IN_AGAIN,
			"the account is gone: sign in again")
	phone.queue_free()
	var elsewhere := CloudCareer.for_this_build()
	_expect(not elsewhere.available() and elsewhere.account_path().is_empty(),
			"without a project there is no signing in")
	elsewhere.free()


func _check_deleting() -> void:
	_remove([ACCOUNT_PATH])
	_firebase = FakeFirebase.new()
	_page.answers = {"token": "google"}
	var phone := _device()
	await _launch(phone, "career 1")
	phone.sign_out()
	await _save(phone, "career 2")
	_expect(not phone.signed_in() and phone.email.is_empty() and _firebase.save == "career 1",
			"signed out: the online career stays")
	_page.answers = {"token": "google"}
	await _launch(phone, "career 1")
	phone.delete_account()
	_expect(_page.deletes == "user1" and _firebase.save == "career 1" and phone.signed_in(),
			"by Google's page: nothing is deleted yet")
	_page.answers = {"error": "access_denied"}
	await _launch(phone, "career 1")
	_expect(phone.signed_in() and _firebase.save == "career 1"
			and phone.state == CloudCareer.State.KEPT, "turned back there: all stays")
	_firebase.user = "user2"
	_page.answers = {"token": "google", "deletes": "user1"}
	await _launch(phone, "career 1")
	_expect(phone.signed_in() and phone.get("_user") == "user1" and _firebase.save == "career 1"
			and phone.message == CloudCareer.OTHER_ACCOUNT and _firebase.deleted == ["user2"],
			"another account: nothing deleted but the one that made")
	_firebase.user = "user1"
	_firebase.online = false
	_page.answers = {"token": "google", "deletes": "user1"}
	await _launch(phone, "career 1")
	_firebase.online = true
	await _save(phone, "career 2")
	_expect(phone.signed_in() and phone.message == CloudCareer.DELETE_FAILED
			and _firebase.save == "career 1", "no internet: it says so, and sends nothing more")
	var writes := _firebase.writes
	# Half done: the career is gone, the account not yet. Nothing goes online
	# again, at the next launch neither.
	_firebase.delete_error = "TOO_MANY_ATTEMPTS_TRY_LATER"
	_page.answers = {"token": "google", "deletes": "user1"}
	await _launch(phone, "career 2")
	phone.queue_free()
	phone = _device()
	await _launch(phone, "career 2")
	await _save(phone, "career 3")
	_expect(phone.signed_in() and phone.message == CloudCareer.DELETE_FAILED
			and _firebase.save.is_empty() and _firebase.writes == writes,
			"half deleted: nothing goes online again, at the next launch neither")
	_firebase.delete_error = ""
	_page.answers = {"token": "google", "deletes": "user1"}
	await _launch(phone, "career 2")
	await _save(phone, "career 3")
	_expect(not phone.signed_in() and phone.message.is_empty() and _firebase.save.is_empty()
			and not _firebase.account and _firebase.writes == writes,
			"deleted, and nothing goes online again")
	# Signed in anew by choice; an account gone already counts as deleted.
	_page.answers = {"token": "google"}
	await _launch(phone, "career 3")
	_expect(_firebase.save == "career 3", "signed in anew: online again")
	_firebase.delete_error = "USER_NOT_FOUND"
	_page.answers = {"token": "google", "deletes": "user1"}
	await _launch(phone, "career 3")
	_expect(not phone.signed_in() and phone.message.is_empty() and _firebase.save.is_empty(),
			"an account gone already is deleted")
	phone.queue_free()


# ---------------------------------------------------------------- in the game


func _start_game() -> void:
	if _pull != null:
		_pull.queue_free()
		await process_frame
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	_pull.set("season_seed", SEED)
	_pull.set("settings_path", SETTINGS_PATH)
	_pull.set("save_path", SAVE_PATH)
	_pull.set("guide_path", "")
	(_pull.get("cloud") as CloudCareer).free()
	var cloud := CloudCareer.new()
	cloud.set_up("key", PROJECT, "client", ACCOUNT_PATH)
	cloud.send = _firebase.send
	cloud.sign_in_page = _page
	_pull.set("cloud", cloud)
	root.add_child(_pull)
	await _settle(cloud)


func _money() -> int:
	return int((_pull.get("event") as TractorPullEvent).get_garage()["money_eur"])


func _on(screen: String) -> bool:
	return _pull.get("screen") == _pull.Screen[screen]


func _check_game() -> void:
	_remove([ACCOUNT_PATH, SAVE_PATH, SETTINGS_PATH])
	_firebase = FakeFirebase.new()
	await _start_game()
	var dealer: DealerScreen = _pull.get("dealer_screen")
	var account: AccountScreen = _pull.get("account_screen")
	_expect(_on("DEALER") and dealer.sign_in_button.visible, "a new career's dealer offers it")
	dealer.sign_in_button.tapped.emit()
	_expect(_on("ACCOUNT") and account.sign_in_button.visible and not account.delete_button.visible,
			"the account, not signed in")
	_page.asked = 0
	account.sign_in_button.tapped.emit()
	_expect(_page.asked == 1, "to Google's page")
	account.back_button.tapped.emit()
	_expect(_on("DEALER"), "and back to the dealer")
	dealer.action_button.tapped.emit()
	_expect(_on("START"), "a tractor bought")
	# Signed in, and some money: online.
	_page.answers = {"token": "google"}
	await _start_game()
	_expect(_on("ACCOUNT") and (_pull.get("account_screen") as AccountScreen).sign_out_button.visible,
			"back from Google: signed in, it says")
	var event: TractorPullEvent = _pull.get("event")
	account = _pull.get("account_screen")
	event.add_money(1000)
	_pull.call("_save_season")
	var cloud: CloudCareer = _pull.get("cloud")
	cloud.try_now()
	await _settle(cloud)
	var rich := _money()
	_expect(_firebase.save == event.get_save(), "the career is online")
	var settings: SettingsScreen = _pull.get("settings_screen")
	_expect(settings.account_button.visible, "the settings have the account")
	settings.account_button.tapped.emit()
	_expect(account.sign_out_button.visible and not account.sign_in_button.visible, "signed in")
	account.privacy_button.tapped.emit()
	_expect(_on("LICENCES"), "the privacy policy")
	(_pull.get("licences_screen") as LicencesScreen).done.emit()
	_expect(_on("ACCOUNT"), "and back")
	# The browser lost everything: a new career, until signed in.
	_remove([ACCOUNT_PATH, SAVE_PATH])
	await _start_game()
	_expect(_on("DEALER") and _money() != rich, "everything lost: a new career")
	_page.answers = {"token": "google"}
	await _start_game()
	_expect(_on("START") and _money() == rich, "signed in: the career is back")
	_expect(not String((_pull.get("event") as TractorPullEvent).get_event().get("name", "")).is_empty(),
			"with its next event")
	# Played in both: the player picks, on a second tap.
	event = _pull.get("event")
	event.add_money(1000)
	_firebase.put(event.get_save())
	for online: bool in [false, true]:
		var here := FileAccess.get_file_as_string(SAVE_PATH)
		var other := TractorPullEvent.new()
		other.load_career("res://data/careers/tractor_path.toml")
		other.resume_career(here)
		other.add_money(5000)
		# Something was played here: more than a new career.
		_write_scored(other)
		await _start_game()
		_expect(_on("CAREER_CHOICE"), "a career on both sides: %s" % _pull.get("screen"))
		var choice: CareerChoiceScreen = _pull.get("career_choice_screen")
		var button := choice.online_button if online else choice.device_button
		var kept := _firebase.save if online else FileAccess.get_file_as_string(SAVE_PATH)
		button.tapped.emit()
		_expect(_on("CAREER_CHOICE"), "asks to be sure")
		button.tapped.emit()
		await _settle(_pull.get("cloud"))
		_expect(_on("START") and _firebase.save == kept
				and FileAccess.get_file_as_string(SAVE_PATH) == kept, "picked: the same on both sides")
		_firebase.put(_firebase.save + "\n")
	# A device that cannot keep the online one says so and stays as it was.
	_write_scored(_pull.get("event"))
	await _start_game()
	_pull.set("save_path", "user://no_such_folder/season.toml")
	var picking: CareerChoiceScreen = _pull.get("career_choice_screen")
	picking.online_button.tapped.emit()
	picking.online_button.tapped.emit()
	_expect(_on("CAREER_CHOICE") and (picking.get("_note") as Label).text.contains("storage"),
			"the device cannot save it")
	# One this game cannot read is left alone.
	_firebase.put("version = 99")
	await _start_game()
	_expect(_on("START") and _firebase.save == "version = 99"
			and (_pull.get("cloud") as CloudCareer).message == CloudCareer.NEWER,
			"a newer game's career is left as it is")
	# A new career here, already at its first event, and one of a higher class
	# online: the start screen names the class of the one that came.
	var higher := TractorPullEvent.new()
	higher.load_career("res://data/careers/tractor_path.toml")
	var last := (higher.get_career()["choices"] as Array).size() - 1
	higher.new_career_at(last, 1)
	higher.start_event()
	var class_line := "%s  ·  %s" % [Texts.t(higher.get_career()["class_name"]),
			Texts.t(higher.get_career()["level_name"])]
	_write_scored(higher)
	var start: StartScreen = _pull.get("start_screen")
	_pull.call("show_start")
	_expect(start.eyebrow_label.text != class_line, "another class before: %s" % start.eyebrow_label.text)
	_firebase.put(FileAccess.get_file_as_string(SAVE_PATH))
	var found: CloudCareer = _pull.get("cloud")
	found.set("_found", {"text": _firebase.save, "version": _firebase.stamp(), "saved_at": ""})
	_pull.call("_take_online_career")
	_expect(start.continue_button.visible and start.eyebrow_label.text == class_line,
			"the class of the career that came: %s, not %s" % [start.eyebrow_label.text, class_line])
	_pull.queue_free()
	await process_frame


# A save on the device the game cannot read, a newer game's or a damaged one:
# it stays as it is, here and online, until the player picks, and is set
# aside then.
func _check_unreadable_save() -> void:
	for newer: bool in [false, true]:
		var what := "newer" if newer else "damaged"
		# Without an account.
		_remove([ACCOUNT_PATH, SAVE_PATH, SETTINGS_PATH])
		_firebase = FakeFirebase.new()
		await _start_game()
		(_pull.get("dealer_screen") as DealerScreen).action_button.tapped.emit()
		var unreadable := _make_unreadable(newer)
		await _start_game()
		await _start_game()
		var choice: CareerChoiceScreen = _pull.get("career_choice_screen")
		_expect(_on("CAREER_CHOICE") and FileAccess.get_file_as_string(SAVE_PATH) == unreadable
				and _aside().is_empty(), "%s: launched twice, left as it is" % what)
		_expect((choice.get("_device") as Label).text == (CareerChoiceScreen.NEWER if newer
				else CareerChoiceScreen.DAMAGED) and not choice.online_button.visible,
				"%s: it says why" % what)
		_pull.call("show_start")
		_expect(_on("CAREER_CHOICE"), "%s: no way past it" % what)
		choice.device_button.tapped.emit()
		_expect(_on("CAREER_CHOICE") and FileAccess.get_file_as_string(SAVE_PATH) == unreadable,
				"%s: a new career asks first" % what)
		choice.device_button.tapped.emit()
		_expect(_on("DEALER") and _reads(FileAccess.get_file_as_string(SAVE_PATH))
				and _aside() == [unreadable], "%s: a new career, the old file set aside" % what)
		await _start_game()
		_expect(_on("DEALER"), "%s: and the next launch goes on with it" % what)

		# Signed in, the career online as this device last sent it.
		_remove([ACCOUNT_PATH, SAVE_PATH])
		_page.answers = {"token": "google"}
		await _start_game()
		(_pull.get("account_screen") as AccountScreen).back_button.tapped.emit()
		(_pull.get("dealer_screen") as DealerScreen).action_button.tapped.emit()
		(_pull.get("event") as TractorPullEvent).add_money(1000)
		_pull.call("_save_season")
		(_pull.get("cloud") as CloudCareer).try_now()
		await _settle(_pull.get("cloud"))
		var rich := _money()
		var online := _firebase.save
		_expect(_reads(online), "%s: online" % what)
		unreadable = _make_unreadable(newer)
		await _start_game()
		choice = _pull.get("career_choice_screen")
		_expect(_on("CAREER_CHOICE") and choice.online_button.visible
				and not choice.device_button.visible and _firebase.save == online
				and FileAccess.get_file_as_string(SAVE_PATH) == unreadable,
				"%s: the online career is offered, neither written over" % what)
		choice.online_button.tapped.emit()
		choice.online_button.tapped.emit()
		_expect(_on("START") and _money() == rich and _aside() == [unreadable],
				"%s: played on with the online one" % what)
		(_pull.get("cloud") as CloudCareer).try_now()
		await _settle(_pull.get("cloud"))
		_expect(FileAccess.get_file_as_string(SAVE_PATH) == _firebase.save,
				"%s: the same on both sides" % what)
		_aside()

		# No internet at the launch: a new career gives way once there is.
		_make_unreadable(newer)
		_firebase.online = false
		online = _firebase.save
		await _start_game()
		choice = _pull.get("career_choice_screen")
		_expect(_on("CAREER_CHOICE") and choice.device_button.visible, "%s: no internet" % what)
		choice.device_button.tapped.emit()
		choice.device_button.tapped.emit()
		_expect(_on("DEALER"), "%s: a new career without internet" % what)
		_firebase.online = true
		await _start_game()
		_expect(_on("START") and _money() == rich and _firebase.save == online,
				"%s: the online career is back" % what)
		_aside()

	# A newer game's on both sides: a new career here leaves the online one.
	var newest := _make_unreadable(true)
	_firebase.put(newest)
	await _start_game()
	var picking: CareerChoiceScreen = _pull.get("career_choice_screen")
	_expect(_on("CAREER_CHOICE") and not picking.online_button.visible, "newer on both sides")
	picking.device_button.tapped.emit()
	picking.device_button.tapped.emit()
	(_pull.get("cloud") as CloudCareer).try_now()
	await _settle(_pull.get("cloud"))
	_expect(_on("DEALER") and _firebase.save == newest, "a new career, the newer one still online")
	_aside()

	# A career whose season the data has changed under is no newer game's.
	_remove([ACCOUNT_PATH, SAVE_PATH])
	var season := "season = \"res://data/seasons/"
	var moved := _online_save(5000).replace(season, season + "once_")
	_firebase.put(moved)
	_page.answers = {"token": "google"}
	await _start_game()
	_expect(_on("START") and _money() == 5000, "the career goes on in a new season: %s, %d"
			% [_pull.get("screen"), _money()])
	_pull.queue_free()
	await process_frame


# A career with a tractor and `money_eur`, as its save.
func _online_save(money_eur: int) -> String:
	var career := TractorPullEvent.new()
	career.load_career("res://data/careers/tractor_path.toml")
	career.new_career(SEED)
	career.buy_tractor(0, 0)
	career.add_money(money_eur - int(career.get_garage()["money_eur"]))
	return career.get_save()


func _reads(save: String) -> bool:
	return TractorPullEvent.check_save(save) == "readable"


# The save on the device, made a `newer` game's or cut short; returns it.
func _make_unreadable(newer: bool) -> String:
	var save := FileAccess.get_file_as_string(SAVE_PATH)
	save = RegEx.create_from_string("(?m)^version = \\d+$").sub(save, "version = 99") if newer \
			else save.substr(0, int(save.length() / 2.0))
	_expect(TractorPullEvent.check_save(save) == ("newer" if newer else "damaged"),
			"made unreadable: %s" % TractorPullEvent.check_save(save))
	var file := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	file.store_string(save)
	file.close()
	return save


# The saves set aside since it was last asked; it removes them.
func _aside() -> Array:
	var saves := []
	for name in DirAccess.get_files_at("user://"):
		if name.begins_with(SAVE_PATH.get_file().get_basename() + "_unread_"):
			saves.append(FileAccess.get_file_as_string("user://" + name))
			_remove(["user://" + name])
	return saves


# The save of `event` with its first event pulled, on the device.
func _write_scored(event: TractorPullEvent) -> void:
	event.start_event()
	for i in 100000:
		if event.get_turn() == "rivals":
			event.advance(100000)
		elif event.get_turn() in ["finished", "failed"]:
			break
		else:
			event.withdraw(TractorPullRun.new(), false, false)
	event.score_event()
	var file := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	file.store_string(event.get_save())
	file.close()


# ------------------------------------------------------ Firebase's emulator


func _send_to_emulator(method: HTTPClient.Method, url: String, headers: PackedStringArray,
		body: String, cloud: CloudCareer) -> Array:
	var here := FIRESTORE_EMULATOR if url.contains("firestore") else AUTH_EMULATOR
	return await cloud._send(method, url.replace("https://firestore.googleapis.com/", FIRESTORE_EMULATOR)
			if here == FIRESTORE_EMULATOR else url.replace("https://", AUTH_EMULATOR), headers, body)


# The emulator takes a token nobody signed.
func _emulator_token(user: String) -> String:
	return JSON.stringify({"sub": user, "email": "%s@example.com" % user, "email_verified": true})


func _check_emulator() -> void:
	_remove([ACCOUNT_PATH])
	var user := "piet%d" % Time.get_ticks_usec()
	_page.answers = {"token": _emulator_token(user)}
	var phone := _device()
	await _launch(phone, "career ë 1")
	_expect(phone.signed_in() and phone.email == user + "@example.com"
			and phone.state == CloudCareer.State.KEPT, "signed in and sent: %d %s"
			% [phone.state, phone.message])
	await _save(phone, "career 2")
	_expect(phone.state == CloudCareer.State.KEPT, "sent again")
	var tablet := _device("user://cloud_test_account2.cfg")
	_page.answers = {"token": _emulator_token(user)}
	await _launch(tablet, "", true)
	_expect(tablet.state == CloudCareer.State.FOUND and tablet.found().get("text") == "career 2",
			"found on another device")
	tablet.take_found()
	await _save(tablet, "career 3")
	_expect(tablet.state == CloudCareer.State.KEPT, "played on there")
	await _save(phone, "career 3 here")
	_expect(phone.state == CloudCareer.State.FOUND and phone.found().get("text") == "career 3",
			"a write that came second writes over nothing: %d" % phone.state)
	phone.set("_token", "")
	phone.keep_own()
	await _settle(phone)
	_expect(phone.state == CloudCareer.State.KEPT, "a token renewed, the one here picked")
	# The rules: nobody else's career, no other collection, nothing but a save.
	var url := CloudCareer.FIRESTORE + CloudCareer.DOCUMENT % [PROJECT, phone.get("_user")]
	var good := JSON.stringify({"fields": {"save": {"stringValue": "x"}}})
	var other := _device("user://cloud_test_account3.cfg")
	_page.answers = {"token": _emulator_token("jan")}
	await _launch(other, "")
	var jan := CloudCareer._headers(other.get("_token"))
	var piet := CloudCareer._headers(phone.get("_token"))
	for refused: Array in [
			[HTTPClient.METHOD_GET, url, jan, ""],
			[HTTPClient.METHOD_PATCH, url, jan, good],
			[HTTPClient.METHOD_DELETE, url, jan, ""],
			[HTTPClient.METHOD_GET, url, PackedStringArray(), ""],
			[HTTPClient.METHOD_GET, url.get_base_dir(), piet, ""],
			[HTTPClient.METHOD_PATCH, url.replace("careers", "other"), piet, good],
			[HTTPClient.METHOD_PATCH, url, piet,
					JSON.stringify({"fields": {"save": {"integerValue": "1"}}})],
			[HTTPClient.METHOD_PATCH, url, piet, JSON.stringify({"fields":
					{"save": {"stringValue": "x"}, "more": {"stringValue": "x"}}})],
			[HTTPClient.METHOD_PATCH, url, piet, JSON.stringify({"fields":
					{"save": {"stringValue": "x".repeat(300000)}}})]]:
		var answer: Array = await phone.send.call(refused[0], refused[1], refused[2], refused[3])
		_expect(answer[0] == HTTPClient.RESPONSE_FORBIDDEN, "refused: %s, not %d"
				% [String(refused[3]).left(80) + str(refused[0]), answer[0]])
	_page.answers = {"token": _emulator_token(user), "deletes": phone.get("_user")}
	await _launch(phone, "career 3 here")
	_expect(not phone.signed_in() and phone.message.is_empty(), "deleted: %s" % phone.message)
	tablet.set("_token", "")
	tablet.saved("career 4", false)
	tablet.try_now()
	await _settle(tablet)
	_expect(not tablet.signed_in(), "the other device is signed out")
	_remove(["user://cloud_test_account2.cfg", "user://cloud_test_account3.cfg"])
