# The cameras on the pull: far behind the tractor and close, just behind
# it (the tractor about two thirds of the screen's height), both turning
# with the tractor; in the cab, and beside the tractor. next() switches
# between them. In reverse the cab camera turns to look back over the
# hitch. While the hitch meets the hook (backing up to
# the sled, and backing off to release the chain), the rig shows the hitch
# from the side instead, unless the player is in the cab or taps the
# camera button; then it goes back to the view picked.
class_name CameraRig
extends Node3D

enum View { CHASE, CLOSE, CAB, SIDE }

# Where the chase camera sits from what it follows, along the tractor's
# heading (x ahead, y left, z up) [m]; and the fixed-direction cameras, in
# the track's axes (x along, y left, z up) [m].
const CHASE_OFFSET := Vector3(-20.0, 3.0, 9.0)
# On the right, inside the straw bales: the grandstand is on the left.
const SIDE_OFFSET := Vector3(-2.0, -10.0, 3.5)
# The hitch camera: square to the sled's line, on its right (where the
# parking is, away from the grandstand), low, so the hitch and the hook
# show apart; farther out the farther apart they are, so both stay in view
# [m, m per m apart].
const HITCH_OUT_M := 6.0
const HITCH_UP_M := 2.2
const HITCH_BACK_PER_M := 0.9
# The tow camera, over the way back behind the pickup: off to the left
# behind the tractor's stopping place, in the track's axes (x along, y left,
# z up) from the tractor [m], turning after it slowly [1/s]; its field of
# view [deg]. The view shifted so the tractors show right of a panel on the
# left: this share of the half width.
const TOW_OFFSET := Vector3(-8.5, 10.5, 4.5)
const TOW_RATE_PER_S := 4.0
const TOW_FOV_DEG := 50.0
const TOW_ASIDE_SHARE := 0.42
# How fast the cab camera turns to look back in reverse, and forward again
# [1/s].
const CAB_TURN_RATE_PER_S := 6.0
# Looking back the driver turns round and raises up over the seat back,
# over the right shoulder, and looks down past the hitch: from where the
# eyes look ahead, along, left and up on the tractor [m]; and how far down
# [rad]. So the back of the fenders, a little of the rear wheels and the
# chain leaving the hitch stay in the bottom of the view, as the tractor's
# own reference.
const CAB_BACK_SHIFT := Vector3(-0.3, -0.12, 0.22)
# The tilt comes on top of the eyes' own look down ahead
# (TractorView.EYES_DOWN_RAD): together 0.62 rad down.
const CAB_BACK_PITCH_RAD := -0.62 + TractorView.EYES_DOWN_RAD
# From this share of the turn on the driver's own seat is not drawn: before
# its high back comes into view, so it never flashes past.
const CAB_SEAT_GONE_AT := 0.1
# The close camera: this far behind the tractor's rear axle along its
# heading and this high, looking at a point this far ahead of the axle
# and this high, with a narrower view than the others [m, degrees]: the
# tractor fills about two thirds of the screen's height, the chain and
# the sled's front below it.
const CLOSE_BACK_M := 4.2
const CLOSE_UP_M := 3.4
const CLOSE_LOOK_AHEAD_M := 1.5
const CLOSE_LOOK_UP_M := 0.8
const CLOSE_FOV_DEG := 50.0
# How fast the chase and close cameras turn to the tractor's heading [1/s].
const HEADING_TURN_RATE_PER_S := 3.0
# How fast a camera catches up with its place [1/s].
const FOLLOW_RATE_PER_S := 6.0
# Far enough to see the hills round the field (VenueView) [m].
const FAR_M := 900.0
# How far a camera shakes at full rumble [m], and how fast.
const SHAKE_M := 0.06
const SHAKE_RATE := 29.0

var view := View.CHASE
# How hard the tractor works, 0 to 1: the near cameras shake with it.
var rumble := 0.0
# The tractor's own camera at the driver's eyes (TractorView.cab_camera):
# it moves with the tractor, so follow() leaves it be. Without one, next()
# skips the cab.
var cab: Camera3D = null:
	set(value):
		if value == cab:
			return
		cab = value
		if cab != null:
			_cab_ahead = cab.position
			_cab_ahead_rotation = cab.rotation
			# A tractor built again brings a new cab camera: the view stays
			# in the cab.
			if view == View.CAB and cab.is_inside_tree() and not _cameras.is_empty():
				current_camera().make_current()
