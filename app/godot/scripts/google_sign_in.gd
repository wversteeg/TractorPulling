# Signing in with Google in a browser: the page goes to Google's own sign-in
# and comes back to the game with who the player is in its address, after
# the #, which no server sees. Not in a pop-up: Safari blocks those, as the
# game's taps are not the browser's own.
#
# What comes back must answer what this browser asked (`state`, and `nonce`
# in Google's answer), so nobody can slip a player into another's account.
class_name GoogleSignIn
extends RefCounted

const PAGE := "https://accounts.google.com/o/oauth2/v2/auth"
const ASKED_KEY := "tractor_pulling:sign_in"  # not a text
# An answer after longer is not to what was asked [s].
const ANSWER_WITHIN_S := 900.0
const RANDOM_BYTES := 16

# Google's page with the client's id and where to come back, for `state`
# and `nonce`.
static func address(client_id: String, back_to: String, state: String, nonce: String) -> String:
	var asked := {"client_id": client_id, "redirect_uri": back_to, "response_type": "id_token",
			"scope": "openid email", "state": state, "nonce": nonce, "prompt": "select_account"}  # not a text
	var parts := PackedStringArray()
	for key: String in asked:
		parts.append("%s=%s" % [key, String(asked[key]).uri_encode()])
	return "%s?%s" % [PAGE, "&".join(parts)]


# The answer in the page's address, by name; {} if it is none of Google's.
static func parse(fragment: String) -> Dictionary:
	var out := {}
	for part in fragment.trim_prefix("#").split("&", false):
		var at := part.find("=")
		if at > 0:
			out[part.left(at)] = part.substr(at + 1).uri_decode()
	return out if out.has("state") and (out.has("id_token") or out.has("error")) else {}


# Google's token in `answer`, if it answers what was `asked` ({"state",
# "nonce", "at_s"}) before `now_s`; "" if not. That Google made it is for
# Firebase to check.
static func token_of(answer: Dictionary, asked: Dictionary, now_s: float) -> String:
	var token := String(answer.get("id_token", ""))
	var parts := token.split(".")
	if parts.size() != 3 or asked.is_empty() or answer["state"] != asked.get("state") \
			or now_s - float(asked.get("at_s", 0.0)) > ANSWER_WITHIN_S:
		return ""
	var middle := parts[1].replace("-", "+").replace("_", "/")
	middle += "=".repeat(posmod(-middle.length(), 4))
	var claims: Variant = JSON.parse_string(Marshalls.base64_to_raw(middle).get_string_from_utf8())
	return token if claims is Dictionary and claims.get("nonce") == asked.get("nonce") else ""


# Leaves the game for Google's page. `deletes`: the account the player signs
# in again to delete, if that is what it is for.
# False if it cannot be opened.
func ask(client_id: String, deletes: String = "") -> bool:
	var state := random_text()
	var nonce := random_text()
	BrowserCopy.storage.write(ASKED_KEY, JSON.stringify({"state": state, "nonce": nonce,
			"deletes": deletes, "at_s": Time.get_unix_time_from_system()}))
	JavaScriptBridge.eval("location.assign(%s)"
			% JSON.stringify(address(client_id, page_address(), state, nonce)), true)
	return true


# What Google answered while the game stayed open, as answer() has it: only
# where the page is not the game's own (AppSignIn). Asked every frame.
func poll() -> Dictionary:
	return {}


# Whether the game is open and the player at Google's page.
func waiting() -> bool:
	return false


# No answer is waited for any more.
func give_up() -> void:
	pass


# What Google answered, if the page came back from there just now:
# {"token", "deletes"}, or {"error"} ("" and no token: not to what was asked); {} if it
# did not. Only once: the answer is taken out of the page's address.
func answer() -> Dictionary:
	var fragment: Variant = JavaScriptBridge.eval("location.hash", true)
	var found := parse(String(fragment) if fragment is String else "")
	if found.is_empty():
		return {}
	JavaScriptBridge.eval("history.replaceState(null, '', location.pathname + location.search)", true)  # not a text
	var kept: Variant = JSON.parse_string(BrowserCopy.storage.read(ASKED_KEY))
	var asked: Dictionary = kept if kept is Dictionary else {}
	BrowserCopy.storage.remove(ASKED_KEY)
	return answer_to(found, asked, Time.get_unix_time_from_system())


static func random_text() -> String:
	return Crypto.new().generate_random_bytes(RANDOM_BYTES).hex_encode()


# answer()'s, of what Google `found` to what was `asked`.
static func answer_to(found: Dictionary, asked: Dictionary, now_s: float) -> Dictionary:
	var token := token_of(found, asked, now_s)
	if token.is_empty():
		return {"error": String(found.get("error", ""))}
	return {"token": token, "deletes": String(asked.get("deletes", ""))}


# The game's page, as Google knows it: the Firebase project lists it.
func page_address() -> String:
	return String(JavaScriptBridge.eval(
			"location.origin + location.pathname.replace(/index\\.html$/, '')", true))  # not a text
