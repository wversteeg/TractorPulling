# Shapes and materials for the scene's models, all built in code: the
# tractor and the sled from the run's sizes, the venue around the track.
# Materials are shared by colour, so parts of one colour batch together;
# repeated parts (tire lugs, weights, the crowd) go into MultiMeshes, one
# draw call each, which keeps a phone's frame cheap.
class_name Art

# How far a rim's face stands out past its tire's sidewall [m].
const RIM_PROUD_M := 0.012

# The angles Godot's import makes a model's coarser versions with [deg].
const LOD_NORMAL_MERGE_DEG := 60.0
const LOD_NORMAL_SPLIT_DEG := 25.0
# The coarsest a joined mesh is drawn, as a share of its triangles: with
# fewer its small parts would go altogether.
const JOINED_FEWEST_SHARE := 0.25
# Marks a part drawn as part of a joined mesh (join()).
const JOINED_META := "joined"


# The parts of one paint, gathered to be one mesh (join()).
class JoinedParts:
	var points := PackedVector3Array()
	var normals := PackedVector3Array()
	var indices := PackedInt32Array()
	var surface: Material = null
	var cast_shadow := GeometryInstance3D.SHADOW_CASTING_SETTING_ON


# Shared materials by colour, roughness and metalness.
static var _materials := {}


static func material(colour: Color, roughness: float = 0.8, metallic: float = 0.0,
		vertex_colours: bool = false) -> StandardMaterial3D:
	var key := "%s/%.2f/%.2f/%s" % [colour.to_html(), roughness, metallic, vertex_colours]
	if _materials.has(key):
		return _materials[key]
	var m := StandardMaterial3D.new()
	m.albedo_color = colour
	m.roughness = roughness
	m.metallic = metallic
	m.vertex_color_use_as_albedo = vertex_colours
	_materials[key] = m
	return m


static func box(size: Vector3, colour: Color, roughness: float = 0.8,
		metallic: float = 0.0) -> MeshInstance3D:
	var mesh := BoxMesh.new()
	mesh.size = size
	return instance(mesh, material(colour, roughness, metallic))


# A box `size` with the four edges along `along` (Vector3.AXIS_X, _Y or
# _Z) rounded to `radius_m` in `segments` steps each: a rounded rectangle
# drawn across the other two axes and run along `along`, with flat ends.
static func rounded_box(size: Vector3, radius_m: float, along: int = Vector3.AXIS_Z,
		segments: int = 4) -> ArrayMesh:
	# The profile's two axes, and the run's.
	var u_axis := (along + 1) % 3
	var v_axis := (along + 2) % 3
	var half_u := size[u_axis] / 2.0
	var half_v := size[v_axis] / 2.0
	var half_w := size[along] / 2.0
	var r := clampf(radius_m, 0.0, minf(half_u, half_v))
	# The rounded rectangle, anticlockwise, with each point's outward normal.
	var outline: Array[Vector2] = []
	var normals: Array[Vector2] = []
	var corners: Array[Vector2] = [Vector2(1, 1), Vector2(-1, 1), Vector2(-1, -1), Vector2(1, -1)]
	for c in corners.size():
		var centre := Vector2(corners[c].x * (half_u - r), corners[c].y * (half_v - r))
		for i in segments + 1:
			var angle := PI / 2.0 * (c + float(i) / segments)
			var out := Vector2(cos(angle), sin(angle))
			outline.append(centre + out * r)
			normals.append(out)
	var point := func(u: float, v: float, w: float) -> Vector3:
		var p := Vector3.ZERO
		p[u_axis] = u
		p[v_axis] = v
		p[along] = w
		return p
	var tool := SurfaceTool.new()
	tool.begin(Mesh.PRIMITIVE_TRIANGLES)
	var count := outline.size()
	for i in count:
		var j := (i + 1) % count
		var a: Vector2 = outline[i]
		var b: Vector2 = outline[j]
		var na: Vector3 = point.call(normals[i].x, normals[i].y, 0.0)
		var nb: Vector3 = point.call(normals[j].x, normals[j].y, 0.0)
		# Godot's front faces wind clockwise seen from outside.
		var quad := [[a, na, -half_w], [b, nb, half_w], [b, nb, -half_w],
				[a, na, -half_w], [a, na, half_w], [b, nb, half_w]]
		for corner: Array in quad:
			var at: Vector2 = corner[0]
			tool.set_normal(corner[1])
			tool.add_vertex(point.call(at.x, at.y, corner[2]))
	# The two flat ends, fans from the middle.
	for end: float in [-1.0, 1.0]:
		var normal: Vector3 = point.call(0.0, 0.0, end)
		for i in count:
			var j := (i + 1) % count
			var first: Vector2 = outline[j] if end > 0.0 else outline[i]
			var second: Vector2 = outline[i] if end > 0.0 else outline[j]
			for at: Vector2 in [Vector2.ZERO, first, second]:
				tool.set_normal(normal)
				tool.add_vertex(point.call(at.x, at.y, end * half_w))
	return tool.commit()


