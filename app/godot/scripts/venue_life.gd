# The life about the venue while the pulls go on: people walking in the
# pits, from bay to bay behind the tractors (never across one), and
# between the tents past the track's end, now and then stopping a while;
# and a marshal on a quad riding slowly up and down outside the left
# fence, stopping at each end before turning back. Only the look: none of
# it is in the run (TractorPullRun's solids), so all of it keeps clear of
# where the tractors drive. More people the bigger the event.
#
# The people are officials' figures with nothing in hand (Flagman), in
# their own shirts; the quad is built here.
class_name VenueLife
extends Node3D

# How many walk about, by the event's size: in the pits and at the tents.
const WALKERS := {"small": Vector2i(2, 1), "club": Vector2i(3, 2), "big": Vector2i(4, 3)}
const SHIRTS: Array[Color] = [Color(0.1, 0.15, 0.35), Color(0.08, 0.08, 0.09),
		Color(0.7, 0.1, 0.08), Color(0.15, 0.4, 0.15), Color(0.55, 0.56, 0.58),
		Color(0.92, 0.92, 0.9), Color(0.85, 0.55, 0.1)]
# A walker stops this long at each place, between these [s].
const STOP_S := Vector2(2.0, 9.0)
# In the pits: behind each bay (past the rear axle, clear of the bay's
# back edge) and further out [m].
const BEHIND_BAY_M := 2.5
const FAR_BEHIND_BAY_M := 5.0
# At the tents: in front of each, towards the track, and under it [m].
const IN_FRONT_OF_TENT_M := 2.7
# The quad: how fast it rides, how long it stops at each end, and how far
# in from the fence's ends it turns; out from the lane's left chalk line,
# between the floodlights' masts and the grandstand's poles, or behind a
# crowd standing along the fence [m/s, s, m].
const QUAD_M_S := 3.5
const QUAD_STOP_S := 8.0
const QUAD_TURN_S := 2.0
const QUAD_ENDS_IN_M := 8.0
const QUAD_OUT_BY_STAND_M := 8.3
const QUAD_OUT_BEHIND_CROWD_M := 12.0
const QUAD_BODY := Color(0.75, 0.1, 0.08)
const QUAD_DARK := Color(0.08, 0.08, 0.09)
const QUAD_WHEEL_M := 0.28
const QUAD_MARSHAL := Color(1.0, 0.85, 0.1)

var _walkers: Array[Flagman] = []
var _paths: Array[PackedVector2Array] = []
var _going_to := PackedInt32Array()
var _waiting_s := PackedFloat32Array()
var _quad: Node3D = null
var _quad_ends := Vector2.ZERO
var _quad_y_m := 0.0
# Which end the quad rides to (+1 down the track), and how long it still
# stops [s].
var _quad_way := 1.0
var _quad_waiting_s := 0.0
var _random := RandomNumberGenerator.new()


# Built for an event of `size`: walkers over `pits` and `tents` (their
# places, x down the track and y to the left [m]), and the quad riding
# between `quad_ends` (x [m]) at `quad_y_m` to the left.
func build(size: String, pits: PackedVector2Array, tents: PackedVector2Array,
		quad_ends: Vector2, quad_y_m: float) -> void:
	for child: Node in get_children():
		child.free()
	_walkers.clear()
	_paths.clear()
	_going_to.clear()
	_waiting_s.clear()
	_random.seed = 2026
	var counts: Vector2i = WALKERS.get(size, WALKERS["club"])
	for k in counts.x:
		_add_walker(pits)
	for k in counts.y:
		_add_walker(tents)
	_quad_ends = quad_ends
	_quad_y_m = quad_y_m
	_quad = _build_quad()
	add_child(_quad)
	_quad.position = TrackSpace.point(quad_ends.x, quad_y_m, 0.0)
	_quad_way = 1.0
	_quad_waiting_s = 0.0
	_face_quad()


# The places in the pits for walkers (VenueView.bays()), x down the track
# and y to the left [m]: two rows behind the bays, so a walk between any
# two keeps behind the tractors.
static func pit_places(bays: Array[Vector3], lane_m: float) -> PackedVector2Array:
	var places := PackedVector2Array()
	for bay in bays:
		var right_m := lane_m / 2.0 + bay.y
		places.append(Vector2(bay.x, -(right_m + BEHIND_BAY_M)))
		places.append(Vector2(bay.x, -(right_m + FAR_BEHIND_BAY_M)))
	return places


# The places at the tents (TrackEnd.tent_spots()) [m].
static func tent_places(spots: Array[Vector2]) -> PackedVector2Array:
	var places := PackedVector2Array()
	for spot in spots:
		places.append(spot - Vector2(IN_FRONT_OF_TENT_M, 0.0))
		places.append(spot)
	return places


