# The first scene on Windows, where a link of the game's (WindowsSignIn)
# starts the program anew, without a window: leaves the link for the game that
# waits for it, and ends. Was that game closed meanwhile, it is started again
# and finds the link. Without a link: on to the game.
class_name LinkLauncher
extends Node

const GAME := "res://scenes/pull.tscn"
# A game that waits has taken the link within this [s].
const TAKEN_WITHIN_S := 3.0

# The tests stand in for these.
var arguments := OS.get_cmdline_user_args()
var link_path := WindowsSignIn.LINK_PATH
var taken_within_s := TAKEN_WITHIN_S
var start_game := func() -> void: OS.create_process(OS.get_executable_path(), [])
var play := func() -> void: get_tree().change_scene_to_file(GAME)
var end := func() -> void: get_tree().quit()


func _ready() -> void:
	var link := link_in(arguments)
	if link.is_empty():
		play.call_deferred()
		return
	if leave(link):
		await _taken()
		# Left there for the game to find as it starts.
		if FileAccess.file_exists(link_path):
			start_game.call()
	end.call()


static func link_in(given: PackedStringArray) -> String:
	return given[0] if given.size() == 1 and given[0].begins_with(AppSignIn.LINK) else ""


# Written beside it and then renamed: the game never reads half a link.
func leave(link: String) -> bool:
	var written := link_path + ".tmp"
	var file := FileAccess.open(written, FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(link)
	file.close()
	return DirAccess.rename_absolute(written, link_path) == OK


func _taken() -> void:
	var until_ms := Time.get_ticks_msec() + int(taken_within_s * 1000.0)
	while FileAccess.file_exists(link_path) and Time.get_ticks_msec() < until_ms:
		await get_tree().process_frame
