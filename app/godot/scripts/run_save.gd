# A pull saved for diagnosis (the log screen's "Save"): one JSON file with
# all of it, so the pull can be studied, and played again, away from the
# game: the game's build and platform; where it was pulled (the career's
# class and level, the event or practice, the screen's title); the
# player's settings; the tractor, sled, ground and rules exactly as the
# run was set up (TractorPullRun.get_run_setup()); the garage as bought;
# the inputs of every frame (get_frames()); the result and its state
# hash; and the data log (get_pull_log()), the one before it too.
class_name RunSave
extends RefCounted

const FORMAT := "tractor-pulling-run"
const VERSION := 1
const FOLDER := "TractorPulling"  # not a text
const FALLBACK_DIR := "user://runs"
# write()'s answers but for a path.
const DOWNLOADED := "downloaded"
const PERMISSION_ASKED := "permission asked"  # not a text
const MANAGE_STORAGE := "android.permission.MANAGE_EXTERNAL_STORAGE"  # not a text
const WRITE_STORAGE := "android.permission.WRITE_EXTERNAL_STORAGE"  # not a text


# The file's contents. `context` is what the game knows of where the pull
# was pulled and how it is played (the settings); `pull_log` the run's log
# (get_pull_log(), with the settings the game adds), `previous_log` the one
# before it.
static func build(run: TractorPullRun, context: Dictionary, pull_log: Dictionary,
		previous_log: Dictionary) -> Dictionary:
	return {
		"format": FORMAT,
		"version": VERSION,
		"saved_at": Time.get_datetime_string_from_system(true),
		"build": BuildInfo.describe(),
		"platform": OS.get_name(),
		"context": plain(context),
		"result": plain(run.get_result()),
		"state_hash": run.get_state_hash(),
		"setup": plain(run.get_run_setup()),
		"dimensions": plain(run.get_dimensions()),
		"frames": plain(run.get_frames()),
		"log": plain(pull_log),
		"previous_log": plain(previous_log),
	}


# `value` with every packed array as a plain Array, so JSON writes it.
static func plain(value: Variant) -> Variant:
	if value is Dictionary:
		var out := {}
		for key: Variant in value:
			out[str(key)] = plain(value[key])
		return out
	if value is Array:
		var out: Array = []
		for item: Variant in value:
			out.append(plain(item))
		return out
	if typeof(value) in [TYPE_PACKED_FLOAT32_ARRAY, TYPE_PACKED_FLOAT64_ARRAY,
			TYPE_PACKED_INT32_ARRAY, TYPE_PACKED_INT64_ARRAY, TYPE_PACKED_STRING_ARRAY,
			TYPE_PACKED_BYTE_ARRAY]:
		return Array(value)
	if value is Vector2:
		return [value.x, value.y]
	if value is Vector3:
		return [value.x, value.y, value.z]
	if value is Color:
		return (value as Color).to_html()
	if value is Object:
		return str(value)
	return value


static func to_json(save: Dictionary) -> String:
	return JSON.stringify(save, "", false, true)


# A file name for a pull saved now.
static func file_name() -> String:
	var stamp := Time.get_datetime_string_from_system(false).replace(":", "-").replace("T", "_")
	return "pull_%s.json" % stamp


# Writes `text` where the player can get at it: the browser's download in
# the web build; else the device's Downloads folder (in a folder of its
# own), or, but on Android, the game's own folder if that cannot be
# written. On Android the game's own folder is out of the player's reach,
# so a Downloads folder it may not write asks for the storage permission
# instead (all files access from Android 11, which opens the system's
# setting; the storage permission before) and the player saves again; not
# in the Google Play build from Android 11, which may not ask for it.
# Returns where it went (a path, or DOWNLOADED), PERMISSION_ASKED, or ""
# if nowhere.
static func write(text: String, name: String) -> String:
	if OS.has_feature("web"):
		JavaScriptBridge.download_buffer(text.to_utf8_buffer(), name, "application/json")
		return DOWNLOADED
	var android := OS.has_feature("android")
	for dir: String in folders(OS.get_system_dir(OS.SYSTEM_DIR_DOWNLOADS), android):
		if DirAccess.make_dir_recursive_absolute(dir) != OK:
			continue
		var path := dir.path_join(name)
		var file := FileAccess.open(path, FileAccess.WRITE)
		if file == null:
			continue
		file.store_string(text)
		file.close()
		return ProjectSettings.globalize_path(path)
	# request_permissions() is true when there is nothing left to ask for: the
	# Google Play build has no all files access to give (export_presets.cfg).
	if android and not storage_granted() and not OS.request_permissions():
		return PERMISSION_ASKED
	return ""


# Where a save is tried, in order, for the device's Downloads folder
# (`downloads`, "" if it has none).
static func folders(downloads: String, android: bool) -> PackedStringArray:
	var out := PackedStringArray()
	if not downloads.is_empty():
		out.append(downloads.path_join(FOLDER))
	if not android:
		out.append(FALLBACK_DIR)
	return out


# Whether Android lets the game write to the Downloads folder.
static func storage_granted() -> bool:
	var granted := OS.get_granted_permissions()
	return granted.has(MANAGE_STORAGE) or granted.has(WRITE_STORAGE)


# What the player is told of a save (write()'s answer).
static func describe(where: String) -> String:
	if where.is_empty():
		return "The pull could not be saved"
	if where == DOWNLOADED:
		return "Saved: the browser downloads the pull"
	if where == PERMISSION_ASKED:
		return "Not saved: allow the game access to files, then save again"
	return Texts.t("Saved to %s") % where
