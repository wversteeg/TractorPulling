# Signing in with Google in the game on Windows: as the app on a phone does
# (AppSignIn), with a link of the game's own, which Windows gives to the
# program its registry names.
#
# Windows starts that program anew for each link: LinkLauncher, which leaves
# the link in a file for the game that waits for it. The link is in the
# registry (the player's own part of it, no administrator needed) only while
# the game waits, and is right also after the game was moved. Was the game
# closed while it waited, the link stays, to start it again; its next launch
# takes it out.
class_name WindowsSignIn
extends AppSignIn

# Marks a `state` as this game's: web/signed_in.html makes another link of it
# than for Android.
const WINDOWS_STATE := "app.windows.%s"
const LINK_PATH := "user://sign_in_link.txt"
# Kept open by the game while it waits: Windows deletes no file that is open,
# and closes it when the game ends, however that goes.
const WAITING_PATH := "user://sign_in_waiting"
const REGISTRY_PATH := "user://sign_in_link.reg"
const REGISTRY_KEY := "HKEY_CURRENT_USER\\Software\\Classes\\tractorpulling"  # not a text
const REGISTRY_HEAD := "Windows Registry Editor Version 5.00\r\n\r\n"  # not a text
# What follows "--" is never an option to Godot, whatever the link holds.
const COMMAND := "\"%s\" --headless -- \"%%1\""  # not a text
# How often the file is looked for [ms].
const LOOK_EVERY_MS := 200

# Puts a .reg file's lines in the registry, and brings the game's window to
# the front; the tests stand in for both.
var change_registry := _change_registry
var come_forward := _come_forward

var _link_path := LINK_PATH
var _open_while_waiting: FileAccess = null
var _looked_ms := -LOOK_EVERY_MS


func _init(path: String = DEFAULT_PATH, link_path: String = LINK_PATH) -> void:
	super(path)
	_link_path = link_path
	_state_mark = WINDOWS_STATE
	opened_by = _take_link


func ask(client_id: String, deletes: String = "") -> bool:
	# One of before is no answer to this.
	_take_link()
	if not change_registry.call(registered(OS.get_executable_path())):
		return false
	if not super(client_id, deletes):
		return false
	_open_while_waiting = FileAccess.open(WAITING_PATH, FileAccess.WRITE)
	return true


func poll() -> Dictionary:
	var now_ms := Time.get_ticks_msec()
	if not waiting() or now_ms - _looked_ms < LOOK_EVERY_MS:
		return {}
	_looked_ms = now_ms
	var out := super()
	if not out.is_empty():
		come_forward.call()
	return out


func give_up() -> void:
	if waiting():
		change_registry.call(REGISTRY_HEAD + "[-%s]\r\n" % REGISTRY_KEY)
	if _open_while_waiting != null:
		_open_while_waiting.close()
		_open_while_waiting = null
		DirAccess.remove_absolute(WAITING_PATH)
	super()


# Whether a game waits for an answer now (not for one that was closed).
static func game_waits() -> bool:
	return FileAccess.file_exists(WAITING_PATH) and DirAccess.remove_absolute(WAITING_PATH) != OK


# The .reg file that has Windows open the links with `program`.
static func registered(program: String) -> String:
	var command := COMMAND % program.replace("/", "\\")
	return REGISTRY_HEAD + "\r\n".join([
			"[%s]" % REGISTRY_KEY,
			"@=\"URL:Tractor Pulling\"",  # not a text
			"\"URL Protocol\"=\"\"",  # not a text
			"",
			"[%s\\shell\\open\\command]" % REGISTRY_KEY,
			"@=\"%s\"" % command.replace("\\", "\\\\").replace("\"", "\\\""),
			""])


# The link LinkLauncher left, once.
func _take_link() -> String:
	if not FileAccess.file_exists(_link_path):
		return ""
	var link := FileAccess.get_file_as_string(_link_path)
	DirAccess.remove_absolute(_link_path)
	return link


static func _change_registry(lines: String) -> bool:
	var file := FileAccess.open(REGISTRY_PATH, FileAccess.WRITE)
	if file == null:
		return false
	# UTF-16 with its mark, as Windows writes these: a folder may have any name.
	file.store_buffer(PackedByteArray([0xFF, 0xFE]))
	file.store_buffer(lines.to_utf16_buffer())
	file.close()
	# Windows' own, by its full path, not one of that name beside the game.
	var code := OS.execute(OS.get_environment("SystemRoot").path_join("System32/reg.exe"),  # not a text
			["import", ProjectSettings.globalize_path(REGISTRY_PATH)])  # not a text
	DirAccess.remove_absolute(REGISTRY_PATH)
	return code == 0


# Where Windows does not let a game take the front, its taskbar button blinks.
static func _come_forward() -> void:
	DisplayServer.window_move_to_foreground()
	DisplayServer.window_request_attention()
