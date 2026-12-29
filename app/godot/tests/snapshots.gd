# Snapshots of the pull scene from a shot list, for reviewing the look:
# each shot sets up a scripted pull (tractor, sled, track, the class's
# look and dealer model, the venue's time of day, the control layout),
# runs it to a distance without drawing it (fast, even on a software
# renderer), then draws a few frames from a camera and saves
# `<out_dir>/<shot>.png`. Needs a display (or Xvfb) and a renderer:
#
#   godot --fixed-fps 60 --rendering-method gl_compatibility --resolution 1280x720 \
#       --path app/godot --script res://tests/snapshots.gd -- \
#       res://tests/shots/pro_stock.cfg /tmp/shots [shot ...]
#
# A shot list is a ConfigFile (INI): one section per shot, [defaults]
# for what every shot shares (a section needs a key of its own: an empty
# one is dropped). Each key is optional:
#
#   tractor, sled, track   a file in res://data/<tractors|sleds|tracks>/
#                          by its name ("pro_stock"), or a res:// path
#   class                  the class's look by its name ("Pro Stock"; empty,
#                          by the tractor's protection)
#   model                  a dealer model (TractorModels: "ps_curved")
#   time, size, weather    the venue: "day", "sunset" or "evening";
#                          "club" and the bigger events' sizes; "sunny",
#                          "cloudy" or "overcast"
#   sponsors               another list of sponsors than the game's (Sponsors.LIST)
#   cheer_s                the crowd this long into a full pull's cheer [s]
#   layout                 "easy" or "pro" controls; gear the scripted gear
#   ballast                the weights drawn at a position, 0 rearmost to 1
#                          foremost (else as the tractor's file has them; the
#                          pull itself does not change)
#   at_m                   how far the sled has been pulled (0: at the start)
#   camera                 "chase", "close", "cab", "side", or
#                          "free": from `from` looking at `at`, Vector3s in
#                          track axes (x along, y left, z up) [m] from the
#                          `anchor` ("tractor", "sled" or "track"), with `fov`
#   hud                    the HUD and the touch controls shown (true);
#                          debug the HUD's debug line (false)
#   language               the HUD's, "en" or "nl"
#   throttle               the gas drawn slid open this far, 0 to 1 (the
#                          scripted driver does not touch it)
#   title                  words over the picture's top left, for the store's banner
#   jpg                    saved as a .jpg, not a .png (false)
#   size_px                the window's size, a Vector2i (else the command
#                          line's)
extends SceneTree

const CAMERAS := {"chase": CameraRig.View.CHASE, "close": CameraRig.View.CLOSE,
	"cab": CameraRig.View.CAB, "side": CameraRig.View.SIDE}
const DATA := {"tractor": "tractors", "sled": "sleds", "track": "tracks"}
# Frames drawn before the shot, so the cameras have settled where they are
# (CameraRig.FOLLOW_RATE_PER_S) and the scene is lit.
const SETTLE_FRAMES := 30
# How long a shot may run to its distance at most [frames, 60 a second].
const MOST_FRAMES := 60 * 180
# A title over a picture [px, on the game's 1280 x 720].
const TITLE_PX := 116
const TITLE_OUTLINE_PX := 23
const TITLE_LINE_SPACING_PX := -29
# For the store page's pictures.
const JPG_QUALITY := 0.92

var _pull: Node = null
# The window's size as the command line set it.
var _size_px := Vector2i.ZERO
var _camera: Camera3D = null


func _initialize() -> void:
	# The window itself: at the start the root viewport may not have its
	# size yet.
	_size_px = DisplayServer.window_get_size()
	var args := OS.get_cmdline_user_args()
	if args.size() < 2:
		push_error("usage: -- <shot list> <out dir> [shot ...]")
		quit(2)
		return
	_shoot.call_deferred(args[0], args[1], args.slice(2))


func _shoot(list_path: String, out_dir: String, only: PackedStringArray) -> void:
	var list := ConfigFile.new()
	var error := list.load(list_path)
	if error != OK:
		push_error("cannot read the shot list %s: %s" % [list_path, error_string(error)])
		quit(1)
		return
	DirAccess.make_dir_recursive_absolute(out_dir)
	var failed := 0
	for shot: String in list.get_sections():
		if shot == "defaults" or (not only.is_empty() and not only.has(shot)):
			continue
		var keys := _keys(list, "defaults")
		keys.merge(_keys(list, shot), true)
		if not await _take(shot, keys, out_dir):
			failed += 1
	quit(1 if failed > 0 else 0)


func _keys(list: ConfigFile, section: String) -> Dictionary:
	var keys := {}
	if list.has_section(section):
		for key: String in list.get_section_keys(section):
			keys[key] = list.get_value(section, key)
	return keys


