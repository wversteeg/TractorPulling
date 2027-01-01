# Steering by tilting the phone, held in landscape like a steering wheel:
# rolling it about the screen's normal, its left side down, steers left.
# Whatever angle the phone is held at when the pull begins (centre()) is
# straight ahead, so it works sitting, standing or lying down (lying flat
# then, the first angle it is lifted to is straight ahead); FULL_TILT_DEG
# either way is the steering control's end (-1 full right, 1 full left,
# the run's convention). The control grows slowly at first (shape()), so
# small corrections near straight ahead stay small and a full lock still
# takes FULL_TILT_DEG. The core's dead zone and steering rate then shape
# it, as they do the slider (data/controls/easy.toml, pro.toml): through
# the curve its 3 % dead zone is about 3.4° of roll, enough for a hand
# that never holds a phone quite still.
#
# The angle is read from gravity in the screen's plane, so it does not
# matter which in-plane axes the platform reports it in. `gravity` gives
# it, Input.get_gravity() by default (m/s², zero without a sensor). Android
# makes it up from other sensors, and a phone may not report it: then
# `accelerometer` does, which in a hand held nearly still is gravity too,
# smoothed (update()), as it feels the game's own haptics. A test hands in
# its own.
class_name TiltSteering
extends RefCounted

# The roll either way that steers fully [degrees].
const FULL_TILT_DEG := 35.0
# The control grows as the tilt's share to this power: above 1, gentle
# near straight ahead and quicker towards full lock.
const RESPONSE_POWER := 1.5
# Gravity in the screen's plane below this share of its whole: the phone
# lies (nearly) flat, the roll is not defined, so the last reading holds.
const MIN_IN_PLANE_SHARE := 0.3

# The accelerometer is smoothed over about this long [s]: past a haptic
# pulse, yet quick to follow the hands.
const SMOOTHING_S := 0.1

var gravity: Callable = Input.get_gravity
var accelerometer: Callable = Input.get_accelerometer
# The accelerometer's reading smoothed [m/s²]; zero before its first.
var _smoothed := Vector3.ZERO
var _centre_rad := 0.0
# Whether _centre_rad holds a reading: not while the phone lay flat.
var _centred := false
var _steering := 0.0


# Whether the device has a motion sensor to steer with. Android reads zero
# until a sensor's first event, so the game keeps asking rather than once.
func available() -> bool:
	return _down() != Vector3.ZERO


# The phone's angle now is straight ahead; lying flat, the first angle it
# is lifted to will be.
func centre() -> void:
	var roll: Variant = _roll()
	_centred = roll != null
	_centre_rad = float(roll) if _centred else 0.0
	_steering = 0.0


# -1 (full right) to 1 (full left).
func steering() -> float:
	var roll: Variant = _roll()
	if roll != null:
		if not _centred:
			_centre_rad = float(roll)
			_centred = true
		var tilt_rad := wrapf(float(roll) - _centre_rad, -PI, PI)
		_steering = shape(rad_to_deg(tilt_rad))
	return _steering


# The steering control for a roll of `tilt_deg` from straight ahead, left
# positive: -1 to 1.
static func shape(tilt_deg: float) -> float:
	var share := clampf(absf(tilt_deg) / FULL_TILT_DEG, 0.0, 1.0)
	return signf(tilt_deg) * pow(share, RESPONSE_POWER)


# A frame of `delta` seconds further: smooths the accelerometer.
func update(delta: float) -> void:
	var raw: Vector3 = accelerometer.call()
	if raw == Vector3.ZERO or _smoothed == Vector3.ZERO:
		_smoothed = raw
	else:
		_smoothed = _smoothed.lerp(raw, 1.0 - exp(-delta / SMOOTHING_S))


# What both sensors read, for a problem's report (in English).
func describe() -> String:
	return "Gravity %s, accelerometer %s" % [gravity.call(), accelerometer.call()] # not a text


# Gravity as the phone reports it [m/s²], zero without a sensor.
func _down() -> Vector3:
	var g: Vector3 = gravity.call()
	return g if g != Vector3.ZERO else _smoothed


# The phone's roll about the screen's normal [rad], or null lying flat.
# Rolled by θ with its left side down, gravity in the screen's plane turns
# the other way: its x grows as sin θ.
func _roll() -> Variant:
	var g := _down()
	var in_plane := Vector2(g.x, g.y)
	if g == Vector3.ZERO or in_plane.length() < MIN_IN_PLANE_SHARE * g.length():
		return null
	return atan2(in_plane.x, in_plane.y)
