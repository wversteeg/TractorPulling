# Where the track ends: the clay runs out 30 m past the 100 m line, and a
# pile of dirt lies across the lane from there (130 to 140 m on a 100 m
# track): a tractor can drive over it. Past the pile stand the event's trailers:
# a plain box trailer, and at a club or a big event a generator and a
# trailer with a big LED screen facing the start; beside them a row of
# pop-up tents.
#
# The screen shows another camera during the run: a TV camera beside the
# track that follows the tractor (show_live()), drawn into a small
# SubViewport a few times a second, for a phone's frame. After the run it
# shows the day's standings (show_standings()): text over a dark panel, the
# 3D off.
class_name TrackEnd
extends Node3D

# The pile: from this far past the track's end (where the clay ends), this
# long, this high, and this much wider than the clay strip on each side [m].
const PILE_FROM_M := 30.0
const PILE_LENGTH_M := 10.0
const PILE_HEIGHT_M := 2.6
const PILE_PAST_STRIP_M := 2.0
# Its ends slope down over this length, within that width [m].
const PILE_END_M := 4.0
const PILE_DARKER := 0.15
# One tile of its dirt's picture [m].
const PILE_TEXTURE_M := 4.0
# The trailers stand this far past the pile's far foot [m].
const TRAILERS_PAST_PILE_M := 8.0
# A trailer: its depth along the track, height and length across it, its
# wheels' radius and width, how far they stand either side of its middle
# (a tandem axle), and its drawbar's length [m].
const TRAILER_SIZE_M := Vector3(2.4, 2.6, 7.0)
const TRAILER_WHEEL_M := 0.4
const TRAILER_WHEEL_WIDTH_M := 0.3
const TRAILER_AXLES_APART_M := 1.2
const DRAWBAR_M := 1.6
const TYRE := Color(0.06, 0.06, 0.06)
const DRAWBAR := Color(0.2, 0.2, 0.2)
# The trailers stand in a row across the track, from this far right of the
# clay strip, this far apart (drawbar to tail), each a step further from
# the pile; the screen trailer left of the middle, this far over [m].
const TRAILERS_OUT_M := 1.0
const TRAILER_GAP_M := 1.5
const TRAILER_STEP_BACK_M := 2.0
const SCREEN_LEFT_SHARE := 0.25
# The screen trailer's base, and how high its mast lifts it [m].
const SCREEN_BASE_HEIGHT_M := 1.2
const BOX_TRAILER := Color(0.9, 0.9, 0.88)
const GENERATOR := Color(0.85, 0.65, 0.12)
const SCREEN_TRAILER := Color(0.75, 0.76, 0.78)
# The pop-up tents: square, this wide, their legs this high and their
# roofs' peak over that; in a row on the left past the pile, from this far
# out of the strip, this far apart; their roofs' colours in turn [m].
const TENT_M := 3.0
const TENT_LEGS_M := 2.1
const TENT_PEAK_M := 0.8
const TENTS_PAST_PILE_M := 4.5
const TENTS_OUT_M := 2.0
const TENT_GAP_M := 0.5
const TENT_LEG := Color(0.75, 0.76, 0.78)
const TENT_ROOFS: Array[Color] = [Color(0.92, 0.92, 0.9), Color(0.15, 0.35, 0.75),
		Color(0.8, 0.12, 0.1), Color(0.2, 0.55, 0.25)]
