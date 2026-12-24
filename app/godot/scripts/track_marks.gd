# What a pull leaves in the clay: the rear tires' ruts, printed with their
# lugs, and behind the sled the wide band it leaves, both in the track's own
# shades. A sled with knives under its pan leaves the band ploughed: a
# furrow behind each knife, the loosened dirt between them darker (damper,
# from below), and clods the knives broke loose lying on it (in 3D, fewer at
# the low graphics level). The harder and faster the sled is pulled (the
# power the chain puts into it), the rougher the knives leave it: the band
# churned darker, more and bigger clods, thrown wider: a Pro Stock's sled,
# pulled at speed with a thousand horsepower, is left far rougher than a
# farm tractor's. Without knives the pan only smooths it. Each
# mark is a strip of quads along the points the snapshot passes, a new
# point every STEP_M, in chunks so that a new point redraws only the last.
# Cleared for every pull (the track is prepared again between pulls).
class_name TrackMarks
extends Node3D

# The ruts darker than the track's dark shade (VenueView.track_colours),
# churned and in shadow; the band near its light one, pressed smooth.
const RUT_DARKER := 0.42
const SMOOTHED_DARKER := 0.04
# The ploughed texture's shades are scaled by this, the band's colour
# lightened to match, so the lips can come out lighter than the dirt.
const PLOUGHED_SCALE := 0.8
const PLOUGHED_LIGHTER := 0.15
# The clods: this many dropped each time the band gets a point (every
# STEP_M), scaled by Graphics.particles; their size; how far either side of
# a furrow they fall, as a share of the gap between the furrows [m].
const CLODS_PER_POINT := 7
const CLOD_SMALLEST_M := 0.025
const CLOD_LARGEST_M := 0.09
const CLOD_SPREAD := 0.7
# Clods vary this much in shade, darker or lighter.
const CLOD_SHADE_SPREAD := 0.12
# The power the chain puts into the sled (its tension times the sled's
# speed) from which the knives leave the band rougher, and at which it is
# roughest: a light farm class pulls about 30 kW on average, a Super Stock
# or a Pro Stock several hundred kW [W].
const CALM_W := 60000.0
const ROUGHEST_W := 500000.0
# Each band point the roughness moves this share of the way to the power's
# now, so a moment's surge does not show as a stripe.
const ROUGH_FOLLOW := 0.25
# Roughest: this many times the clods, the biggest this large, thrown this
# far either side of their furrow (a share of the gap between the furrows),
# and the band churned this much darker, as seen (sRGB) [ratio, m, share,
# share].
const ROUGH_CLODS := 2.0
const CLOD_ROUGH_LARGEST_M := 0.17
const CLOD_ROUGH_SPREAD := 1.6
const ROUGH_DARKER := 0.18
# The dirt the knives turn up is damper than the surface: its dark shade
# this much richer and darker.
const LOOSENED_SATURATION := 1.3
const LOOSENED_VALUE := 0.9
# A new point every this far [m], and at most this many a mark (a pull
# past 130 m stops adding: the track ends there).
const STEP_M := 0.2
const MAX_POINTS := 700
# Points a chunk of a mark's mesh: only the last chunk is built again, and
# each chunk is a surface, a draw call (5 a mark at MAX_POINTS).
const CHUNK_POINTS := 150
# Above the clay strip (which lies 3 cm under the track's zero, so the
# chalk lines show), the smoothed band over the ruts [m].
const CLAY_TOP_M := -0.03
const RUT_LIFT_M := 0.004
const BAND_LIFT_M := 0.008
# A lug print every this far along a rut [m], and the band's streaks.
const LUG_PITCH_M := 0.3
const BAND_REPEAT_M := 2.0
const MARK_SPECULAR := 0.12


