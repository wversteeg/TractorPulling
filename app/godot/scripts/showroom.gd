# A tractor (TractorView) on a round floor in a world of its own, lit as in
# a showroom: on the dealer's turntable, and standing in the garage's
# workshop.
class_name Showroom
extends SubViewportContainer

const FLOOR_RADIUS_M := 3.6
const FLOOR := Color(0.1, 0.105, 0.12)
const BACKGROUND := Color(0.09, 0.1, 0.13)
# Clear of the tractor all round, when framed (frame_side()) [m].
const FRAME_MARGIN_M := 0.12

var tractor := TractorView.new()
var camera := Camera3D.new()
# The floor with the tractor on it, to turn.
var turntable := Node3D.new()
var _viewport := SubViewport.new()


# `see_through`: only the floor and the tractor are drawn, over what is
# behind the control.
func _init(see_through: bool = false) -> void:
	stretch = true
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_viewport.own_world_3d = true
	_viewport.msaa_3d = Viewport.MSAA_2X
	_viewport.transparent_bg = see_through
	add_child(_viewport)
	var environment := Environment.new()
	if not see_through:
		environment.background_mode = Environment.BG_COLOR
		environment.background_color = BACKGROUND
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(0.75, 0.78, 0.85)
	environment.ambient_light_energy = 0.4
	# A showroom's sky for the chrome and the paint to reflect, the
	# background left plain.
	var showroom_sky := ProceduralSkyMaterial.new()
	showroom_sky.sky_top_color = Color(0.55, 0.6, 0.68)
	showroom_sky.sky_horizon_color = Color(0.85, 0.87, 0.9)
	showroom_sky.ground_horizon_color = Color(0.4, 0.4, 0.42)
	showroom_sky.ground_bottom_color = Color(0.12, 0.12, 0.13)
	environment.sky = Sky.new()
	environment.sky.sky_material = showroom_sky
	environment.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	var world := WorldEnvironment.new()
	world.environment = environment
	_viewport.add_child(world)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-50.0, 35.0, 0.0)
	key.light_energy = 0.9
	key.shadow_enabled = true
	_viewport.add_child(key)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-20.0, -140.0, 0.0)
	fill.light_energy = 0.35
	_viewport.add_child(fill)
	var floor_mesh := CylinderMesh.new()
	floor_mesh.top_radius = FLOOR_RADIUS_M
	floor_mesh.bottom_radius = FLOOR_RADIUS_M
	floor_mesh.height = 0.06
	floor_mesh.radial_segments = 64
	var showroom_floor := MeshInstance3D.new()
	showroom_floor.mesh = floor_mesh
	showroom_floor.material_override = Art.material(FLOOR, 0.6)
	showroom_floor.position.y = -0.03
	turntable.add_child(showroom_floor)
	turntable.add_child(tractor)
	_viewport.add_child(turntable)
	_viewport.add_child(camera)
	camera.current = true


# The tractor as `look` in its `dimensions`
# (TractorPullEvent.get_tractor_dimensions()), its middle, between its
# axles, over the floor's.
func show_tractor(dimensions: Dictionary, look: TractorLook) -> void:
	tractor.look = look
	tractor.build(dimensions)
	tractor.position = Vector3(0.0, 0.0, float(dimensions["wheelbase_m"]) / 2.0)


# Points the camera at the tractor's right side, its nose to the right,
# from `ahead_rad` towards its front (its back when negative) and `up_rad`
# above, just far enough away that all of it is in the middle `share` of a
# view `fov_deg` high and `aspect` times as wide. `points` are what to show
# (TractorView.corners(), the tractor's as it stands without any).
func frame_side(ahead_rad: float, up_rad: float, fov_deg: float, aspect: float,
		share: float = 1.0, points := PackedVector3Array()) -> void:
	# From the tractor to the camera: its right is +x, ahead is -z.
	var away := Vector3(cos(up_rad) * cos(ahead_rad), sin(up_rad), -cos(up_rad) * sin(ahead_rad))
	var facing := Basis.looking_at(-away, Vector3.UP)
	# As the camera sees them: right, up and towards it.
	var to_view := Transform3D(facing.inverse(), Vector3.ZERO) * turntable.transform \
			* tractor.transform
	var seen: PackedVector3Array = to_view * (tractor.corners() if points.is_empty() else points)
	var room := AABB(seen[0], Vector3.ZERO)
	for point in seen:
		room = room.expand(point)
	var middle := room.get_center()
	var tall := tan(deg_to_rad(fov_deg) / 2.0) * share
	var distance_m := 0.0
	for point in seen:
		var off := (point - middle).abs() + Vector3.ONE * FRAME_MARGIN_M
		distance_m = maxf(distance_m, point.z - middle.z + maxf(off.x / (tall * aspect),
				off.y / tall))
	camera.fov = fov_deg
	camera.transform = Transform3D(facing, facing * middle + away * distance_m)


# Where part `part` (TractorView.part_point()) is in the control [px].
func part_px(part: String) -> Vector2:
	return point_px(tractor.part_point(part))


# Where `point` on the tractor (its own axes) [m] is in the control [px].
func point_px(point: Vector3) -> Vector2:
	var at := (turntable.transform * tractor.transform) * point
	var seen := camera.transform.affine_inverse() * at
	var tall := tan(deg_to_rad(camera.fov) / 2.0)
	return size / 2.0 + Vector2(seen.x, -seen.y) / (-seen.z * tall) * size.y / 2.0