# The screen: its size, how high its foot stands, and its frame [m].
const SCREEN_SIZE_M := Vector2(6.4, 3.6)
const SCREEN_FOOT_M := 4.2
const SCREEN_FRAME_M := 0.25
# What it shows: this many pixels, redrawn a few times a second during the
# run (Graphics.SCREEN_RATE_HZ) and only while the screen is in view: a
# second view of the scene costs a frame. At least this many frames apart,
# or a device too slow for the rate would draw the scene twice in every
# frame, and be slower still. Its models coarser sooner, as small as they
# are on it [px, frames, px].
const SCREEN_PIXELS := Vector2i(384, 216)
const SCREEN_FRAMES_APART := 5
const SCREEN_LOD_THRESHOLD_PX := 2.0
const SCREEN_GLOW := 1.4
# The TV camera: beside the track on the right, this far out from the
# middle, this high, this far ahead of the tractor, and its field of view
# [m, m, m, deg].
const TV_OUT_M := 13.0
const TV_HEIGHT_M := 3.5
const TV_AHEAD_M := 6.0
const TV_FOV_DEG := 32.0
# The standings: this many lines, the title and the panel's colours.
const STANDINGS_LINES := 7
const STANDINGS_TITLE := "TODAY'S STANDINGS"
const PANEL := Color(0.02, 0.03, 0.08)
const TITLE := Color(1.0, 0.75, 0.15)
const LINE_TEXT := Color(0.93, 0.94, 0.96)
# The live picture's caption, as television shows it: a dark bar along its
# foot, this high, this far in from the edges, with the puller's name and
# the distance [px].
const CAPTION_HEIGHT_PX := 34
const CAPTION_IN_PX := 10
# The caption's text: in from the bar's ends and edges, and its size [px].
const CAPTION_TEXT_IN_PX := Vector2(10, 2)
const CAPTION_FONT_PX := 22
const CAPTION_BAR := Color(0.02, 0.03, 0.08, 0.85)

var _screen_view: SubViewport = null
var _face: MeshInstance3D = null
var _tv: Camera3D = null
var _standings: Control = null
var _standings_text: Label = null
var _caption: ColorRect = null
var _caption_text: Label = null
var _mode := "none"
var _lines := PackedStringArray()
var _since_s := 0.0
var _since_frames := 0
var _redraws := 0
var _lane_m := 12.0
var _pile_at_m := Vector2.ZERO
var _ridge_m := 0.0
var _trailers := 0
var _tents := 0
# Each tent's middle, x down the track and y to the left [m].
var _tent_spots: Array[Vector2] = []


# Built for a track `length_m` long with a lane `lane_m` wide, the clay in
# `shades` (VenueView.track_colours()), `strip_m` wide; `trailers` of them
# (the box trailer first, then a generator), a screen if `screen`, and
# `tents` pop-up tents.
func build(length_m: float, lane_m: float, strip_m: float, shades: Array[Color],
		trailers: int, screen: bool, tents: int) -> void:
	for child: Node in get_children():
		child.free()
	_screen_view = null
	_tv = null
	_mode = "none"
	_lane_m = lane_m
	var from_m := length_m + PILE_FROM_M
	_pile_at_m = Vector2(from_m, from_m + PILE_LENGTH_M)
	_add_pile(from_m, strip_m, shades)
	var at_m := from_m + PILE_LENGTH_M + TRAILERS_PAST_PILE_M
	_trailers = 0
	var colours: Array[Color] = [BOX_TRAILER, GENERATOR]
	# Each trailer's middle: half its length out from where the last one's
	# drawbar ends, with a gap between.
	var y_m := -(strip_m / 2.0 + TRAILERS_OUT_M + TRAILER_SIZE_M.z / 2.0)
	for i in mini(trailers, colours.size()):
		_add_trailer(at_m + TRAILER_STEP_BACK_M * i, y_m, colours[i])
		y_m -= TRAILER_SIZE_M.z + DRAWBAR_M + TRAILER_GAP_M
		_trailers += 1
	if screen:
		_add_screen(at_m, strip_m * SCREEN_LEFT_SHARE)
	_tents = 0
	_tent_spots.clear()
	for i in tents:
		_add_tent(from_m + PILE_LENGTH_M + TENTS_PAST_PILE_M,
				strip_m / 2.0 + TENTS_OUT_M + TENT_M / 2.0 + (TENT_M + TENT_GAP_M) * i,
				TENT_ROOFS[i % TENT_ROOFS.size()])
		_tents += 1


# Where the pile lies along the track, from and to [m].
func pile_at_m() -> Vector2:
	return _pile_at_m