# A cylinder standing along y (Godot's own axis).
static func cylinder(radius_m: float, height_m: float, colour: Color, segments: int = 16,
		roughness: float = 0.8, metallic: float = 0.0) -> MeshInstance3D:
	return instance(cylinder_mesh(radius_m, radius_m, height_m, segments),
			material(colour, roughness, metallic))


static func cylinder_mesh(top_m: float, bottom_m: float, height_m: float,
		segments: int = 16) -> CylinderMesh:
	var mesh := CylinderMesh.new()
	mesh.top_radius = top_m
	mesh.bottom_radius = bottom_m
	mesh.height = height_m
	mesh.radial_segments = segments
	mesh.rings = 1
	return mesh


# A cylinder lying across the track, along x: a wheel, an axle.
static func axle_cylinder(radius_m: float, width_m: float, colour: Color,
		segments: int = 24, roughness: float = 0.8, metallic: float = 0.0) -> MeshInstance3D:
	var part := cylinder(radius_m, width_m, colour, segments, roughness, metallic)
	part.rotation.z = PI / 2.0
	return part


static func sphere(radius_m: float, colour: Color, roughness: float = 0.6) -> MeshInstance3D:
	var mesh := SphereMesh.new()
	mesh.radius = radius_m
	mesh.height = 2.0 * radius_m
	mesh.radial_segments = 12
	mesh.rings = 6
	return instance(mesh, material(colour, roughness))


static func instance(mesh: Mesh, surface: Material) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.material_override = surface
	return part


# `mesh` once per transform, in one draw call; `colours` (optional, one per
# transform) tint each copy through the material's vertex colour, and
# `custom` (optional) hands each copy's shader four numbers of its own.
static func many(mesh: Mesh, transforms: Array[Transform3D], surface: Material,
		colours: Array[Color] = [], custom: Array[Color] = []) -> MultiMeshInstance3D:
	var multi := MultiMesh.new()
	multi.transform_format = MultiMesh.TRANSFORM_3D
	multi.use_colors = not colours.is_empty()
	multi.use_custom_data = not custom.is_empty()
	multi.mesh = mesh
	multi.instance_count = transforms.size()
	for i in transforms.size():
		multi.set_instance_transform(i, transforms[i])
		if multi.use_colors:
			multi.set_instance_color(i, colours[i])
		if multi.use_custom_data:
			multi.set_instance_custom_data(i, custom[i])
	var node := MultiMeshInstance3D.new()
	node.multimesh = multi
	node.material_override = surface
	return node


# A text in the world, facing +z (towards the start line in TrackSpace).
static func label(text: String, size_px: int, colour: Color,
		outline: Color = Color.BLACK) -> Label3D:
	var l := Label3D.new()
	l.text = text
	l.font_size = size_px
	l.pixel_size = 0.01
	l.modulate = colour
	l.outline_modulate = outline
	l.outline_size = size_px / 6
	l.shaded = false
	# Read from the front only: from behind a text would read mirrored.
	l.double_sided = false
	return l