var _time_s := 0.0
# Reversing: the cab camera looks back (set_reversing).
var _reversing := false
var _cab_turn := 0.0
# Where the cab camera looks ahead from, on the tractor.
var _cab_ahead := Vector3.ZERO
var _cab_ahead_rotation := Vector3.ZERO
# The hitch camera is wanted now (show_hitch), and the player has not
# switched it away since.
var _hitch_wanted := false
var _hitch_dismissed := false
var _hitch_camera := Camera3D.new()
var _hitch_apart_m := 0.0
var _hitch_heading_rad := 0.0
var _heading_rad := 0.0
# Watching the tow back (show_tow); where that camera looks.
var _tow_wanted := false
var _tow_camera := Camera3D.new()
var _tow_at := Vector3.INF
# The rig's own cameras, by View. The cab's slot holds one never placed or
# shown: the cab view is the tractor's camera (`cab`).
var _cameras: Array[Camera3D] = []
# Where each of the rig's cameras is going, by View: filled in place every
# frame, not made anew.
var _places: Array[Vector3] = []


func _ready() -> void:
	for i in View.size():
		var camera := Camera3D.new()
		camera.far = FAR_M
		if i == View.CLOSE:
			camera.fov = CLOSE_FOV_DEG
		add_child(camera)
		_cameras.append(camera)
		_places.append(Vector3.ZERO)
	_hitch_camera.far = FAR_M
	add_child(_hitch_camera)
	_tow_camera.far = FAR_M
	_tow_camera.fov = TOW_FOV_DEG
	add_child(_tow_camera)
	_cameras[view].make_current()


# A view's name in the settings file, and the view of that name: the far
# camera for one unknown.
static func view_name(of: View) -> String:
	return String(View.keys()[of]).to_lower()


static func view_from_name(text: String) -> View:
	return View.get(text.to_upper(), View.CHASE) as View


func next() -> void:
	if showing_hitch():
		# The tap dismisses the hitch camera: back to the view picked.
		_hitch_dismissed = true
		current_camera().make_current()
		return
	# From the cab, while the hitch is wanted, the next view is the hitch's.
	view = ((view + 1) % View.size()) as View
	if view == View.CAB and cab == null:
		view = ((view + 1) % View.size()) as View
	current_camera().make_current()


func current_camera() -> Camera3D:
	if _tow_wanted:
		return _tow_camera
	if showing_hitch():
		return _hitch_camera
	if view == View.CAB:
		# Picked, as kept from the last launch, before there is a tractor: the
		# far camera until then.
		return cab if cab != null else _cameras[View.CHASE]
	return _cameras[view]


# The hitch from the side, while `wanted` (the hitch meeting the hook,
# `apart_m` from it, square to the sled's heading `heading_rad`); not from
# the cab, nor once the player has switched it away. Off again, the view
# picked comes back.
func show_hitch(wanted: bool, apart_m: float = 0.0, heading_rad: float = 0.0) -> void:
	_hitch_apart_m = apart_m
	_hitch_heading_rad = heading_rad
	if not wanted:
		_hitch_dismissed = false
	if wanted == _hitch_wanted:
		return
	_hitch_wanted = wanted
	current_camera().make_current()


# The way back behind the pickup, from beside it, while `wanted`; off
# again, the view picked comes back.
func show_tow(wanted: bool) -> void:
	if wanted == _tow_wanted:
		return
	_tow_wanted = wanted
	_tow_at = Vector3.INF
	current_camera().make_current()


# The tow camera follows `target` (between the tractor and the pickup) at a
# distance, a slow pan; the first frame there at once.
func follow_tow(target: Vector3, delta: float) -> void:
	var weight := 1.0 if _tow_at == Vector3.INF else 1.0 - exp(-TOW_RATE_PER_S * delta)
	_tow_at = target if _tow_at == Vector3.INF else _tow_at.lerp(target, weight)
	_tow_camera.global_position = _tow_at \
			+ TrackSpace.point(TOW_OFFSET.x, TOW_OFFSET.y, TOW_OFFSET.z)
	_tow_camera.look_at(_tow_at, Vector3.UP)
	var view_px := get_viewport().get_visible_rect().size
	_tow_camera.h_offset = -TOW_ASIDE_SHARE * TOW_OFFSET.length() \
			* tan(deg_to_rad(TOW_FOV_DEG) / 2.0) * view_px.x / maxf(view_px.y, 1.0)


func showing_hitch() -> bool:
	return _hitch_wanted and not _hitch_dismissed and view != View.CAB