# The pile as the tractor drives over it (TractorPullRun.set_pile()).
func pile() -> Dictionary:
	return {"x_m": (_pile_at_m.x + _pile_at_m.y) / 2.0, "height_m": PILE_HEIGHT_M,
			"length_m": PILE_LENGTH_M, "ridge_m": _ridge_m, "end_m": PILE_END_M}


func tent_spots() -> Array[Vector2]:
	return _tent_spots


func tent_count() -> int:
	return _tents


func trailer_count() -> int:
	return _trailers


func has_screen() -> bool:
	return _screen_view != null


# "live", "standings" or "none" (no screen, or nothing shown yet).
func screen_mode() -> String:
	return _mode


func screen_lines() -> PackedStringArray:
	return _lines


# The ridge across the track: a prism of the track's own clay, a little
# darker for being turned over and piled up.
func _add_pile(from_m: float, strip_m: float, shades: Array[Color]) -> void:
	_ridge_m = strip_m + 2.0 * (PILE_PAST_STRIP_M - PILE_END_M)
	var dirt := StandardMaterial3D.new()
	dirt.albedo_texture = Art.ground_texture(shades[0].darkened(PILE_DARKER),
			shades[1].darkened(PILE_DARKER), 0.08, 17)
	dirt.normal_enabled = true
	dirt.normal_texture = Art.ground_normal(0.1, 18, 6.0)
	dirt.roughness = 1.0
	var heap := Art.instance(_heap_mesh(), dirt)
	heap.name = "Pile"  # not a text
	heap.position = TrackSpace.point(from_m + PILE_LENGTH_M / 2.0, 0.0, 0.0)
	add_child(VenueView.quiet(heap))
	# Lumps along its foot, so it reads as a heap and not a wedge.
	var lumps: Array[Transform3D] = []
	var y_m := -strip_m / 2.0
	var i := 0
	while y_m < strip_m / 2.0:
		var x_m := from_m + (0.6 if i % 2 == 0 else PILE_LENGTH_M - 0.6)
		var size_m := 0.5 + 0.25 * float(i % 3)
		lumps.append(Transform3D(Basis().scaled(Vector3(size_m * 1.6, size_m, size_m * 1.3)),
				TrackSpace.point(x_m, y_m, 0.1)))
		y_m += 1.7
		i += 1
	var sphere := SphereMesh.new()
	sphere.radial_segments = 8
	sphere.rings = 4
	add_child(VenueView.quiet(Art.many(sphere, lumps, dirt)))


# The pile round its middle: two long flanks up to the ridge across the
# track and a slope down at either end.
func _heap_mesh() -> ArrayMesh:
	var foot_m := PILE_LENGTH_M / 2.0
	var out_m := _ridge_m / 2.0 + PILE_END_M
	var left := TrackSpace.point(0.0, _ridge_m / 2.0, PILE_HEIGHT_M)
	var right := TrackSpace.point(0.0, -_ridge_m / 2.0, PILE_HEIGHT_M)
	var near_left := TrackSpace.point(-foot_m, out_m, 0.0)
	var near_right := TrackSpace.point(-foot_m, -out_m, 0.0)
	var far_left := TrackSpace.point(foot_m, out_m, 0.0)
	var far_right := TrackSpace.point(foot_m, -out_m, 0.0)
	var surface := SurfaceTool.new()
	surface.begin(Mesh.PRIMITIVE_TRIANGLES)
	# Each seen from outside clockwise, as Godot has a front face.
	for corners: Array[Vector3] in [
			[near_left, left, right, near_right] as Array[Vector3],
			[far_right, right, left, far_left] as Array[Vector3],
			[far_left, left, near_left] as Array[Vector3],
			[near_right, right, far_right] as Array[Vector3]]:
		var normal := (corners[2] - corners[0]).cross(corners[1] - corners[0]).normalized()
		for i in corners.size() - 2:
			for at: Vector3 in [corners[0], corners[i + 1], corners[i + 2]]:
				surface.set_normal(normal)
				surface.set_uv(Vector2(at.x, at.z) / PILE_TEXTURE_M)
				surface.add_vertex(at)
	surface.generate_tangents()
	return surface.commit()


