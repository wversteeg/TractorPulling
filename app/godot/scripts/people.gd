# People, made in Blender (tools/models/people.py): the crowd standing and
# seated, the flag official, the sled's operator and the driver, facing +z
# with their feet at the origin. Each model becomes one mesh of one surface,
# so a crowd of hundreds in a MultiMesh stays cheap. The vertex colour
# carries what each part is: its alpha 0 is the shirt (tinted per person),
# 0.5 skin (shaded per person), 0.8 the trousers (in a crowd of several
# shades), 1 a fixed colour (shoes, hair, gloves). person.gdshader and
# crowd.gdshader read it.
class_name People

const MODEL := "res://assets/models/%s.glb"
# What each of the models' material slots is, as the shaders read it.
const PARTS := {
	"shirt": Color(1.0, 1.0, 1.0, 0.0),
	"skin": Color(1.0, 1.0, 1.0, 0.5),
	"trousers": Color(0.17, 0.22, 0.34, 0.8),
	"shoes": Color(0.12, 0.1, 0.09, 1.0),
	"hair": Color(0.2, 0.14, 0.09, 1.0),
	"gloves": Color(0.09, 0.09, 0.1, 1.0),
	"boots": Color(0.36, 0.23, 0.14, 1.0),
}
# The crowd's people, bare-headed and with a cap.
const STANDING: Array[String] = ["person_standing", "person_standing_cap"]
const SEATED: Array[String] = ["person_seated", "person_seated_cap"]
const VISOR := Color(0.05, 0.05, 0.07)
# A seated driver's helmet: its middle, over the head [m].
const HELMET_AT := Vector3(0.0, 1.26, -0.29)
# The render layer the driver's head and helmet are drawn on, so the cab
# camera, at the driver's eyes inside them, can leave them out (layer 1 is
# everything else).
const HELMET_LAYER := 2
const PERSON_SHADER := preload("res://shaders/person.gdshader")
# Where a standing person's left shoulder is (+x is their left, as they
# face +z), and how far from it their hand is [m]: arm() hangs from here.
const SHOULDER_M := Vector3(0.24, 1.43, 0.0)
const ARM_M := 0.62
# The crowd raises its arms at a full pull (crowd.gdshader): each arm turns
# up about its shoulder, the standing people's and the seated people's
# (their shoulders over the hips on the bench). Each vertex carries its
# model's shoulder (its UV: height and how far forward; how far out is
# SHOULDER_M's, crowd.gdshader's shoulder_out_m) and its arm's side times how much it turns (UV2's x,
# +1 the left arm): an arm is out beside the chest below the shoulder, or
# a hand (skin) low beside the body; nothing in trousers or shoes (a seated
# person's hands rest on the knees, their legs stay put) [m].
const CROWD_SHOULDER_HEIGHTS_M := {"standing": 1.43, "seated": 1.0}
const CROWD_SHOULDER_FORWARD_M := {"standing": 0.0, "seated": -0.29}
const CROWD_ARM_OUT_M := 0.18
const CROWD_HAND_OUT_M := 0.08
const CROWD_HAND_BELOW_M := 0.2
const CROWD_UPPER_ARM_M := 0.13
# The standing official walks (person.gdshader): each leg swings about the
# hips, below them fully by the thigh, and the right arm (the left holds
# the flag, Flagman) swings the other way from the shoulder. Each vertex
# carries its leg's side and how much it swings (its UV2's x, +1 the left
# leg, -1 the right) and how much of the right arm it is (UV2's y) [m].
const OFFICIAL_HIPS_Y_M := 0.92
const OFFICIAL_THIGH_Y_M := 0.8
const OFFICIAL_RIGHT_ARM_X_M := -0.19
const OFFICIAL_RIGHT_SHOULDER_M := Vector3(-0.24, 1.43, 0.0)
const OFFICIAL_UPPER_ARM_Y_M := 1.3
const OFFICIAL_CROTCH_M := 0.04
# The seated driver's arms reach from the shoulders (this far behind the
# feet) to the hands on the wheel (this far): each vertex of an arm carries
# how far along it is, 0 at the shoulder to 1 at the hand (its UV's x), so
# person.gdshader turns the hands with the wheel and bends the arms after
# them. An arm is above the lap and either out beside the chest or ahead of
# it; the belt and the legs are not, nor anything in trousers (the thighs'
# tops rise past the lap where they meet the seat) [m].
const DRIVER_SHOULDER_Z_M := -0.28
const DRIVER_HAND_Z_M := 0.06
const DRIVER_LAP_Y_M := 0.55
const DRIVER_CHEST_FRONT_Z_M := -0.12
const DRIVER_CHEST_HALF_M := 0.16
const DRIVER_BELT_Y_M := 0.66
# The seated driver's hips, about which the body leans, and the neck, about
# which the head nods [m, as the driver faces +z].
const DRIVER_HIPS_M := Vector3(0.0, 0.5, -0.33)
const DRIVER_NECK_M := Vector3(0.0, 1.1, -0.29)