class Mark:
	var width_m := 0.5
	var repeat_m := 1.0
	var lift_m := 0.0
	var points := PackedVector2Array()
	var lefts := PackedVector2Array()
	# The mark's shade at each point, multiplying its colour.
	var shades := PackedFloat32Array()
	# Distance along the mark at each point [m], for the texture.
	var alongs := PackedFloat32Array()
	# One surface a chunk of CHUNK_POINTS points; neighbours share a point.
	var mesh := ArrayMesh.new()

	func clear() -> void:
		points.clear()
		lefts.clear()
		shades.clear()
		alongs.clear()
		mesh.clear_surfaces()

	# Adds the point if it is STEP_M on from the last, and redraws the last
	# chunk; true if added.
	func add(at: Vector2, left: Vector2, shade := 1.0) -> bool:
		if points.size() >= MAX_POINTS:
			return false
		var along_m := 0.0
		if not points.is_empty():
			var last := points[points.size() - 1]
			if last.distance_to(at) < STEP_M:
				return false
			along_m = alongs[alongs.size() - 1] + last.distance_to(at)
		points.append(at)
		lefts.append(left)
		shades.append(shade)
		alongs.append(along_m)
		_redraw_last_chunk()
		return true

	# The chunk the newest point is in, built again in one call; the ones
	# before it stay as they are, so a point costs the same all pull long.
	func _redraw_last_chunk() -> void:
		var count := points.size()
		if count < 2:
			return
		var chunk := (count - 2) / (CHUNK_POINTS - 1)
		var first := chunk * (CHUNK_POINTS - 1)
		if mesh.get_surface_count() > chunk:
			mesh.surface_remove(chunk)
		var vertices := PackedVector3Array()
		var normals := PackedVector3Array()
		var uvs := PackedVector2Array()
		var colours := PackedColorArray()
		for i in range(first, count):
			var half := lefts[i] * width_m / 2.0
			# Right edge first: the strip's triangles then face up.
			for edge: float in [-1.0, 1.0]:
				var p := points[i] + half * edge
				vertices.append(TrackSpace.point(p.x, p.y, CLAY_TOP_M + lift_m))
				normals.append(Vector3.UP)
				uvs.append(Vector2(0.5 - edge * 0.5, alongs[i] / repeat_m))
				colours.append(Color(shades[i], shades[i], shades[i]))
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = vertices
		arrays[Mesh.ARRAY_NORMAL] = normals
		arrays[Mesh.ARRAY_TEX_UV] = uvs
		arrays[Mesh.ARRAY_COLOR] = colours
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLE_STRIP, arrays)


var _left_rut := Mark.new()
var _right_rut := Mark.new()
var _band := Mark.new()
var _rear_track_m := 1.6
var _pan_back_m := 1.0
var _built := false
var _rut_material := _material(_rut_texture(), Color.WHITE, 0)
var _band_material := _material(null, Color.WHITE, 1)
var _knives := 0
var _clods_per_point := 0
# How rough the knives leave the band now, 0 calm to 1 roughest.
var _rough := 0.0
var _biggest_clod_m := 0.0
static var _band_textures: Dictionary[int, ImageTexture] = {}
# Made at the first build, as a child: a node never added would leak.
var _clods: MultiMeshInstance3D
var _clod_colour := Color.WHITE
# The same clods every pull of the same run: visual only, but replays and
# snapshots stay alike.
var _random := RandomNumberGenerator.new()


func build(d: Dictionary) -> void:
	_rear_track_m = d["rear_track_m"]
	_pan_back_m = SledView.pan_back_of(d)
	for rut: Mark in [_left_rut, _right_rut]:
		rut.width_m = d["rear_tire_width_m"]
		rut.repeat_m = LUG_PITCH_M
		rut.lift_m = RUT_LIFT_M
	_band.width_m = SledView.WIDTH_M
	_band.repeat_m = BAND_REPEAT_M
	_band.lift_m = BAND_LIFT_M
	if not _built:
		_built = true
		for rut: Mark in [_left_rut, _right_rut]:
			add_child(_strip(rut, _rut_material))
		add_child(_strip(_band, _band_material))
		_clods = MultiMeshInstance3D.new()
		_clods.name = "Clods"
		_clods.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_clods.multimesh = MultiMesh.new()
		_clods.multimesh.transform_format = MultiMesh.TRANSFORM_3D
		_clods.multimesh.use_colors = true
		_clods.multimesh.mesh = _clod_mesh()
		var clay := StandardMaterial3D.new()
		clay.vertex_color_use_as_albedo = true
		clay.roughness = 0.95
		_clods.material_override = clay
		add_child(_clods)
	_knives = int(d.get("knives", 0))
	_band_material.albedo_texture = _band_texture(_knives)
	var shades := VenueView.track_colours(
			float(d.get("clay_fraction", VenueView.DEFAULT_CLAY_FRACTION)),
			float(d.get("moisture", VenueView.DEFAULT_MOISTURE)))
	_rut_material.albedo_color = shades[0].darkened(RUT_DARKER)
	_clod_colour = Color.from_hsv(shades[0].h, minf(shades[0].s * LOOSENED_SATURATION, 1.0),
			shades[0].v * LOOSENED_VALUE)
	_band_material.albedo_color = _clod_colour.lightened(PLOUGHED_LIGHTER) if _knives > 0 \
			else shades[1].darkened(SMOOTHED_DARKER)
	for mark: Mark in [_left_rut, _right_rut, _band]:
		mark.clear()
	_clods_per_point = Graphics.particles(CLODS_PER_POINT) if _knives > 0 else 0
	_rough = 0.0
	_biggest_clod_m = 0.0
	_clods.multimesh.instance_count = MAX_POINTS * ceili(_clods_per_point * ROUGH_CLODS)
	_clods.multimesh.visible_instance_count = 0
	_random.seed = 2026