# A tiling noise texture for a ground's colour: `dark` to `light`.
static func ground_texture(dark: Color, light: Color, frequency: float,
		seed_value: int) -> NoiseTexture2D:
	var noise := FastNoiseLite.new()
	noise.seed = seed_value
	noise.frequency = frequency
	noise.fractal_octaves = 4
	var texture := NoiseTexture2D.new()
	texture.width = 256
	texture.height = 256
	texture.seamless = true
	texture.noise = noise
	var ramp := Gradient.new()
	ramp.set_color(0, dark)
	ramp.set_color(1, light)
	texture.color_ramp = ramp
	return texture


# The same noise as a normal map, so a ground catches the low sun: clods
# and ruts in the clay, tufts in the grass. `strength` is how deep.
static func ground_normal(frequency: float, seed_value: int, strength: float) -> NoiseTexture2D:
	var noise := FastNoiseLite.new()
	noise.seed = seed_value
	noise.frequency = frequency
	noise.fractal_octaves = 5
	var texture := NoiseTexture2D.new()
	texture.width = 256
	texture.height = 256
	texture.seamless = true
	texture.as_normal_map = true
	texture.bump_strength = strength
	texture.noise = noise
	return texture


# Car paint: glossy, with a clear coat that keeps a sharp highlight on top
# of the colour.
static func paint(colour: Color, roughness: float = 0.4) -> StandardMaterial3D:
	var key := "paint/%s/%.2f" % [colour.to_html(), roughness]
	if _materials.has(key):
		return _materials[key]
	var m := StandardMaterial3D.new()
	m.albedo_color = colour
	m.roughness = roughness
	m.metallic = 0.15
	m.clearcoat_enabled = true
	m.clearcoat = 0.8
	m.clearcoat_roughness = 0.15
	_materials[key] = m
	return m


# The graphics quality (Graphics: high only): high gives the
# tractor's paint its clear coat and brushed steel its grain; low leaves
# them out, for a phone's frame. Materials already made follow a change.
static var high_quality := true
static var _by_quality: Array[StandardMaterial3D] = []

# Metal finishes: chrome is a near-perfect mirror, polished aluminium a
# slightly softer one, brushed stainless a blurred one with a grain along
# the brushing; their colours are each metal's reflectance.
const CHROME_COLOUR := Color(0.96, 0.96, 0.97)
const CHROME_ROUGHNESS := 0.05
const ALUMINIUM_COLOUR := Color(0.91, 0.92, 0.93)
const ALUMINIUM_ROUGHNESS := 0.14
const STAINLESS_COLOUR := Color(0.72, 0.72, 0.73)
const STAINLESS_ROUGHNESS := 0.32
# The brushing's grain: noise stretched along it, as fine as a phone shows.
const BRUSHED_GRAIN_SCALE := Vector3(0.5, 40.0, 1.0)
const BRUSHED_GRAIN_STRENGTH := 0.25
# Bare steel worn by the track: its colour in one, and its rust and scoured
# metal, with how many times their texture repeats in a metre.
const WORN_STEEL := Color(0.3, 0.26, 0.22)
const WORN_RUST := Color(0.27, 0.18, 0.12)
const WORN_SCOURED := Color(0.42, 0.4, 0.38)
const WORN_PATCHES_PER_M := 0.35
# Metallic paint: colour over metal flakes (its metalness and the blur of
# the flakes' reflection), under a clear coat with a sharp reflection; on
# low quality, no coat and a sharper base keeps it glossy.
const METAL_PAINT_METALLIC := 0.55
const METAL_PAINT_ROUGHNESS := 0.38
const METAL_PAINT_ROUGHNESS_LOW := 0.26
const CLEARCOAT := 1.0
const CLEARCOAT_ROUGHNESS := 0.04


# Sets the graphics quality, the materials made so far changed to match.
static func set_high_quality(on: bool) -> void:
	high_quality = on
	for m: StandardMaterial3D in _by_quality:
		_apply_quality(m)


static func _apply_quality(m: StandardMaterial3D) -> void:
	match String(m.get_meta("finish", "")):
		"metal_paint":
			m.clearcoat_enabled = high_quality
			m.roughness = METAL_PAINT_ROUGHNESS if high_quality else METAL_PAINT_ROUGHNESS_LOW
		"brushed":
			m.normal_enabled = high_quality
		"worn":
			m.albedo_color = Color.WHITE if high_quality else WORN_STEEL
			m.albedo_texture = m.get_meta("wear") if high_quality else null


