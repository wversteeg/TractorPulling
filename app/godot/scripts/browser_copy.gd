# A second copy of the player's files (the season with the career, the
# settings, the guide) for the game in a browser, in its localStorage.
#
# Godot keeps user:// in the browser's IndexedDB: read once as the page loads,
# written some time after each save. Safari now and then cannot open it, or
# drops it while the page is in the background. Godot then goes on with an
# empty user:// (a new career, until a refresh), or saves nothing any more.
# localStorage is read and written at once, on its own.
#
# Not copied: the purchases and the ads' state, which the game has on Google
# Play only.
class_name BrowserCopy
extends RefCounted

const PREFIX := "tractor_pulling:"  # not a text


# The browser's localStorage. The tests put one of their own in its place.
class Storage:
	const READ_JS := "(() => { try { return localStorage.getItem(%s) ?? ''; } catch (e) { return ''; } })()"  # not a text
	const WRITE_JS := "(() => { try { localStorage.setItem(%s, %s); return true; } catch (e) { return false; } })()"  # not a text
	const REMOVE_JS := "(() => { try { localStorage.removeItem(%s); } catch (e) { } })()"  # not a text

	# Whether user:// was read, and is kept.
	func files_kept() -> bool:
		return OS.is_userfs_persistent()

	# The text at `key`, "" if there is none or the browser refuses.
	func read(key: String) -> String:
		var text: Variant = JavaScriptBridge.eval(READ_JS % JSON.stringify(key), true)
		return text if text is String else ""

	# False if the browser refuses (its storage off, or full).
	func write(key: String, text: String) -> bool:
		return bool(JavaScriptBridge.eval(WRITE_JS
				% [JSON.stringify(key), JSON.stringify(text)], true))

	func remove(key: String) -> void:
		JavaScriptBridge.eval(REMOVE_JS % JSON.stringify(key), true)


# None but in a browser: every other platform keeps its files itself.
static var storage: Storage = Storage.new() if OS.has_feature("web") else null
# The files begun anew because user:// could not be read, with no copy
# either: the player's own may still be there at the next launch.
static var _begun_blind := {}


# Before the files are first read: each as its copy has it, where that is
# newer or the file is not there; the others are copied.
static func restore(paths: PackedStringArray) -> void:
	if storage == null:
		return
	_begun_blind.clear()
	var kept := storage.files_kept()
	if not kept:
		print("The browser's database cannot be read: going on from the copies")  # not a text
	for path in paths:
		if path.is_empty():
			continue
		var copy := _read(path)
		var there := FileAccess.file_exists(path)
		if not kept and bool(copy.get("blind", true)):
			_begun_blind[path] = true
		if not copy.is_empty() and (not there or (not copy["blind"]
				and float(copy["at_s"]) >= FileAccess.get_modified_time(path))):
			_put_back(path, copy["text"])
			there = true
		if kept and there:
			keep(path)


# After the file at `path` is written: its copy.
static func keep(path: String) -> void:
	if storage == null or path.is_empty():
		return
	var copy := {"at_s": Time.get_unix_time_from_system(), "blind": _begun_blind.has(path),
			"text": FileAccess.get_file_as_string(path)}
	if not storage.write(_key(path), JSON.stringify(copy)):
		push_warning("the browser keeps no copy of %s" % path.get_file())
		# The file is the newer now. Their times cannot always tell (a file's
		# is in whole seconds), so the old copy goes; but not where it is all
		# there is.
		if storage.files_kept():
			storage.remove(_key(path))


# The copy of the file at `path`; {} if there is none, or not a whole one.
static func _read(path: String) -> Dictionary:
	var text := storage.read(_key(path))
	if text.is_empty():
		return {}
	var copy: Variant = JSON.parse_string(text)
	if copy is Dictionary and copy.get("at_s") is float and copy.get("blind") is bool \
			and copy.get("text") is String and not String(copy["text"]).is_empty():
		return copy
	return {}


static func _put_back(path: String, text: String) -> void:
	if FileAccess.file_exists(path) and FileAccess.get_file_as_string(path) == text:
		return
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		push_warning("cannot put %s back: %s" % [path.get_file(),
				error_string(FileAccess.get_open_error())])
		return
	file.store_string(text)
	file.close()
	print("%s put back from the browser's copy" % path.get_file())  # not a text


static func _key(path: String) -> String:
	return PREFIX + path.get_file()