# A box trailer facing across the track, its drawbar to the right.
func _add_trailer(x_m: float, y_m: float, colour: Color) -> void:
	var trailer := Node3D.new()
	trailer.position = TrackSpace.point(x_m, y_m, 0.0)
	add_child(trailer)
	var body := Art.box(Vector3(TRAILER_SIZE_M.z, TRAILER_SIZE_M.y, TRAILER_SIZE_M.x), colour, 0.6)
	body.position = Vector3(0.0, TRAILER_WHEEL_M * 2.0 + TRAILER_SIZE_M.y / 2.0, 0.0)
	trailer.add_child(VenueView.quiet(body))
	_add_running_gear(trailer)


# A pop-up tent: four legs, a valance round the top and a pyramid roof in
# `roof`, at (`x_m`, `y_m`) on the track's ground.
func _add_tent(x_m: float, y_m: float, roof: Color) -> void:
	_tent_spots.append(Vector2(x_m, y_m))
	var tent := Node3D.new()
	tent.position = TrackSpace.point(x_m, y_m, 0.0)
	add_child(tent)
	var half_m := TENT_M / 2.0
	for along: float in [-1.0, 1.0]:
		for across: float in [-1.0, 1.0]:
			var leg := Art.box(Vector3(0.05, TENT_LEGS_M, 0.05), TENT_LEG, 0.4, 0.6)
			leg.position = Vector3(across * half_m, TENT_LEGS_M / 2.0, along * half_m)
			tent.add_child(VenueView.quiet(leg))
	var valance := Art.box(Vector3(TENT_M, 0.25, TENT_M), roof, 0.8)
	valance.position = Vector3(0.0, TENT_LEGS_M - 0.125, 0.0)
	tent.add_child(VenueView.quiet(valance))
	# A four-sided cone: the roof's corners over the legs.
	var pyramid := Art.cylinder_mesh(0.02, half_m * sqrt(2.0), TENT_PEAK_M, 4)
	var cover := Art.instance(pyramid, Art.material(roof, 0.8))
	cover.rotation.y = PI / 4.0
	cover.position = Vector3(0.0, TENT_LEGS_M + TENT_PEAK_M / 2.0, 0.0)
	tent.add_child(VenueView.quiet(cover))


# A trailer's wheels (two axles under its middle, a wheel at each end) and
# its drawbar to the right, under `trailer` (lying across the track).
func _add_running_gear(trailer: Node3D) -> void:
	for along: float in [-1.0, 1.0]:
		for side: float in [-1.0, 1.0]:
			var wheel := Art.cylinder(TRAILER_WHEEL_M, TRAILER_WHEEL_WIDTH_M, TYRE, 16)
			wheel.rotation.x = PI / 2.0
			wheel.position = Vector3(along * TRAILER_AXLES_APART_M / 2.0, TRAILER_WHEEL_M,
					side * TRAILER_SIZE_M.x / 2.0)
			trailer.add_child(VenueView.quiet(wheel))
	var drawbar := Art.box(Vector3(DRAWBAR_M, 0.12, 0.12), DRAWBAR)
	drawbar.position = Vector3(TRAILER_SIZE_M.z / 2.0 + DRAWBAR_M / 2.0, TRAILER_WHEEL_M * 2.0, 0.0)
	trailer.add_child(VenueView.quiet(drawbar))