static func chrome() -> StandardMaterial3D:
	return material(CHROME_COLOUR, CHROME_ROUGHNESS, 1.0)


static func aluminium() -> StandardMaterial3D:
	return material(ALUMINIUM_COLOUR, ALUMINIUM_ROUGHNESS, 1.0)


# Brushed stainless steel; its grain runs along the mesh's UV v, so in a
# box's sides along its length.
static func stainless() -> StandardMaterial3D:
	var key := "stainless"
	if _materials.has(key):
		return _materials[key]
	var m := material(STAINLESS_COLOUR, STAINLESS_ROUGHNESS, 1.0).duplicate() as StandardMaterial3D
	m.normal_texture = ground_normal(0.5, 3, BRUSHED_GRAIN_STRENGTH * 10.0)
	m.normal_scale = BRUSHED_GRAIN_STRENGTH
	m.uv1_scale = BRUSHED_GRAIN_SCALE
	m.set_meta("finish", "brushed")
	_apply_quality(m)
	_by_quality.append(m)
	_materials[key] = m
	return m


# Steel worn bare and rusting, as a sled's pan is: rust and scoured metal
# in patches, laid on from three sides so it needs no UVs; one colour on
# low quality.
static func worn_steel() -> StandardMaterial3D:
	var key := "worn_steel"
	if _materials.has(key):
		return _materials[key]
	var m := material(WORN_STEEL, 0.6, 0.45).duplicate() as StandardMaterial3D
	m.uv1_triplanar = true
	m.uv1_scale = Vector3.ONE * WORN_PATCHES_PER_M
	m.set_meta("finish", "worn")
	m.set_meta("wear", ground_texture(WORN_RUST, WORN_SCOURED, 0.02, 11))
	_apply_quality(m)
	_by_quality.append(m)
	_materials[key] = m
	return m


# A model made in Blender (tools/models), scaled to `size_m` (along the
# track, across it, up) and its middle at the node's own: by the box its
# two sockets mark ("socket_from", "socket_to"), what stands proud of it
# staying proud, or where it has none by all of it. `surface` gives the
# material for each slot, by the slot's name.
static func fitted_model(path: String, size_m: Vector3, surface: Callable) -> Node3D:
	var holder := Node3D.new()
	var model := (load(path) as PackedScene).instantiate() as Node3D
	var box := AABB()
	var first := true
	for node: Node in model.find_children("*", "MeshInstance3D", true, false):
		var mesh := node as MeshInstance3D
		var part := mesh.transform * mesh.get_aabb()
		box = part if first else box.merge(part)
		first = false
		_surface_mesh(mesh, surface)
	var from := model.find_child("socket_from", true, false) as Node3D
	var to := model.find_child("socket_to", true, false) as Node3D
	if from != null and to != null:
		box = AABB(from.position, to.position - from.position).abs()
	if first or box.size.x <= 0.0 or box.size.y <= 0.0 or box.size.z <= 0.0:
		push_error("model %s has no size" % path)
		model.free()
		return holder
	# The model's x is along the track, Godot's -z: a quarter turn about up.
	model.rotation.y = PI / 2.0
	model.scale = Vector3(size_m.x / box.size.x, size_m.z / box.size.y, size_m.y / box.size.z)
	var centre := box.get_center()
	model.position = TrackSpace.point(-centre.x * model.scale.x, centre.z * model.scale.z,
			-centre.y * model.scale.y)
	holder.add_child(model)
	return holder


# Every surface under `model` in the material `surface` gives for its slot.
static func surface_model(model: Node, surface: Callable) -> void:
	for node: Node in model.find_children("*", "MeshInstance3D", true, false):
		_surface_mesh(node as MeshInstance3D, surface)


static func _surface_mesh(mesh: MeshInstance3D, surface: Callable) -> void:
	for i in mesh.get_surface_override_material_count():
		var slot := mesh.mesh.surface_get_material(i)
		mesh.set_surface_override_material(i,
				surface.call(slot.resource_name if slot != null else ""))