func _take(shot: String, keys: Dictionary, out_dir: String) -> bool:
	root.size = keys.get("size_px", _size_px)
	_set_up(keys)
	var run: TractorPullRun = _pull.get("run")
	if run.get_snapshot().is_empty():
		push_error("%s: the pull did not set up" % shot)
		return false
	# Run to the distance undrawn: the scene's scripts and the run go on
	# frame by frame as when drawn, only the drawing waits.
	RenderingServer.render_loop_enabled = false
	var at_m := float(keys.get("at_m", 0.0))
	var frames := 0
	while _sled_x(run) < at_m and not run.is_over() and frames < MOST_FRAMES:
		await process_frame
		frames += 1
	RenderingServer.render_loop_enabled = true
	if _sled_x(run) < at_m:
		push_error("%s: the pull ended at %.1f m, short of %.1f m" % [shot, _sled_x(run), at_m])
		return false
	if keys.has("cheer_s"):
		# The crowd's cheer this long after a full pull (as for one).
		var venue: VenueView = _pull.get("venue_view")
		venue.celebrate()
		for i in roundi(float(keys["cheer_s"]) * Engine.physics_ticks_per_second):
			await process_frame
	if not _aim(keys, run):
		push_error("%s: no camera \"%s\"" % [shot, keys.get("camera", "")])
		return false
	for i in SETTLE_FRAMES:
		await process_frame
		if keys.get("camera", "") == "free":
			_aim(keys, run)
	if keys.has("throttle"):
		var gas: TouchSlider = (_pull.get("controls") as DriveControls).throttle_slider
		gas.value = float(keys["throttle"])
		gas.queue_redraw()
		await process_frame
	if keys.has("title"):
		await _write_title(str(keys["title"]))
	var image := root.get_texture().get_image()
	var path := "%s/%s.png" % [out_dir, shot]
	if keys.get("jpg", false):
		path = path.trim_suffix(".png") + ".jpg"
		image.save_jpg(path, JPG_QUALITY)
	else:
		image.save_png(path)
	print("saved ", path)
	return true


# Large words over the picture's top left, in the sky; they go
# with the scene.
func _write_title(title: String) -> void:
	var layer := CanvasLayer.new()
	var label := Label.new()
	label.text = title
	label.add_theme_font_size_override("font_size", TITLE_PX)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", TITLE_OUTLINE_PX)
	label.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	label.offset_left = TITLE_PX * 0.6
	label.offset_top = TITLE_PX * 0.2
	label.add_theme_constant_override("line_spacing", TITLE_LINE_SPACING_PX)
	layer.add_child(label)
	_pull.add_child(layer)
	for i in 2:
		await process_frame


# A new pull scene, set up as the shot asks.
func _set_up(keys: Dictionary) -> void:
	if _pull != null:
		_pull.free()
	Sponsors.use(str(keys.get("sponsors", Sponsors.LIST)))
	_pull = (load("res://scenes/pull.tscn") as PackedScene).instantiate()
	_pull.set("autoplay", true)
	_pull.set("pro", keys.get("layout", "easy") == "pro")
	for key: String in DATA:
		if keys.has(key):
			_pull.set(key + "_path", _data_path(key, str(keys[key])))
	if keys.has("gear"):
		_pull.set("autoplay_gear", int(keys["gear"]))
	_pull.set("autoplay_class", str(keys.get("class", "")))
	_pull.set("autoplay_model", str(keys.get("model", "")))
	var venue := {}
	for key: String in ["time", "size", "weather"]:
		if keys.has(key):
			venue[key] = str(keys[key])
	_pull.set("autoplay_venue", venue)
	_pull.set("language", str(keys.get("language", Texts.ENGLISH)))
	root.add_child(_pull)
	Texts.apply(_pull.get("language"))
	if keys.has("ballast"):
		var weighted: Dictionary = (_pull.get("run") as TractorPullRun).get_dimensions()
		weighted["ballast_position"] = float(keys["ballast"])
		(_pull.get("tractor_view") as TractorView).build(weighted)
	var shown: bool = keys.get("hud", true)
	for name: String in ["hud", "controls"]:
		(_pull.get(name) as CanvasItem).visible = shown
	(_pull.get("hud") as Hud).debug = bool(keys.get("debug", false))
	_camera = Camera3D.new()
	_camera.far = CameraRig.FAR_M
	_pull.add_child(_camera)


func _data_path(key: String, name: String) -> String:
	if name.begins_with("res://"):
		return name
	return "res://data/%s/%s.toml" % [DATA[key], name]


# Points the shot's camera; false if there is no such camera.
func _aim(keys: Dictionary, run: TractorPullRun) -> bool:
	var name := str(keys.get("camera", "chase"))
	var cameras: CameraRig = _pull.get("cameras")
	if CAMERAS.has(name):
		cameras.view = CAMERAS[name]
		cameras.current_camera().make_current()
		return true
	if name != "free":
		return false
	var anchor := Vector3.ZERO
	match str(keys.get("anchor", "tractor")):
		"tractor":
			anchor = Vector3(float(run.get_snapshot()["tractor_x_m"]), 0.0, 0.0)
		"sled":
			anchor = Vector3(_sled_x(run), 0.0, 0.0)
	var from: Vector3 = anchor + (keys.get("from", Vector3(-6.0, 3.0, 2.0)) as Vector3)
	var at: Vector3 = anchor + (keys.get("at", Vector3(0.0, 0.0, 1.0)) as Vector3)
	_camera.fov = float(keys.get("fov", 55.0))
	_camera.global_position = TrackSpace.point(from.x, from.y, from.z)
	_camera.look_at(TrackSpace.point(at.x, at.y, at.z), Vector3.UP)
	_camera.make_current()
	return true


func _sled_x(run: TractorPullRun) -> float:
	return float(run.get_snapshot().get("pulled_m", 0.0))
