# The second copy the game in a browser keeps of the player's files
# (BrowserCopy): put back when the browser loses or cannot read the files,
# and never over a career that was only out of reach.
# Run: godot --headless --path app/godot --script res://tests/browser_copy_test.gd
extends SceneTree

const PATH := "user://browser_copy_test.toml"

var _failures := 0


class FakeStorage extends BrowserCopy.Storage:
	var kept := true
	var full := false
	var texts := {}

	func files_kept() -> bool:
		return kept

	func read(key: String) -> String:
		return texts.get(key, "")

	func write(key: String, text: String) -> bool:
		if not full:
			texts[key] = text
		return not full

	func remove(key: String) -> void:
		texts.erase(key)


func _initialize() -> void:
	_check_lost_files()
	_check_begun_blind()
	_check_stale_files()
	_check_broken_copy()
	_check_settings_and_guide()
	BrowserCopy.storage = null
	_remove()
	print("browser copy test: %d failure(s)" % _failures)
	quit(1 if _failures > 0 else 0)


func _expect(ok: bool, what: String) -> void:
	if not ok:
		printerr("FAILED: ", what)
		_failures += 1


func _remove() -> void:
	if FileAccess.file_exists(PATH):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(PATH))


func _write(text: String) -> void:
	var file := FileAccess.open(PATH, FileAccess.WRITE)
	file.store_string(text)
	file.close()


func _save(text: String) -> void:
	_write(text)
	BrowserCopy.keep(PATH)


func _text() -> String:
	return FileAccess.get_file_as_string(PATH) if FileAccess.file_exists(PATH) else ""


func _launch(storage: FakeStorage, kept: bool) -> void:
	storage.kept = kept
	BrowserCopy.storage = storage
	BrowserCopy.restore([PATH, ""])


func _check_lost_files() -> void:
	var storage := FakeStorage.new()
	# A career from before the copies: copied at the first launch.
	_write("career ë \"1\"\n")
	_launch(storage, true)
	_remove()
	_launch(storage, false)
	_expect(_text() == "career ë \"1\"\n", "files out of reach: the career goes on from its copy")
	# Pulled on without the files, which come back as they were.
	_save("career 2")
	_write("career 1")
	_launch(storage, true)
	_expect(_text() == "career 2", "the files back: the newer copy counts")
	_remove()
	_launch(storage, true)
	_expect(_text() == "career 2", "files gone: the career goes on from its copy")


func _check_begun_blind() -> void:
	var storage := FakeStorage.new()
	_remove()
	_launch(storage, false)
	_expect(_text().is_empty(), "no files and no copy: nothing to put back")
	_save("new career")
	_remove()
	_launch(storage, false)
	_expect(_text() == "new career", "a browser without a database keeps the career in its copy")
	_save("new career 2")
	_write("own career")
	_launch(storage, true)
	_expect(_text() == "own career", "a career begun blind never replaces the player's own")
	_remove()
	_launch(storage, false)
	_expect(_text() == "own career", "the player's own career is copied then")
	# Begun blind, and the files are kept again but hold none: it is the
	# player's own from then on.
	storage = FakeStorage.new()
	_remove()
	_launch(storage, false)
	_save("new career")
	_remove()
	_launch(storage, true)
	_write("older")
	_launch(storage, true)
	_expect(_text() == "new career", "a career put back into kept files is the player's own")


func _check_stale_files() -> void:
	var storage := FakeStorage.new()
	_write("career 1")
	_launch(storage, true)
	# The copy could not be written: the file is the newer.
	storage.full = true
	_save("career 2")
	storage.full = false
	_launch(storage, true)
	_expect(_text() == "career 2", "an older copy does not replace the file, in the same second")
	# But with no files kept, an older copy is better than none.
	_launch(storage, false)
	storage.full = true
	_save("career 3")
	storage.full = false
	_remove()
	_launch(storage, false)
	_expect(_text() == "career 2", "the last copy stays where there is nothing else")


func _check_broken_copy() -> void:
	for broken: String in ["not json", "[]", "{\"at_s\": 9e12, \"blind\": false}",
			"{\"at_s\": 9e12, \"blind\": false, \"text\": \"\"}"]:
		var storage := FakeStorage.new()
		storage.texts[BrowserCopy.PREFIX + PATH.get_file()] = broken
		_write("career")
		_launch(storage, true)
		_expect(_text() == "career", "a broken copy is left alone: " + broken)


func _check_settings_and_guide() -> void:
	var storage := FakeStorage.new()
	BrowserCopy.storage = storage
	var settings := GameSettings.new()
	settings.pro = true
	settings.write(PATH)
	_remove()
	_launch(storage, false)
	_expect(GameSettings.read(PATH).pro, "the settings are copied")
	_remove()
	var guide := Guide.read(PATH)
	guide.begin()
	_remove()
	_launch(storage, false)
	_expect(Guide.read(PATH).on, "the guide is copied")