func _add_walker(places: PackedVector2Array) -> void:
	if places.size() < 2:
		return
	var walker := Flagman.new()
	add_child(walker)
	walker.empty_handed(SHIRTS[_random.randi() % SHIRTS.size()])
	var start := _random.randi() % places.size()
	var at := places[start]
	walker.stand(TrackSpace.point(at.x, at.y, 0.0), TrackSpace.point(at.x + 1.0, at.y, 0.0))
	_walkers.append(walker)
	_paths.append(places)
	_going_to.append(_another(start, places.size()))
	_waiting_s.append(_random.randf_range(0.0, STOP_S.y))


func _another(than: int, count: int) -> int:
	return (than + 1 + _random.randi() % (count - 1)) % count


func _process(delta: float) -> void:
	for i in _walkers.size():
		_walk(i, delta)
	if _quad != null:
		_ride(delta)


func _walk(i: int, delta: float) -> void:
	var walker := _walkers[i]
	var target := _paths[i][_going_to[i]]
	var to := TrackSpace.point(target.x, target.y, 0.0)
	if _waiting_s[i] > 0.0:
		_waiting_s[i] -= delta
		# Facing on as it was (a figure's front is +z).
		walker.stand(walker.position, walker.position + walker.basis.z)
	else:
		var step_m := Flagman.WALK_M_S * delta
		var gap := to - walker.position
		if gap.length() <= step_m:
			walker.stand(to, to + walker.basis.z)
			_waiting_s[i] = _random.randf_range(STOP_S.x, STOP_S.y)
			_going_to[i] = _another(_going_to[i], _paths[i].size())
		else:
			walker.stand(walker.position + gap.normalized() * step_m, to)
	walker.show_signal(false, 0.0, false, delta, false)


func _ride(delta: float) -> void:
	if _quad_waiting_s > 0.0:
		_quad_waiting_s -= delta
		# Turning round for the way back over the stop's last moments.
		var turned := clampf(1.0 - _quad_waiting_s / QUAD_TURN_S, 0.0, 1.0)
		_quad.rotation.y = lerp_angle(_heading(-_quad_way), _heading(_quad_way), turned)
		return
	var x_m := -_quad.position.z
	var end_m := _quad_ends.y if _quad_way > 0.0 else _quad_ends.x
	var step_m := QUAD_M_S * delta
	if absf(end_m - x_m) <= step_m:
		x_m = end_m
		_quad_way = -_quad_way
		_quad_waiting_s = QUAD_STOP_S
	else:
		x_m += signf(end_m - x_m) * step_m
	_quad.position = TrackSpace.point(x_m, _quad_y_m, 0.0)


func _face_quad() -> void:
	_quad.rotation.y = _heading(_quad_way)


# The quad's yaw riding down the track (+1) or back up it: its model faces
# -z, down the track.
static func _heading(way: float) -> float:
	return 0.0 if way > 0.0 else PI


func _build_quad() -> Node3D:
	var quad := Node3D.new()
	var body := Art.box(Vector3(1.1, 0.35, 1.8), QUAD_BODY, 0.5)
	body.position = Vector3(0.0, QUAD_WHEEL_M + 0.3, 0.0)
	quad.add_child(VenueView._quiet(body))
	var seat := Art.box(Vector3(0.45, 0.12, 0.7), QUAD_DARK, 0.8)
	seat.position = Vector3(0.0, QUAD_WHEEL_M + 0.53, 0.25)
	quad.add_child(VenueView._quiet(seat))
	for rack_z: float in [-0.75, 0.75]:
		var rack := Art.box(Vector3(1.0, 0.05, 0.4), QUAD_DARK, 0.6)
		rack.position = Vector3(0.0, QUAD_WHEEL_M + 0.5, rack_z)
		quad.add_child(VenueView._quiet(rack))
	var bar := Art.box(Vector3(0.75, 0.05, 0.05), QUAD_DARK, 0.5)
	bar.position = Vector3(0.0, QUAD_WHEEL_M + 0.85, -0.35)
	quad.add_child(VenueView._quiet(bar))
	for x: float in [-0.5, 0.5]:
		for z: float in [-0.6, 0.6]:
			var wheel := Art.cylinder(QUAD_WHEEL_M, 0.24, QUAD_DARK, 12)
			wheel.rotation.z = PI / 2.0
			wheel.position = Vector3(x, QUAD_WHEEL_M, z)
			quad.add_child(VenueView._quiet(wheel))
	# The marshal astride it, in a hi-vis vest and a helmet, hands on the bar.
	var rider := People.driver(QUAD_MARSHAL, false, true, Color(0.95, 0.95, 0.94), QUAD_BODY)
	# Turned to face the bar (the figure faces +z), its hips
	# (People.DRIVER_HIPS_M) on the seat.
	rider.rotation.y = PI
	rider.position = Vector3(0.0, QUAD_WHEEL_M + 0.59, 0.25) - rider.basis * People.DRIVER_HIPS_M
	quad.add_child(rider)
	return quad


# For the tests: where the walkers and the quad are.
func walkers() -> Array[Flagman]:
	return _walkers


func quad() -> Node3D:
	return _quad
