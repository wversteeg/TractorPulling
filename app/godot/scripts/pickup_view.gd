# The pickup tractor that fetches a pulling tractor from the class that may
# not drive back (or whose engine broke): a farm tractor (TractorView) with
# a pole on its three-point linkage, a pin standing up at its end, which goes
# up into the hole of the hook on the puller's nose (TractorView). It is drawn where the run has
# it (TractorPullRun.get_snapshot()'s "pickup"): waiting at the end of the
# track, backing up to the nose, raising it, and towing the tractor back to
# its bay. Hidden while the run has none.
class_name PickupView
extends Node3D

# The pole (tools/models/pickup_hitch.py), its pin this far behind the lower
# links' turning point [m].
const POLE := "res://assets/models/pickup_pole.glb"
const PIN_BEHIND_M := 2.3
# Where the lower links turn on the tractor: behind the rear axle (with the
# pin's distance, the core's tow::kPoleReach_m) and above the ground, as
# high as the hook [m].
const LINKS_BEHIND_M := 0.3
const LINKS_UP_M := TractorView.PICKUP_HOOK_UP_M
# How far the raised pole's end is up (the core's tow::kRaise_m); lowered,
# the pin's top is under the hook, and it is up in the hole by this share of
# the raising [m].
const RAISE_M := 0.3
const LOWERED_M := 0.15
const PIN_IN_BY := 0.15
# A farm tractor of the size the core drives (tow::kWheelbase_m): as
# TractorPullRun.get_dimensions() names its sizes. Front weights balance
# what it lifts.
const WHEELBASE_M := 2.6
const REAR_RADIUS_M := 0.8
const DIMENSIONS := {
	"protection": "cab", "wheelbase_m": WHEELBASE_M, "rear_axle_height_m": REAR_RADIUS_M,
	"rear_track_m": 1.8, "front_track_m": 1.65, "rear_tire_radius_m": REAR_RADIUS_M,
	"rear_tire_width_m": 0.5, "rear_tire_tread": "farm", "front_tire_radius_m": 0.52,
	"front_tire_width_m": 0.36, "hitch_height_m": 0.5, "hitch_behind_rear_axle_m": 0.4,
	"wheelie_bar": false, "ballast_mass_kg": 600.0, "ballast_position": 1.0,
	"rated_omega_rad_s": 220.0, "stall_omega_rad_s": 60.0, "max_net_power_w": 90000.0,
}
const PAINT := Color(0.16, 0.3, 0.62)
const POLE_PAINT := Color(0.92, 0.7, 0.12)
const STYLE := "farm_modern"
# Its engine and throttle: idling, and as it drives [rad/s].
const IDLE_RAD_S := 85.0
const DRIVING_RAD_S := 170.0
const DRIVING_THROTTLE := 0.4
# Slower than this it stands [m/s].
const STANDS_M_S := 0.05

var tractor := TractorView.new()
# The pole, turning about the links' ends on the tractor.
var pole := Node3D.new()
var _built := false


# Its parts in the tree from the start, so that they go with it even when no
# pull was ever built.
func _init() -> void:
	add_child(tractor)
	tractor.add_child(pole)


func _ready() -> void:
	visible = false


# The tractor and its pole, once.
func build() -> void:
	if _built:
		return
	_built = true
	var look := TractorLook.new()
	look.name = "Pickup"
	look.paint = PAINT
	look.paint_dark = PAINT.darkened(TractorLook.DARKER)
	look.number = ""
	look.smoke = 0.0
	look.style_id = STYLE
	tractor.look = look
	tractor.build(DIMENSIONS)
	var model := (load(POLE) as PackedScene).instantiate() as Node3D
	model.rotation.y = PI / 2.0
	Art.surface_model(model, _surface)
	pole.add_child(model)
	pole.position = TrackSpace.point(-LINKS_BEHIND_M, 0.0, LINKS_UP_M)


# The pickup as the run has it: `s` the snapshot's "pickup", {} for none.
func show_pickup(s: Dictionary, delta: float) -> void:
	visible = not s.is_empty()
	if not visible:
		return
	build()
	var speed := float(s["speed_m_s"])
	var driving := absf(speed) > STANDS_M_S
	var rear_ground := float(s["rear_ground_m"])
	var front_ground := float(s["front_ground_m"])
	tractor.show_snapshot({
		"tractor_x_m": s["x_m"], "tractor_y_m": s["y_m"],
		"tractor_heading_rad": s["heading_rad"],
		"tractor_pitch_rad": 0.0,
		"tractor_speed_m_s": speed,
		"steering_rad": atan(WHEELBASE_M * float(s["curvature_per_m"])),
		"rear_left_omega_rad_s": speed / REAR_RADIUS_M,
		"rear_right_omega_rad_s": speed / REAR_RADIUS_M,
		"engine_omega_rad_s": DRIVING_RAD_S if driving else IDLE_RAD_S,
		"engine_running": true, "throttle": DRIVING_THROTTLE if driving else 0.0,
	}, delta)
	# The ground it stands on (the pile): the whole tractor, pole and all.
	tractor.position.y = rear_ground
	tractor.rotation.x = atan((front_ground - rear_ground) / WHEELBASE_M)
	# Its back end up is nose-down about the links.
	pole.rotation.x = -asin(pin_up_m(float(s["raised"])) / PIN_BEHIND_M)


# How far the pin is over its height at the hook of a tractor at rest,
# the pole raised by the share `raised`: under the hook first, then up into
# its hole, and up with the nose [m].
static func pin_up_m(raised: float) -> float:
	return RAISE_M * raised - LOWERED_M * (1.0 - minf(raised / PIN_IN_BY, 1.0))


# Where the pin carries the hook [the scene's axes].
func pin_position() -> Vector3:
	return pole.to_global(TrackSpace.point(-PIN_BEHIND_M, 0.0,
			TractorView.PICKUP_HOOK_UP_M - LINKS_UP_M))


func _surface(slot: String) -> Material:
	match slot:
		"paint_main":
			return Art.paint(POLE_PAINT)
		"steel":
			return Art.worn_steel()
	return Art.material(TractorView.FRAME, 0.5, 0.3)
