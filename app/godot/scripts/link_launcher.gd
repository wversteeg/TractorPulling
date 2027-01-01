# The first scene on Windows, where a link of the game's (WindowsSignIn)
# starts the program anew, without a window: leaves the link for the game that
# waits for it, and ends. Was that game closed meanwhile, it is started again
# and finds the link. Without a link: on to the game.
class_name LinkLauncher
extends Node

const GAME := "res://scenes/pull.tscn"

# The tests stand in for these.
var arguments := OS.get_cmdline_user_args()
var link_path := WindowsSignIn.LINK_PATH
var game_waits := WindowsSignIn.game_waits
var start_game := func() -> void: OS.create_process(OS.get_executable_path(), [])
var play := func() -> void: get_tree().change_scene_to_file(GAME)
var end := func() -> void: get_tree().quit()


func _ready() -> void:
	var link := link_in(arguments)
	if link.is_empty():
		play.call_deferred()
		return
	# A game that is busy takes it later; one that starts finds it there.
	# Asked first: once it has the link, a game waits no more.
	var waits: bool = game_waits.call()
	if leave(link) and not waits:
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
