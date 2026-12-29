# Draws every effect once as a pull is set up, each too small to see, so
# the first puff of smoke or thrown clod does not hold up the pull: a
# shader is compiled when something is first drawn with it, and a browser
# stands still for that. What is hidden, has no shape yet or is thrown by
# an emitter (the smoke, its pillar, the flames, the dirt, the tires'
# marks, the fireworks) would otherwise first be drawn as the tractor revs
# up, pulls away or makes a full pull. The rest of the scene is drawn from
# the first frame anyway. It takes whatever is hidden under the scene, not a
# list of effects, so a later one is warmed up too. The big screen at the track's end (TrackEnd) is
# drawn by shaders of its own, so it is warmed up with the scene.
class_name WarmUp
extends Node3D

# How far in front of the camera, and how small: well under a pixel [m].
const AHEAD_M := 3.0
const SIZE_M := 1e-4
# The scene is drawn this many times with them, then they are hidden: more
# than once, as a camera set in the same frame may first look elsewhere.
const FRAMES := 3

var _frames_left := 0
# The specks before the player's camera, and before the big screen's.
var _here := Node3D.new()
var _on_screen := Node3D.new()
var _screen: TrackEnd = null


func _init() -> void:
	name = "WarmUp"
	visible = false
	add_child(_here)
	add_child(_on_screen)


# Warms up everything under `scene` that is not drawn yet, over the next
# frames, for the player's camera and for `screen`'s live picture (null:
# none).
func begin(scene: Node, screen: TrackEnd = null) -> void:
	_screen = screen if screen != null and screen.camera() != null else null
	for specks: Node3D in [_here, _on_screen]:
		for old in specks.get_children():
			specks.remove_child(old)
			old.queue_free()
	var seen := {}
	for node: GeometryInstance3D in scene.find_children("*", "GeometryInstance3D", true, false):
		if is_ancestor_of(node) or not _waits(node):
			continue
		var copies := _format_of(node)
		for material in _materials_of(node):
			var key := [material, copies, node.cast_shadow]
			if not seen.has(key):
				seen[key] = true
				_here.add_child(_speck(material, copies, node.cast_shadow))
				if _screen != null:
					_on_screen.add_child(_speck(material, copies, node.cast_shadow))
	_frames_left = FRAMES
	visible = true


# Whether it is still warming up.
func is_busy() -> bool:
	return _frames_left > 0


# The materials it warms up, for the tests.
func materials() -> Array[Material]:
	var all: Array[Material] = []
	for speck: GeometryInstance3D in _here.get_children():
		all.append(speck.material_override)
	return all


func _process(_delta: float) -> void:
	# Behind a menu the 3D scene is not drawn, so nothing is compiled.
	if _frames_left == 0 or get_viewport().disable_3d:
		return
	var camera := get_viewport().get_camera_3d()
	if camera == null:
		return
	_put_before(_here, camera)
	if is_instance_valid(_screen):
		_screen.draw_anew()
		_put_before(_on_screen, _screen.camera())
	_frames_left -= 1
	if _frames_left == 0:
		_hide_once_drawn()


static func _put_before(specks: Node3D, camera: Camera3D) -> void:
	specks.global_position = camera.global_position - camera.global_basis.z * AHEAD_M


# Hidden only after this frame is drawn.
func _hide_once_drawn() -> void:
	await get_tree().process_frame
	if _frames_left == 0:
		visible = false


# Whether `node` is not drawn yet but may be during the pull.
static func _waits(node: GeometryInstance3D) -> bool:
	if node is CPUParticles3D or not node.is_visible_in_tree():
		return true
	if node is MeshInstance3D:
		var mesh := (node as MeshInstance3D).mesh
		return mesh != null and mesh.get_surface_count() == 0
	if node is MultiMeshInstance3D:
		var many := (node as MultiMeshInstance3D).multimesh
		return many != null and (many.visible_instance_count == 0 or many.instance_count == 0)
	return false


static func _materials_of(node: GeometryInstance3D) -> Array[Material]:
	var found: Array[Material] = []
	if node.material_override != null:
		found.append(node.material_override)
		return found
	var mesh: Mesh = null
	if node is MeshInstance3D:
		mesh = (node as MeshInstance3D).mesh
	elif node is CPUParticles3D:
		mesh = (node as CPUParticles3D).mesh
	elif node is MultiMeshInstance3D and (node as MultiMeshInstance3D).multimesh != null:
		mesh = (node as MultiMeshInstance3D).multimesh.mesh
	if mesh == null:
		return found
	for i in mesh.get_surface_count():
		var material := (node as MeshInstance3D).get_active_material(i) if node is MeshInstance3D \
				else mesh.surface_get_material(i)
		if material != null:
			found.append(material)
	return found


# How `node` draws many copies of its mesh: whether each has its colour and
# its custom data (a shader may differ by them); empty for one mesh. An
# emitter's particles have both.
static func _format_of(node: GeometryInstance3D) -> Array[bool]:
	if node is CPUParticles3D:
		return [true, true]
	if node is MultiMeshInstance3D and (node as MultiMeshInstance3D).multimesh != null:
		var many := (node as MultiMeshInstance3D).multimesh
		return [many.use_colors, many.use_custom_data]
	return []


# A speck in `material`, drawn as the effect is: one mesh, or many copies
# of one in the format `copied` (_format_of()).
static func _speck(material: Material, copied: Array[bool],
		shadow: GeometryInstance3D.ShadowCastingSetting) -> GeometryInstance3D:
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * SIZE_M
	var node: GeometryInstance3D
	if copied.is_empty():
		node = MeshInstance3D.new()
		(node as MeshInstance3D).mesh = quad
	else:
		var copies := MultiMesh.new()
		copies.transform_format = MultiMesh.TRANSFORM_3D
		copies.use_colors = copied[0]
		copies.use_custom_data = copied[1]
		copies.mesh = quad
		copies.instance_count = 1
		copies.set_instance_transform(0, Transform3D.IDENTITY)
		if copied[0]:
			copies.set_instance_color(0, Color.WHITE)
		node = MultiMeshInstance3D.new()
		(node as MultiMeshInstance3D).multimesh = copies
	node.material_override = material
	node.cast_shadow = shadow
	return node