# The coarsest a person is drawn, far away: with fewer the head shrinks to a
# spike and the shoulders to a block, with far fewer the legs go and a
# crowd looks half empty [triangles].
const FEWEST_TRIANGLES := 160

static var _meshes := {}


# The crowd's people as meshes, for a MultiMesh each.
static func crowd(seated_people: bool) -> Array[ArrayMesh]:
	var meshes: Array[ArrayMesh] = []
	for name: String in SEATED if seated_people else STANDING:
		meshes.append(mesh(name))
	return meshes


# The flag official without the left arm, which they move: arm() at
# SHOULDER_M, turned as they please (Flagman).
static func official() -> ArrayMesh:
	return mesh("official")


# The official's arm hanging straight down from the shoulder at the origin,
# to the wrist: the hand is ARM_M below it. For the same material().
static func arm() -> ArrayMesh:
	return mesh("official_arm")


# The official's hand closed round a pole through the origin, which runs
# out of it along -y; it turns with the pole.
static func hand() -> ArrayMesh:
	return mesh("official_hand")


# The sled's operator, seated 0.45 m up, the hands on the knees.
static func operator(shirt: Color) -> MeshInstance3D:
	return _one("operator", shirt)


# The driver in overalls and gloves, seated 0.45 m up, the hands on the
# steering wheel (`low_wheel`: the lower one of the Supersport, Pro Stock
# and Super Stock tractors); in a full-face helmet of the colour `helmet_colour`, its band in `band`, or, not
# `helmeted`, in a cap. The feet are at the origin, the hips behind them.
static func driver(shirt: Color, low_wheel: bool, helmeted: bool, helmet_colour: Color,
		band: Color) -> MeshInstance3D:
	var person := _one("driver_pro" if low_wheel else "driver", shirt)
	person.name = "Driver"
	if helmeted:
		person.add_child(_helmet(helmet_colour, band))
	else:
		var head := _one("driver_head", shirt)
		head.name = "Head"
		head.layers = 1 << (HELMET_LAYER - 1)
		person.add_child(head)
	return person


# A material for one person on their own (the driver, the sled's
# operator), in this shirt.
static func material(shirt: Color, skin: float = 0.3) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = PERSON_SHADER
	m.set_shader_parameter("shirt", shirt)
	m.set_shader_parameter("skin", skin)
	return m


# Where a seated driver's left hand (+x) holds the wheel's rim: the middle
# of the hand's points [m].
static func left_grip(driver_mesh: Mesh) -> Vector3:
	var arrays := driver_mesh.surface_get_arrays(0)
	var points: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var reaches: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV]
	var box := AABB()
	var found := false
	for i in points.size():
		if reaches[i].x > 0.99 and points[i].x > 0.0:
			box = box.expand(points[i]) if found else AABB(points[i], Vector3.ZERO)
			found = true
	if not found:
		push_error("The driver's model has no left hand on the wheel")
	return box.get_center()


static func _one(name: String, shirt: Color) -> MeshInstance3D:
	var person := MeshInstance3D.new()
	person.mesh = mesh(name)
	person.material_override = material(shirt)
	return person


static func _helmet(colour: Color, band: Color) -> Node3D:
	var helmet := (load(MODEL % "driver_helmet") as PackedScene).instantiate() as Node3D
	helmet.name = "Helmet"
	helmet.position = HELMET_AT
	Art.surface_model(helmet, func(slot: String) -> Material:
			match slot:
				"visor":
					return Art.material(VISOR, 0.15, 0.4)
				"trim":
					return Art.paint(band, 0.3)
				"frame":
					return Art.material(VISOR, 0.8)
			return Art.paint(colour, 0.3))
	for shell: Node in helmet.find_children("*", "MeshInstance3D", true, false):
		(shell as MeshInstance3D).layers = 1 << (HELMET_LAYER - 1)
	return helmet