# The screen trailer: a mast lifting the screen high over the pile, facing
# the start line; what it shows is drawn into a SubViewport.
func _add_screen(x_m: float, y_m: float) -> void:
	var foot := TrackSpace.point(x_m, y_m, 0.0)
	var trailer := Node3D.new()
	trailer.position = foot
	add_child(trailer)
	var base := Art.box(Vector3(TRAILER_SIZE_M.z, SCREEN_BASE_HEIGHT_M, TRAILER_SIZE_M.x),
			SCREEN_TRAILER, 0.5)
	base.position = Vector3(0.0, TRAILER_WHEEL_M * 2.0 + SCREEN_BASE_HEIGHT_M / 2.0, 0.0)
	trailer.add_child(VenueView.quiet(base))
	_add_running_gear(trailer)
	var deck_m := TRAILER_WHEEL_M * 2.0 + SCREEN_BASE_HEIGHT_M
	var mast := Art.box(Vector3(0.35, SCREEN_FOOT_M - deck_m, 0.35), DRAWBAR, 0.5, 0.5)
	mast.position = foot + Vector3(0.0, (SCREEN_FOOT_M + deck_m) / 2.0, 0.0)
	add_child(VenueView.quiet(mast))
	var middle := foot + Vector3(0.0, SCREEN_FOOT_M + SCREEN_SIZE_M.y / 2.0, 0.0)
	var frame := Art.box(Vector3(SCREEN_SIZE_M.x + 2.0 * SCREEN_FRAME_M,
			SCREEN_SIZE_M.y + 2.0 * SCREEN_FRAME_M, 0.3), Color(0.03, 0.03, 0.04), 0.4)
	frame.position = middle
	add_child(VenueView.quiet(frame))

	_screen_view = SubViewport.new()
	_screen_view.size = SCREEN_PIXELS
	_screen_view.render_target_update_mode = SubViewport.UPDATE_ONCE
	_screen_view.positional_shadow_atlas_size = 0
	_screen_view.mesh_lod_threshold = SCREEN_LOD_THRESHOLD_PX
	add_child(_screen_view)
	_tv = Camera3D.new()
	_tv.fov = TV_FOV_DEG
	_tv.far = 600.0
	_screen_view.add_child(_tv)
	_add_standings_panel()
	_add_caption()

	var quad := QuadMesh.new()
	quad.size = SCREEN_SIZE_M
	var glow := StandardMaterial3D.new()
	glow.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	glow.albedo_texture = _screen_view.get_texture()
	glow.albedo_color = Color(SCREEN_GLOW, SCREEN_GLOW, SCREEN_GLOW)
	_face = Art.instance(quad, glow)
	# A quad faces +z: in TrackSpace towards the start line.
	_face.position = middle + Vector3(0.0, 0.0, 0.16)
	add_child(VenueView.quiet(_face))
	show_standings(PackedStringArray())


func _add_standings_panel() -> void:
	_standings = ColorRect.new()
	(_standings as ColorRect).color = PANEL
	_standings.size = Vector2(SCREEN_PIXELS)
	_screen_view.add_child(_standings)
	var title := Label.new()
	title.text = STANDINGS_TITLE
	title.position = Vector2(12, 6)
	title.add_theme_font_size_override("font_size", 26)
	title.add_theme_color_override("font_color", TITLE)
	_standings.add_child(title)
	_standings_text = Label.new()
	_standings_text.position = Vector2(12, 40)
	_standings_text.size = Vector2(SCREEN_PIXELS) - Vector2(24, 46)
	_standings_text.add_theme_font_size_override("font_size", 20)
	_standings_text.add_theme_color_override("font_color", LINE_TEXT)
	_standings_text.clip_text = true
	_standings.add_child(_standings_text)


func _add_caption() -> void:
	_caption = ColorRect.new()
	_caption.color = CAPTION_BAR
	_caption.position = Vector2(CAPTION_IN_PX, SCREEN_PIXELS.y - CAPTION_HEIGHT_PX - CAPTION_IN_PX)
	_caption.size = Vector2(SCREEN_PIXELS.x - 2 * CAPTION_IN_PX, CAPTION_HEIGHT_PX)
	_caption.visible = false
	_screen_view.add_child(_caption)
	_caption_text = Label.new()
	_caption_text.position = CAPTION_TEXT_IN_PX
	_caption_text.size = _caption.size - 2 * CAPTION_TEXT_IN_PX
	_caption_text.add_theme_font_size_override("font_size", CAPTION_FONT_PX)
	_caption_text.add_theme_color_override("font_color", LINE_TEXT)
	_caption_text.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_caption_text.clip_text = true
	_caption.add_child(_caption_text)


