# Signing in with Google in the app on a phone: Google's page opens in the
# phone's own browser (Google allows no other), and the answer comes back to
# a port the game listens on, on the phone itself.
#
# Google only sends an answer to the web game's address, which sees by the
# `state` that it is for an app and passes it on (web/signed_in.html). The
# game may be paused behind the browser: the phone then holds the answer
# until the player is back in the game, whose poll() reads it.
class_name AppSignIn
extends GoogleSignIn

const WEB_GAME := "https://wversteeg.github.io/TractorPulling/"
const PASSING_PAGE := WEB_GAME + "signed_in.html"
# Marks a `state` as an app's, with the port to answer to: "app.<port>.<random>".
const APP_STATE := "app.%d.%s"
const HERE := "127.0.0.1"
const REQUEST := "GET /signed_in?"  # not a text
const REQUEST_END := "\r\n\r\n"
# Longer than any answer of Google's [bytes].
const LONGEST_REQUEST := 16384
# Sends the browser on to a page that says to go back to the game, and the
# token out of its address.
const ANSWERED := "HTTP/1.1 302 Found\r\nLocation: %s#done\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"  # not a text
const NOT_HERE := "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"  # not a text

# Opens a page in the phone's browser; the tests stand in for it.
var open_page := func(page: String) -> Error: return OS.shell_open(page)

var _server := TCPServer.new()
# What was asked, as GoogleSignIn keeps it; {} nothing.
var _asked := {}
# The browser's connections and what each has said so far: it may open one
# and say nothing.
var _callers: Array[StreamPeerTCP] = []
var _said: Array[PackedByteArray] = []


func ask(client_id: String, deletes: String = "") -> bool:
	give_up()
	# Any free port, for this phone's own apps only.
	if _server.listen(0, HERE) != OK:
		return false
	var state := APP_STATE % [_server.get_local_port(), random_text()]
	_asked = {"state": state, "nonce": random_text(), "deletes": deletes,
			"at_s": Time.get_unix_time_from_system()}
	if open_page.call(address(client_id, WEB_GAME, state, _asked["nonce"])) != OK:
		give_up()
		return false
	return true


# The app never starts anew for an answer.
func answer() -> Dictionary:
	return {}


func waiting() -> bool:
	return not _asked.is_empty()


func give_up() -> void:
	_server.stop()
	_asked = {}
	_callers.clear()
	_said.clear()


func poll() -> Dictionary:
	if not waiting():
		return {}
	if Time.get_unix_time_from_system() - float(_asked["at_s"]) > ANSWER_WITHIN_S:
		give_up()
		return {"error": ""}
	while _server.is_connection_available():
		_callers.append(_server.take_connection())
		_said.append(PackedByteArray())
	for i in range(_callers.size() - 1, -1, -1):
		var found := _hear(i)
		if not found.is_empty():
			var out := answer_to(found, _asked, Time.get_unix_time_from_system())
			give_up()
			return out
	return {}


# What caller `i` has said, once that is the answer to what was asked; {}
# if not, or not yet.
func _hear(i: int) -> Dictionary:
	var caller := _callers[i]
	caller.poll()
	var there := caller.get_available_bytes() \
			if caller.get_status() == StreamPeerTCP.STATUS_CONNECTED else -1
	if there > 0:
		_said[i].append_array(caller.get_data(there)[1])
	var text := _said[i].get_string_from_ascii()
	var found := {}
	if text.contains(REQUEST_END):
		if text.begins_with(REQUEST):
			found = parse(text.trim_prefix(REQUEST).get_slice(" ", 0))
		# Another's answer, or a browser asking for an icon.
		if found.get("state") != _asked["state"]:
			found = {}
		caller.put_data((NOT_HERE if found.is_empty() else ANSWERED % PASSING_PAGE).to_ascii_buffer())
	elif there >= 0 and _said[i].size() <= LONGEST_REQUEST:
		return {}
	caller.disconnect_from_host()
	_callers.remove_at(i)
	_said.remove_at(i)
	return found