# How much a crowd person's point turns with the arm raised: its arm's
# side (+ the left) times 0 at the shoulder to 1 down the upper arm, 0 off
# the arms; `shoulder_y_m` their shoulders' height, `skin` a hand or face.
static func crowd_arm(point: Vector3, shoulder_y_m: float, skin: bool) -> float:
	var out := absf(point.x)
	var arm := out > CROWD_ARM_OUT_M and point.y < shoulder_y_m + 0.02
	var hand := skin and out > CROWD_HAND_OUT_M and point.y < shoulder_y_m - CROWD_HAND_BELOW_M
	if not (arm or hand):
		return 0.0
	return signf(point.x) * (1.0 - smoothstep(shoulder_y_m - CROWD_UPPER_ARM_M, shoulder_y_m,
			point.y))


# How a standing official's point swings as they walk: its leg's side
# times how much it swings (+1 the left leg's foot, -1 the right's, 0 above
# the hips), and how much of the right arm it is (0 to 1).
static func walk_swing(point: Vector3) -> Vector2:
	var leg := 1.0 - smoothstep(OFFICIAL_THIGH_Y_M, OFFICIAL_HIPS_Y_M, point.y)
	var arm := 0.0
	if point.x < OFFICIAL_RIGHT_ARM_X_M and point.y < OFFICIAL_RIGHT_SHOULDER_M.y:
		arm = 1.0 - smoothstep(OFFICIAL_UPPER_ARM_Y_M, OFFICIAL_RIGHT_SHOULDER_M.y, point.y)
	# The hanging hand is below the hips but is the arm's, not a leg's;
	# between the legs the side eases from one to the other, so the crotch
	# does not stretch.
	var side := clampf(point.x / OFFICIAL_CROTCH_M, -1.0, 1.0)
	return Vector2(0.0 if arm > 0.0 else side * leg, arm)


# How far along a seated driver's arm a point is, 0 at the shoulder (or
# not on an arm) to 1 at the hand (DRIVER_SHOULDER_Z_M).
static func arm_reach(point: Vector3) -> float:
	var ahead := point.z > DRIVER_CHEST_FRONT_Z_M
	var beside := absf(point.x) > DRIVER_CHEST_HALF_M and point.y > DRIVER_BELT_Y_M
	if point.y < DRIVER_LAP_Y_M or not (ahead or beside):
		return 0.0
	return smoothstep(DRIVER_SHOULDER_Z_M, DRIVER_HAND_Z_M, point.z)


# A person's model as one mesh of one surface, its slots in the vertex
# colours (PARTS), with coarser versions for far away.
static func mesh(name: String) -> ArrayMesh:
	if _meshes.has(name):
		return _meshes[name]
	var model := (load(MODEL % name) as PackedScene).instantiate()
	var points := PackedVector3Array()
	var normals := PackedVector3Array()
	var colours := PackedColorArray()
	var indices := PackedInt32Array()
	var reaches := PackedVector2Array()
	var swings := PackedVector2Array()
	for node: Node in model.find_children("*", "MeshInstance3D", true, false):
		var part := (node as MeshInstance3D).mesh
		for i in part.get_surface_count():
			var arrays := part.surface_get_arrays(i)
			var from := points.size()
			var painted := part.surface_get_material(i)
			var slot := painted.resource_name if painted != null else ""
			if not PARTS.has(slot):
				push_error("%s: unknown material slot \"%s\"" % [name, slot])
				slot = "shirt"
			points.append_array(arrays[Mesh.ARRAY_VERTEX])
			if name.begins_with("driver"):
				for point: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
					var reach := 0.0 if slot == "trousers" else arm_reach(point)
					reaches.append(Vector2(reach, 0.0))
			elif name == "official":
				for point: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
					swings.append(walk_swing(point))
			elif name.begins_with("person_"):
				var pose := "seated" if name.begins_with("person_seated") else "standing"
				var height_m: float = CROWD_SHOULDER_HEIGHTS_M[pose]
				var legs := slot in ["trousers", "shoes"]
				for point: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
					reaches.append(Vector2(height_m, CROWD_SHOULDER_FORWARD_M[pose]))
					var arm := 0.0 if legs else crowd_arm(point, height_m, slot == "skin")
					swings.append(Vector2(arm, 0.0))
			normals.append_array(arrays[Mesh.ARRAY_NORMAL])
			for index: int in arrays[Mesh.ARRAY_INDEX]:
				indices.append(from + index)
			var colour: Color = PARTS[slot]
			while colours.size() < points.size():
				colours.append(colour)
	model.free()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = points
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_COLOR] = colours
	arrays[Mesh.ARRAY_INDEX] = indices
	if not reaches.is_empty():
		arrays[Mesh.ARRAY_TEX_UV] = reaches
	if not swings.is_empty():
		arrays[Mesh.ARRAY_TEX_UV2] = swings
	var person := Art.mesh_with_lods(arrays, FEWEST_TRIANGLES)
	_meshes[name] = person
	return person