# The caption for the live picture: who pulls (none in practice) and how
# far the sled is down the track.
static func caption(name: String, pulled_m: float) -> String:
	var distance := EventTexts.metres(maxf(pulled_m, 0.0))
	return distance if name.is_empty() else "%s   %s" % [name, distance]


# What the live picture's caption says, "" when none shows (for the tests).
func caption_shown() -> String:
	return _caption_text.text if _caption != null and _caption.visible else ""


# During the run: the TV camera follows `target` (the tractor, in Godot's
# space) from beside the track, a little ahead of it; the screen redrawn
# when it is due (_redraw_due()).
func show_live(target: Vector3, delta: float, caption_text := "") -> void:
	if _screen_view == null:
		return
	if _mode != "live":
		_mode = "live"
		_standings.visible = false
		_screen_view.disable_3d = false
		_since_s = INF
		_since_frames = SCREEN_FRAMES_APART
	_since_s += delta
	_since_frames += 1
	# The camera follows on every frame, redrawn or not: WarmUp draws through
	# it between redraws. Godot's -z is down the track, -x the track's right.
	var along_m := -target.z
	_tv.position = TrackSpace.point(along_m + TV_AHEAD_M, -TV_OUT_M - _lane_m / 2.0, TV_HEIGHT_M)
	_tv.look_at(target + Vector3(0.0, 1.2, 0.0), Vector3.UP)
	if not _redraw_due():
		return
	_since_s = 0.0
	_since_frames = 0
	_redraws += 1
	_caption.visible = not caption_text.is_empty()
	_caption_text.text = caption_text
	_screen_view.render_target_update_mode = SubViewport.UPDATE_ONCE


# Draws the live picture anew this frame, due or not, seen or not: its
# shaders are compiled then, not as the screen comes into view (WarmUp).
func draw_anew() -> void:
	if _screen_view != null and _mode == "live":
		_screen_view.render_target_update_mode = SubViewport.UPDATE_ONCE


# The TV camera, null at a track without a big screen.
func camera() -> Camera3D:
	return _tv if _screen_view != null else null


# The live picture is old enough, in time and in frames, and seen.
func _redraw_due() -> bool:
	return _since_s >= 1.0 / Graphics.SCREEN_RATE_HZ[Graphics.level] \
			and _since_frames >= SCREEN_FRAMES_APART and _screen_in_view()


# Whether any of the screen is in the camera's view, from its front: not
# with all its corners outside one side of the view; yes without a camera.
func _screen_in_view() -> bool:
	var camera := get_viewport().get_camera_3d() if is_inside_tree() else null
	if camera == null:
		return true
	if _face.to_local(camera.global_position).z <= 0.0:
		return false
	var corners: Array[Vector3] = []
	for corner: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		corners.append(_face.to_global(Vector3(corner.x * SCREEN_SIZE_M.x / 2.0,
				corner.y * SCREEN_SIZE_M.y / 2.0, 0.0)))
	# The planes of the view face outward.
	return not camera.get_frustum().any(func(side: Plane) -> bool:
			return corners.all(func(at: Vector3) -> bool: return side.is_point_over(at)))


# How often the live picture has been drawn (for the tests).
func redraws() -> int:
	return _redraws


# After the run: the day's standings, a line per puller from the top
# (EventTexts.standing_rows()), as many as fit; the 3D off.
func show_standings(rows: Array) -> void:
	if _screen_view == null:
		return
	_mode = "standings"
	_caption.visible = false
	_lines = PackedStringArray()
	for row: PackedStringArray in rows.slice(0, STANDINGS_LINES):
		_lines.append("%s %s  %s" % [row[0].lpad(3), row[1], row[2]])
	_standings_text.text = "\n".join(_lines) if not _lines.is_empty() else "No pulls yet."
	_standings.visible = true
	_screen_view.disable_3d = true
	_screen_view.render_target_update_mode = SubViewport.UPDATE_ONCE