# In reverse the cab camera looks back over the hitch.
func set_reversing(reversing: bool) -> void:
	_reversing = reversing


# Back to the view picked, the cab looking ahead: for a new pull.
func reset_framing() -> void:
	_hitch_wanted = false
	_hitch_dismissed = false
	_hitch_apart_m = 0.0
	_hitch_heading_rad = 0.0
	_tow_wanted = false
	_tow_at = Vector3.INF
	_reversing = false
	_cab_turn = 0.0
	_turn_cab()
	current_camera().make_current()


# Follows a point on the track (the tractor, or between it and the sled),
# the chase and close cameras along `heading_rad` (the tractor's,
# TrackSpace); `smooth` false to jump there.
func follow(target: Vector3, delta: float, smooth: bool = true, heading_rad: float = 0.0) -> void:
	var weight := 1.0 - exp(-FOLLOW_RATE_PER_S * delta) if smooth else 1.0
	if not smooth:
		_jump(heading_rad)
	_heading_rad = lerp_angle(_heading_rad, heading_rad,
			1.0 - exp(-HEADING_TURN_RATE_PER_S * delta) if smooth else 1.0)
	_time_s += delta
	# A small, quick wobble, out of step on each axis.
	var t := _time_s * SHAKE_RATE
	var shake := Vector3(sin(t), sin(1.3 * t + 1.0), sin(0.7 * t + 2.0)) * SHAKE_M * rumble
	var along := cos(_heading_rad)
	var across := sin(_heading_rad)
	var ahead := TrackSpace.point(along, across, 0.0)
	_places[View.CHASE] = target + TrackSpace.point(CHASE_OFFSET.x * along - CHASE_OFFSET.y * across,
			CHASE_OFFSET.x * across + CHASE_OFFSET.y * along, CHASE_OFFSET.z)
	_places[View.CLOSE] = target - ahead * CLOSE_BACK_M + Vector3.UP * CLOSE_UP_M
	_places[View.SIDE] = target + TrackSpace.point(SIDE_OFFSET.x, SIDE_OFFSET.y, SIDE_OFFSET.z)
	var out_m := HITCH_OUT_M + HITCH_BACK_PER_M * _hitch_apart_m
	var hitch_place := target + TrackSpace.point(0.0, -out_m, HITCH_UP_M) \
			.rotated(Vector3.UP, _hitch_heading_rad)
	_hitch_camera.global_position = _hitch_camera.global_position.lerp(hitch_place, weight)
	_hitch_camera.look_at(target, Vector3.UP)
	_cab_turn = lerpf(_cab_turn, 1.0 if _reversing else 0.0,
			1.0 - exp(-CAB_TURN_RATE_PER_S * delta) if smooth else 1.0)
	_turn_cab()
	for i in View.size():
		if i == View.CAB:
			continue
		var camera := _cameras[i]
		# The close camera held at its place, so the tractor stays as big at
		# speed; the others catch up with theirs.
		camera.global_position = _places[i] if i == View.CLOSE \
				else camera.global_position.lerp(_places[i], weight)
		var looking_at := target + ahead * CLOSE_LOOK_AHEAD_M + Vector3.UP * CLOSE_LOOK_UP_M \
				if i == View.CLOSE else target
		camera.look_at(looking_at + shake, Vector3.UP)


# Forgets where the cameras were and how they looked, before a jump. Easing
# all the way from there is not enough: from a place that is no number (a
# pull gone wrong) it never gets anywhere, and look_at() keeps the old scale.
func _jump(heading_rad: float) -> void:
	_heading_rad = heading_rad
	_hitch_camera.global_transform = Transform3D.IDENTITY
	_tow_camera.global_transform = Transform3D.IDENTITY
	for camera in _cameras:
		camera.global_transform = Transform3D.IDENTITY


# The cab camera turned `_cab_turn` of the way to looking back.
func _turn_cab() -> void:
	if cab == null:
		return
	cab.position = _cab_ahead + TrackSpace.point(CAB_BACK_SHIFT.x, CAB_BACK_SHIFT.y,
			CAB_BACK_SHIFT.z) * _cab_turn
	cab.rotation = _cab_ahead_rotation + Vector3(CAB_BACK_PITCH_RAD * _cab_turn, PI * _cab_turn,
			0.0)
	# Looking back over the seat, not into it.
	cab.set_cull_mask_value(TractorView.SEAT_LAYER, _cab_turn < CAB_SEAT_GONE_AT)
