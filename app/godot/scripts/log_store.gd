# The last pull's data log on each track, per class (U-35): kept in the
# game's own folder between games, so a pull is laid over the last one on
# its track, even one pulled at last season's event there.
class_name LogStore
extends RefCounted

const DIR := "user://logs"


# The key of a class's logs on a track (`track` as TractorPullEvent's
# get_track_info() gives it): the same track at any event or in practice.
static func key(class_label: String, track: Dictionary) -> String:
	return ("%s %s" % [class_label, JSON.stringify(track, "", true)]).md5_text()


static func path_of(log_key: String, dir: String = DIR) -> String:
	return "%s/%s.json" % [dir, log_key]


# Keeps `data` (TractorPullRun.get_pull_log(), with the settings added) as
# the last log under `log_key`.
static func store(log_key: String, data: Dictionary, dir: String = DIR) -> void:
	DirAccess.make_dir_recursive_absolute(dir)
	var file := FileAccess.open(path_of(log_key, dir), FileAccess.WRITE)
	if file == null:
		return
	file.store_string(JSON.stringify(RunSave.plain(data)))


# The last log kept under `log_key`, as get_pull_log() gives one; {} if
# none.
static func fetch(log_key: String, dir: String = DIR) -> Dictionary:
	var path := path_of(log_key, dir)
	if not FileAccess.file_exists(path):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	return packed(parsed) if parsed is Dictionary else {}


# A log read back from JSON with its channels as packed arrays again.
static func packed(data: Dictionary) -> Dictionary:
	var out := {}
	for name: String in data:
		var value: Variant = data[name]
		if value is Array:
			out[name] = PackedInt32Array(value) if name == "gear" else PackedFloat32Array(value)
		else:
			out[name] = value
	return out