# A mesh of one surface with coarser versions of itself for when it is small
# on screen (Graphics.LOD_THRESHOLD_PX), as Godot's import gives a model: for
# a mesh put together in code, which has none of its own. None of them has
# fewer than `fewest` triangles, below which the shape falls apart.
static func mesh_with_lods(arrays: Array, fewest: int = 0) -> ArrayMesh:
	var importer := ImporterMesh.new()
	importer.add_surface(Mesh.PRIMITIVE_TRIANGLES, arrays)
	importer.generate_lods(LOD_NORMAL_MERGE_DEG, LOD_NORMAL_SPLIT_DEG, [])
	var kept := {}
	for i in importer.get_surface_lod_count(0):
		var indices := importer.get_surface_lod_indices(0, i)
		if indices.size() >= 3 * fewest:
			kept[importer.get_surface_lod_size(0, i)] = indices
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], kept)
	return mesh


# The plain parts under `root` as one mesh a material, under a node of its
# own in `root`: for a model that stands still with its parts, a draw call a
# material instead of one a part (a browser pays most for those). The parts
# themselves stay, on no render layer; separate() brings them back.
static func join(root: Node3D) -> Node3D:
	# By the material's look and whether it casts a shadow.
	var groups: Dictionary[String, JoinedParts] = {}
	_collect_parts(root, Transform3D.IDENTITY, groups)
	var joined := Node3D.new()
	joined.name = "Joined"
	for group: JoinedParts in groups.values():
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = group.points
		arrays[Mesh.ARRAY_NORMAL] = group.normals
		arrays[Mesh.ARRAY_INDEX] = group.indices
		var fewest := int(group.indices.size() / 3.0 * JOINED_FEWEST_SHARE)
		var part := instance(mesh_with_lods(arrays, fewest), group.surface)
		part.cast_shadow = group.cast_shadow
		joined.add_child(part)
	root.add_child(joined)
	return joined


# Undoes join(): the parts drawn themselves again.
static func separate(root: Node3D, joined: Node3D) -> void:
	joined.free()
	for node: Node in root.find_children("*", "MeshInstance3D", true, false):
		if node.has_meta(JOINED_META):
			(node as MeshInstance3D).layers = 1
			node.remove_meta(JOINED_META)


static func _collect_parts(node: Node3D, at: Transform3D,
		groups: Dictionary[String, JoinedParts]) -> void:
	if not node.visible or node.is_queued_for_deletion():
		return
	var part := node as MeshInstance3D
	if part != null and _joins(part):
		for i in part.mesh.get_surface_count():
			var surface := part.get_active_material(i)
			var key := "%d/%s" % [part.cast_shadow, _look_of(surface)]
			if not groups.has(key):
				groups[key] = JoinedParts.new()
				groups[key].surface = surface
				groups[key].cast_shadow = part.cast_shadow
			_append_surface(part.mesh.surface_get_arrays(i), at, groups[key])
		part.layers = 0
		part.set_meta(JOINED_META, true)
	for child in node.get_children():
		if child is Node3D:
			_collect_parts(child as Node3D, at * (child as Node3D).transform, groups)


# What a material looks like: the same for two alike, each its own copy (a
# dial's marks, the lamps).
static func _look_of(surface: Material) -> String:
	var values := []
	for property: Dictionary in surface.get_property_list():
		if int(property["usage"]) & PROPERTY_USAGE_STORAGE \
				and not String(property["name"]).begins_with("resource_"):
			values.append(surface.get(property["name"]))
	return str(values.hash())


# Whether a part can be joined: drawn for every camera, in plain colours
# (its vertices and normals say it all: no texture, no shader of its own).
# Not glass: its panes are drawn from far to near, each by itself.
static func _joins(part: MeshInstance3D) -> bool:
	if part.mesh == null or part.layers != 1:
		return false
	for i in part.mesh.get_surface_count():
		var m := part.get_active_material(i) as StandardMaterial3D
		if m == null or m.albedo_texture != null or m.normal_texture != null \
				or m.vertex_color_use_as_albedo \
				or m.transparency != BaseMaterial3D.TRANSPARENCY_DISABLED:
			return false
	return part.mesh.get_surface_count() > 0