func show_snapshot(s: Dictionary) -> void:
	var tractor := Vector2(s["tractor_x_m"], s["tractor_y_m"])
	var heading: float = s["tractor_heading_rad"]
	# Left of the direction of travel (x forward, y left).
	var left := Vector2(-sin(heading), cos(heading))
	var half_track := left * _rear_track_m / 2.0
	for pair: Array in [[_left_rut, tractor + half_track], [_right_rut, tractor - half_track]]:
		var rut: Mark = pair[0]
		rut.add(pair[1], left)
	var sled_heading: float = s["sled_heading_rad"]
	var forward := Vector2(cos(sled_heading), sin(sled_heading))
	# The pan smooths what it slides over, from its back edge.
	var sled_left := Vector2(-sin(sled_heading), cos(sled_heading))
	var at := Vector2(s["sled_x_m"], s["sled_y_m"]) + forward * _pan_back_m
	# The knives cut while the pan slides, its back lifted or not (they
	# reach deeper than it lifts them).
	var rough := _rough + (roughness(s) - _rough) * ROUGH_FOLLOW if _knives > 0 else 0.0
	if _band.add(at, sled_left, 1.0 - ROUGH_DARKER * rough):
		_rough = rough
		_drop_clods(at, sled_left, sled_heading)


# How rough the knives leave the band for the power the chain puts into
# the sled: 0 calm to 1 roughest.
static func roughness(s: Dictionary) -> float:
	var power_w := float(s.get("chain_tension_n", 0.0)) * absf(float(s.get("sled_speed_m_s", 0.0)))
	return clampf(inverse_lerp(CALM_W, ROUGHEST_W, power_w), 0.0, 1.0)


# Clods the knives broke loose, behind the pan's back edge at `at`: each by
# a furrow, across the step the band just took.
func _drop_clods(at: Vector2, left: Vector2, heading: float) -> void:
	var multimesh := _clods.multimesh
	var gap_m := SledView.WIDTH_M / maxi(_knives, 1)
	var behind := Vector2(-cos(heading), -sin(heading))
	var count := roundi(_clods_per_point * lerpf(1.0, ROUGH_CLODS, _rough))
	var spread := lerpf(CLOD_SPREAD, CLOD_ROUGH_SPREAD, _rough)
	var largest_m := lerpf(CLOD_LARGEST_M, CLOD_ROUGH_LARGEST_M, _rough)
	for i in count:
		var index := multimesh.visible_instance_count
		if index >= multimesh.instance_count:
			return
		var furrow := _random.randi_range(0, _knives - 1)
		var across_m := (furrow + 0.5) * gap_m - SledView.WIDTH_M / 2.0 \
				+ _random.randf_range(-0.5, 0.5) * spread * gap_m
		# Never past the band's edges: one thrown past falls back inside by as
		# much (never more than a furrow's gap), not all on the edge line.
		var half_m := SledView.WIDTH_M / 2.0
		if absf(across_m) > half_m:
			across_m = signf(across_m) * (2.0 * half_m - absf(across_m))
		var p := at + left * across_m + behind * _random.randf_range(0.0, STEP_M)
		# Mostly small crumbs, a few big clods.
		var size_m := lerpf(CLOD_SMALLEST_M, largest_m, pow(_random.randf(), 2.0))
		_biggest_clod_m = maxf(_biggest_clod_m, size_m)
		# Flattened lumps, lying any way round.
		var basis := Basis(Vector3.UP, _random.randf_range(0.0, TAU)) \
				* Basis(Vector3.RIGHT, _random.randf_range(-0.6, 0.6)) \
				* Basis.from_scale(Vector3(size_m, size_m * _random.randf_range(0.35, 0.6),
					size_m * _random.randf_range(0.6, 1.0)))
		multimesh.set_instance_transform(index, Transform3D(basis,
				TrackSpace.point(p.x, p.y, CLAY_TOP_M + BAND_LIFT_M + size_m * 0.2)))
		var shade := _random.randf_range(-CLOD_SHADE_SPREAD, CLOD_SHADE_SPREAD)
		multimesh.set_instance_color(index, _clod_colour.lightened(shade) if shade > 0.0
				else _clod_colour.darkened(-shade))
		multimesh.visible_instance_count = index + 1


# How many clods lie on the track.
func clod_count() -> int:
	return _clods.multimesh.visible_instance_count if _clods != null else 0


# The biggest clod on the track [m].
func biggest_clod_m() -> float:
	return _biggest_clod_m


# The band's shade at its last point (1 where calm, darker rougher).
func band_shade() -> float:
	return _band.shades[_band.shades.size() - 1] if not _band.shades.is_empty() else 1.0


