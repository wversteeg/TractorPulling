# A save on a device whose storage is full: the old one stays whole. Run with
# files limited to 1 KiB, which cuts a longer one short as a full storage does:
#
#   (trap '' XFSZ; ulimit -f 1; godot --headless --path app/godot \
#       --script res://tests/full_storage_test.gd)
#
# Exits non-zero if a check fails (scripts/godot_test.sh runs it).
extends SceneTree

const SAVE_PATH := "user://full_storage_test_season.toml"
const LIMIT_BYTES := 1024

var _failures := 0


func _initialize() -> void:
	_play.call_deferred()


func _play() -> void:
	var pull := (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	pull.set("save_path", SAVE_PATH)
	pull.set("settings_path", "user://full_storage_test_settings.cfg")
	pull.set("guide_path", "")
	(pull.get("cloud") as CloudCareer).free()
	pull.set("cloud", CloudCareer.new())
	root.add_child(pull)
	await process_frame
	var old := "the old save"
	_expect(pull.call("_write_save", old), "a short save fits")
	# The limit is on: without it there is nothing to see here.
	var long := "x".repeat(3 * LIMIT_BYTES)
	var file := FileAccess.open(SAVE_PATH + ".probe", FileAccess.WRITE)
	file.store_string(long)
	file.close()
	_expect(FileAccess.get_file_as_string(SAVE_PATH + ".probe").length() < long.length(),
			"files are cut short here: run it as its first lines say")
	_expect(not pull.call("_write_save", long), "a save cut short is not kept")
	_expect(FileAccess.get_file_as_string(SAVE_PATH) == old, "the old save stays whole")
	_expect(not FileAccess.file_exists(SAVE_PATH + ".tmp"), "what was cut short is gone")
	pull.queue_free()
	await process_frame
	for path: String in [SAVE_PATH, SAVE_PATH + ".probe"]:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("full storage test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1