static func _append_surface(arrays: Array, at: Transform3D, group: JoinedParts) -> void:
	var points: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var indices := PackedInt32Array()
	if arrays[Mesh.ARRAY_INDEX] != null:
		indices = arrays[Mesh.ARRAY_INDEX]
	else:
		indices = PackedInt32Array(range(points.size()))
	# A mirrored part's triangles wind the other way round.
	if at.basis.determinant() < 0.0:
		indices.reverse()
	var from := group.points.size()
	for i in indices.size():
		indices[i] += from
	# Normals turn with the inverse transpose, as a part may be stretched;
	# the mesh stores them by direction only.
	var turn := Transform3D(at.basis.inverse().transposed(), Vector3.ZERO)
	group.points.append_array(at * points)
	group.normals.append_array(turn * normals)
	group.indices.append_array(indices)


# A tractor's metallic paint in `colour` (paint() is the plain gloss).
static func metal_paint(colour: Color) -> StandardMaterial3D:
	var key := "metal_paint/%s" % colour.to_html()
	if _materials.has(key):
		return _materials[key]
	var m := StandardMaterial3D.new()
	m.albedo_color = colour
	m.metallic = METAL_PAINT_METALLIC
	m.clearcoat = CLEARCOAT
	m.clearcoat_roughness = CLEARCOAT_ROUGHNESS
	m.set_meta("finish", "metal_paint")
	_apply_quality(m)
	_by_quality.append(m)
	_materials[key] = m
	return m


# A soft round puff that always faces the camera, for smoke, dust and
# thrown dirt: a radial fade on a quad, tinted by each particle's colour.
# Far cheaper than a lit sphere, and soft at its edge.
static func puff_mesh(size_m: float) -> QuadMesh:
	var mesh := QuadMesh.new()
	mesh.size = Vector2(size_m, size_m)
	mesh.material = _puff_material()
	return mesh


static func _puff_material() -> StandardMaterial3D:
	if _materials.has("puff"):
		return _materials["puff"]
	var fade := Gradient.new()
	fade.set_color(0, Color(1.0, 1.0, 1.0, 1.0))
	fade.add_point(0.45, Color(1.0, 1.0, 1.0, 0.55))
	fade.set_color(fade.get_point_count() - 1, Color(1.0, 1.0, 1.0, 0.0))
	var texture := GradientTexture2D.new()
	texture.gradient = fade
	texture.fill = GradientTexture2D.FILL_RADIAL
	texture.fill_from = Vector2(0.5, 0.5)
	texture.fill_to = Vector2(1.0, 0.5)
	texture.width = 64
	texture.height = 64
	var m := StandardMaterial3D.new()
	m.albedo_texture = texture
	m.vertex_color_use_as_albedo = true
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.billboard_keep_scale = true
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	_materials["puff"] = m
	return m


# A torus about the wheel's axle (across the track), for tire shoulders,
# ribs and rims.
static func torus_across(radius_m: float, thickness_m: float) -> Mesh:
	var mesh := TorusMesh.new()
	mesh.inner_radius = radius_m - thickness_m
	mesh.outer_radius = radius_m + thickness_m
	mesh.ring_segments = 6
	mesh.rings = 36
	# TorusMesh lies in Godot's xz plane, around y; the axle is TrackSpace's
	# y, Godot's x: turned a quarter about z.
	var tool := SurfaceTool.new()
	tool.append_from(mesh, 0, Transform3D(Basis(Vector3.BACK, PI / 2.0), Vector3.ZERO))
	return tool.commit()


# `mesh`'s triangles into `tool`, moved by `at`, in one vertex colour: for
# models built from primitives in one mesh (people, trees).
static func append_coloured(tool: SurfaceTool, mesh: PrimitiveMesh, at: Transform3D,
		colour: Color) -> void:
	var arrays := mesh.get_mesh_arrays()
	var vertices: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var turn := at.basis.inverse().transposed()
	for i in indices:
		tool.set_color(colour)
		tool.set_normal((turn * normals[i]).normalized())
		tool.add_vertex(at * vertices[i])