# The ruts' colour and the band's.
func colours() -> Array[Color]:
	return [_rut_material.albedo_color, _band_material.albedo_color]


# How many points each mark has: the left rut, the right rut, the band.
func point_counts() -> Vector3i:
	return Vector3i(_left_rut.points.size(), _right_rut.points.size(), _band.points.size())


static func _strip(mark: Mark, surface: Material) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mark.mesh
	node.material_override = surface
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return node


static func _material(texture: Texture2D, colour: Color, priority: int) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_texture = texture
	m.albedo_color = colour
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.roughness = 0.9
	# Dirt barely reflects the sky, as the clay under it (TRACK_SHADER).
	m.metallic_specular = MARK_SPECULAR
	m.render_priority = priority
	# The marks' shades along them (Mark.shades).
	m.vertex_color_use_as_albedo = true
	m.vertex_color_is_srgb = true
	return m


# A rut: soft at its edges, darker lug prints in a chevron, pointing the
# way the tire turned.
static func _rut_texture() -> ImageTexture:
	var size := Vector2i(32, 32)
	var image := Image.create(size.x, size.y, false, Image.FORMAT_RGBA8)
	for y in size.y:
		for x in size.x:
			var u := (float(x) + 0.5) / size.x
			var v := (float(y) + 0.5) / size.y
			var edge := clampf(minf(u, 1.0 - u) / 0.18, 0.0, 1.0)
			var chevron := fposmod(v + absf(u - 0.5) * 0.7, 1.0)
			var lug := 0.62 if chevron < 0.38 else 1.0
			image.set_pixel(x, y, Color(lug, lug, lug, 0.85 * edge))
	return ImageTexture.create_from_image(image)


# A clod: a faceted lump, one unit across.
static func _clod_mesh() -> Mesh:
	var ball := SphereMesh.new()
	ball.radius = 0.5
	ball.height = 1.0
	ball.radial_segments = 5
	ball.rings = 2
	return ball


# The band behind `knives` knives: a dark furrow behind each, the loosened
# dirt between them lumpy; without knives the pan's smoothed band, even,
# with faint streaks along it. Soft at its edges.
# Built once for each number of knives, at its first pull: per pixel in
# GDScript, too slow for every pull on a phone.
static func _band_texture(knives: int = 0) -> ImageTexture:
	if not _band_textures.has(knives):
		_band_textures[knives] = _ploughed_texture(knives) if knives > 0 \
				else _smoothed_texture()
	return _band_textures[knives]


static func _smoothed_texture() -> ImageTexture:
	var size := Vector2i(64, 16)
	var image := Image.create(size.x, size.y, false, Image.FORMAT_RGBA8)
	for y in size.y:
		for x in size.x:
			var u := (float(x) + 0.5) / size.x
			var edge := clampf(minf(u, 1.0 - u) / 0.06, 0.0, 1.0)
			var streak := 0.93 + 0.07 * sin(u * 61.0) * sin(u * 23.0 + 1.0)
			image.set_pixel(x, y, Color(streak, streak, streak, 0.9 * edge))
	return ImageTexture.create_from_image(image)


static func _ploughed_texture(knives: int) -> ImageTexture:
	var size := Vector2i(256, 64)
	var noise := FastNoiseLite.new()
	noise.seed = 31
	noise.frequency = 0.08
	var image := Image.create(size.x, size.y, false, Image.FORMAT_RGBA8)
	for y in size.y:
		for x in size.x:
			var u := (float(x) + 0.5) / size.x
			var edge := clampf(minf(u, 1.0 - u) / 0.04, 0.0, 1.0)
			# Across one furrow's share: 0 at the knife, 0.5 halfway to the next.
			var from_knife := absf(fposmod(u * knives, 1.0) - 0.5)
			# Each furrow a little wider or narrower along its way.
			var width := 0.12 * (1.0 + 0.5 * noise.get_noise_2d(float(x) * 0.2, float(y) * 3.0))
			var groove := 1.0 - 0.32 * clampf(1.0 - from_knife / width, 0.0, 1.0)
			# The dirt thrown up along each furrow's lips, lighter.
			var lip := 0.12 * clampf(1.0 - absf(from_knife - 0.16) / 0.06, 0.0, 1.0)
			# Lumps, seamless along the band (the texture repeats).
			var lump := 0.3 * noise.get_noise_3d(float(x),
					cos(TAU * y / size.y) * size.y / TAU, sin(TAU * y / size.y) * size.y / TAU)
			# Scaled to leave room for the lips above the band's colour.
			var shade := clampf(PLOUGHED_SCALE * (groove + lip + lump), 0.0, 1.0)
			image.set_pixel(x, y, Color(shade, shade, shade, 0.95 * edge))
	return ImageTexture.create_from_image(image)
