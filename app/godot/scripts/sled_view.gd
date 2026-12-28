# The sled, fitted from the models made in Blender (tools/models/sled_*.py)
# to the run's sizes, after the owner's photos of modern Dutch transfer
# sleds: 12.5 m long and 2.55 m wide (the most a trailer may be on European
# roads). Up front the pan, a steel deck as wide as the sled with lamps
# along its edges and the knives bolted under it, slides on the track from
# just behind the front's push plate back to the middle of the sled. Above
# it the narrower body: a beam with chevrons along it, on whose rails the
# weight box rides forward as the sled advances, and a wedge-shaped belly
# from it down to the pan. The box is open on top: steel slabs as wide as
# it, stood in from its back towards its front. At the back a tandem axle
# of dual wheels (eight tires, as wide as the pan) with an angular cover
# over each side's, and behind them the rear section, clad all round down
# to about 30 cm over the track, with the operator's glass cab right at the
# back and the engine low between the cab and the box, a lamp on a mast and
# an exhaust stack at the cab's back corners. The push-down cylinders stand
# between the body and the pan's back. The hook is on a tongue out of the
# front's foot, before a steel push plate with two rubber-faced panels and
# a notch between them (the tractor's rear tires stop against them:
# sled::Fenders), with a flag on a mast behind it. The push-down shows: as
# it comes on, the rear wheels are lifted off the track (drawn a little
# higher than the few centimetres a real sled lifts them, to be seen from
# the tractor's seat). The lamp is green while the chain pulls on the hook,
# red once the sled has stopped after the pull (until it drives back), and
# off otherwise. The sponsors, if there are any, have boards on it (Sponsors).
#
# Two transport wheels stand either side of the pan, near its front, on
# arms hinged off the body. Driving back the sled rides on them, swung
# down outside the pan, with the pan lifted off the track: they come down
# as the weight box runs back at the end of the pull. Before the next pull
# the operator swings them up and over onto the pan beside the body,
# within the sled's width, setting the pan down (the sled preparation,
# while the tractor comes to the sled). The box holds as many slabs as its
# mass for the pull makes (show_box_mass).
class_name SledView
extends Node3D

# The turn's stages from the chain coming off on, driving back or fetched
# by the pickup: the sled drives itself back to the start line.
const CHAIN_OFF_STAGES := ["to_the_parking", "clearing_the_sled", "picked_up", "towed_back",
		"parked"]

const PAINT := Color(0.97, 0.45, 0.07)
const PAINT_DARK := Color(0.66, 0.29, 0.05)
const STEEL := Color(0.27, 0.25, 0.23)
const DARK := Color(0.1, 0.1, 0.11)
const BAND := Color(0.86, 0.85, 0.82)       # the belly and the light panels
const RIM := Color(0.8, 0.8, 0.82)
const AMBER := Color(1.0, 0.45, 0.05)
const TAIL_LAMP := Color(0.75, 0.04, 0.03)
const WORK_LAMP := Color(1.0, 0.95, 0.82)
const REFLECTOR := Color(0.86, 0.88, 0.9)
# How the side lamps and the reflector show by day: a little of their own
# light (the evening's floodlights do the rest).
const AMBER_GLOW := 0.9
const TAIL_GLOW := 0.5
const REFLECTOR_GLOW := 0.12
const WEIGHT := Color(0.28, 0.29, 0.31)
const LAMP_GREEN := Color(0.2, 0.9, 0.25)
const LAMP_RED := Color(1.0, 0.15, 0.1)
const LAMP_DARK := Color(0.25, 0.25, 0.25)
# The models, each fitted to its place by _part().
const MODEL := "res://assets/models/sled_%s.glb"
# The push plate across the front, on the pan [m]: its half width, its
# height over the track and how thick it is behind its face, where the
# tractor's rear tires meet it. How far behind the hook the face is comes
# with the run's sizes.
const PLATE_HALF_M := 1.23
const PLATE_HEIGHT_M := 1.25
const PLATE_THICK_M := 0.14
# The operator's side of the front: the body ends this far behind the
# plate's frame [m].
const PLATE_FRAME_M := 0.46
# The folding fenders at the plate's ends, unfolded for the pull: each this
# wide past the plate, this high, and this thick; their hinges this far
# behind the plate's face and their foot this far over the track [m].
const FOLDING_FENDER_M := 0.8
const FOLDING_FENDER_HEIGHT_M := 0.95
const FOLDING_FENDER_THICK_M := 0.15
const FOLDING_HINGE_BEHIND_M := 0.15
const FOLDING_FENDER_FOOT_M := 0.075
# Unfolded, they stand angled forward, towards the tractor, this far from
# straight out [rad]; they are not rigid: the pull's jolts swing them a
# little on their hinges, a damped spring about that angle. Its natural
# frequency [rad/s] and damping ratio, how far a change of the sled's
# speed throws them [rad per m/s], a slight shake with the sled's speed
# [rad per m/s, at this many shakes per metre travelled], and the most
# they swing [rad].
const FOLDING_FENDER_ANGLE_RAD := PI / 4.0
const FLAP_OMEGA_RAD_S := 9.0
# The longest step the swing takes at once, well inside its stability
# (2 / FLAP_OMEGA_RAD_S) [s].
const FLAP_LONGEST_STEP_S := 0.05
const FLAP_DAMPING := 0.25
const FLAP_KICK_RAD_PER_M_S := 0.25
const FLAP_SHAKE_RAD_PER_M_S := 0.02
const FLAP_SHAKES_PER_M := 3.0
const FLAP_MOST_RAD := 0.15
# The mast behind the plate, on the left, its arm reaching forward with the
# flag hung under it [m].
const MAST_BEHIND_FACE_M := 0.68
const MAST_REACH_M := 0.55
const MAST_TOP_M := 3.22
const MAST_SIDE_M := 0.95
const MAST_WIDTH_M := 0.07
const FLAG_SIZE_M := Vector2(0.45, 0.3)
const FLAG := Color(0.9, 0.08, 0.06)
# The tandem axle: each axle this far ahead and behind of the wheels' point
# of contact the simulation has [m].
# Between the tandem's front and rear tires, tread to tread [m]: the axles
# stand a tire's diameter and this apart (_tandem_half_m).
const TANDEM_TIRE_GAP_M := 0.1
# The gap between the tires side by side [m].
const WHEEL_CLEAR_M := 0.05
# How far a wheel's hub reaches past its tire [m].
const WHEEL_HUB_M := 0.03
# The cab at the very back: glass over a steel frame [m]; the engine's low
# housing ahead of it, hardly seen [m].
const GLASS := Color(0.55, 0.7, 0.8, 0.35)
const ENGINE := Color(0.13, 0.13, 0.14)
const CAB_ACROSS_M := 2.0
const CAB_LENGTH_M := 1.4
const CAB_BEHIND_M := 0.1           # the cab's back inside the sled's rear
const ENGINE_HEIGHT_M := 0.3      # its block; the air intake stands out of it
const ENGINE_ACROSS_M := 1.5
# The sled reaches back at least this far past a weight box starting far
# behind the wheels [m]. The rear section's covers rise round the box to
# this far over its top, where the cab stands on the deck across them [m].
const REAR_PAST_BOX_M := 0.1
const COVER_OVER_BOX_M := 0.05
const RUBBER := Color(0.06, 0.06, 0.06)
# The sled's look: its width and length, the frame's clearance over the
# rear wheels' tops, and the weight box's size [m].
const WIDTH_M := 2.55
const LENGTH_M := 12.5
const FRAME_OVER_WHEELS_M := 0.1
const CANOPY_M := 1.5             # the cab's roof above the deck
const BERM := Color(0.44, 0.31, 0.19)
const OPERATOR := Color(0.78, 0.88, 0.15)
const BERM_FLATNESS := 0.6        # its height, a share of its depth
const BERM_WIDTH_M := WIDTH_M + 0.2  # across the pan, spilling a little past it
# The body over the pan: the track the weight box slides on, narrower
# than the pan and than the box, which rides on its rails overhanging it.
# Its belly comes down to this over the pan's deck; its beam is this high
# over the track or higher where the transport wheels turn under it; its
# deck is just under the rails' top [m].
const BODY_WIDTH_M := 1.7
const BODY_OVER_PAN_M := 0.08
const BODY_OVER_WHEELS_M := 1.1
const COVER_GROUND_M := 0.3
const BODY_UNDER_BOX_M := 0.02
# The rear section's deck over the rails [m]; it is clad down to
# COVER_GROUND_M.
const DECK_OVER_RAILS_M := 0.1
# The covers over the tandem clear the tires by this much, are this thick,
# reach this far under the body, and down to this share of the axle's
# height [m].
const WHEEL_FENDER_CLEAR_M := 0.12
const WHEEL_FENDER_THICK_M := 0.035
const WHEEL_FENDER_UNDER_M := 0.04
const WHEEL_FENDER_FOOT := 0.827
# The pan: its front edge this far behind the push plate's face, under it;
# it reaches back to the middle of the sled; its deck's thickness and how
# deep the knives under it reach [m]. The body ends this far behind the
# front [m].
const PAN_BEHIND_FACE_M := 0.05
const PAN_THICK_M := 0.12
const KNIFE_DEPTH_M := 0.05
# Where the knives lie under the pan, as shares of its length from its back.
const KNIVES_FROM := 0.074
const KNIVES_TO := 0.648
# Held up by the cylinders, the pan's back stands this high off the track,
# the pan hinged at its front [m].
const PAN_BACK_LIFT_M := 0.08
# The dust rises behind the sled's rear, this high [m].
const DUST_ABOVE_GROUND_M := 0.3
const FRONT_GAP_M := 0.7
# The push-down cylinders, either side of the body: this far ahead of the
# pan's back and to the side, their foot and top over the track, and the
# rods' radius [m].
const RAM_AHEAD_M := 0.2
const RAM_SIDE_M := 1.02
const RAM_FOOT_M := 0.78
const RAM_TOP_M := 1.62
const RAM_SIZE_M := 0.18
const RAM_ROD_M := 0.045
# The box rides this far above the rails [m].
const BOX_LIFT_M := 0.12
const BOX_SIZE_M := Vector3(2.36, 0.8, 1.9)
const BOX_WALL_M := 0.05
const BOX_FLOOR_M := 0.08
# How far the wheels are drawn lifted with the push-down fully set [m].
const WHEEL_LIFT_M := 0.15
# The transport wheels: their size; this far behind the pan's front edge,
# and down, standing this far clear outside the pan; up, lying flat on
# the pan, hub up, this far in from its edge [m]. The body's beam over
# them is clear of them as they turn (BODY_OVER_WHEELS_M). How far down
# they lift the pan to drive back [m]; and how quickly they go up or down
# (a share a second: about two seconds).
const TRANSPORT_RADIUS_M := 0.4
const TRANSPORT_WIDTH_M := 0.24
const TRANSPORT_BEHIND_NOSE_M := 0.55
const TRANSPORT_CLEAR_OF_PAN_M := 0.03
const TRANSPORT_ARM_M := 0.05
const PAN_LIFT_M := 0.15
const TRANSPORT_RATE_PER_S := 0.5
# A weight in the box [kg]: a steel slab across the box, this thick
# [m], stood in from the box's back with this gap between slabs [m]. The
# box holds as many as fill its length: 14 t, the most it takes.
const BLOCK_KG := 500.0
const SLAB_THICK_M := 0.06
const SLAB_GAP_M := 0.004
const BOX_SLABS := 28
# The sponsors' boards [m]. On the weight box's sides, over its ribs: their
# length and height, and how far off the ribs.
const SPONSOR_ON_BOX_M := Vector2(1.84, 0.6)
const SPONSOR_OFF_M := 0.006
# The rear section's sizes as modelled (REAR_M, BACK_M, REAR_BOTTOM_M and
# WALL_TOP_M in tools/models/sled_body.py): along from, to; and up from, to.
# The places on it below are in the same axes, and move with it as it is
# fitted to the run's sizes.
const REAR_MODEL_ALONG_M := Vector2(-4.0, -1.67)
const REAR_MODEL_UP_M := Vector2(0.3, 2.57)
# The light panel on its side walls, inside the frame: along and up.
const SPONSOR_PANEL := Rect2(-3.865, 1.515, 1.73, 0.93)
# Across its back, beside the ladder, between the lamps and the radiator's
# grille: left of the middle from, to, and up from, to; and how far off the back.
const SPONSOR_BACK_LEFT_M := Vector2(-0.58, 1.14)
const SPONSOR_BACK_UP_M := Vector2(0.86, 1.74)
const SPONSOR_OFF_BACK_M := 0.012

var _box := Node3D.new()
# Where the rails end behind the wheels [m, negative: behind].
var _rear_m := -1.0
# The rails' top over the track [m].
var _rail_z_m := 1.6
var _box_weights: MultiMeshInstance3D = null
var _sponsor_boards: Array[MeshInstance3D] = []
# The slabs as shown, kept here too: a renderer keeps a MultiMesh's
# transforms, a headless run's does not.
var _slabs: Array[Transform3D] = []
# The pan and its lip, lifted on the transport wheels; the wheels on their
# arms, down when `transport` is 1.
var _pan := Node3D.new()
# The pan's plate, hinged at its front edge: its back held up while the
# cylinders hold it; and its length [m].
var _pan_hinge := Node3D.new()
var _pan_length_m := 4.0
var _transport_wheels: Array[Node3D] = []
var _transport_spin: Array[Node3D] = []
# 0 the transport wheels up (the pan on the track) to 1 down (the pan
# lifted, the sled on them).
var transport := 0.0
var _transport_angle := 0.0
var _hook := Marker3D.new()
var _wheels := Node3D.new()
var _lamp := MeshInstance3D.new()
var _lamp_material := StandardMaterial3D.new()
var _wheel_spin: Array[Node3D] = []
var _wheel_height_m := 0.5
var _wheel_angle := 0.0
# The dust the pan and its knives raise, billowing out behind the sled
# (DirtSpray).
# Made at the build, as a child: a node never added would leak.
var _dust: DirtSpray
# The push plate's face, ahead of the sled's middle [m].
var _face_m := 0.0
# The berm: loose soil heaped in front of the pan's lip.
var _berm := MeshInstance3D.new()
# The folding fenders' hinges, and their swing off the set angle [rad] and
# its rate [rad/s]; the sled's speed and travel last frame [m/s, m].
var _flaps: Array[Node3D] = []
# Half the tandem's axle spacing: a tire's radius and half the gap, so the
# front and rear tires clear each other [m].
var _tandem_half_m := 0.0
# Every place a slab can stand, whole, and a whole slab's height [m].
var _slab_places: Array[Transform3D] = []
var _slab_height_m := 0.0
var _flap_rad := 0.0
var _flap_rate_rad_s := 0.0
var _last_speed_m_s := 0.0
var _travel_m := 0.0
# The chain pulls on the hook: at least the tension that takes up the slack
# (the run's take_up_tension_n) [N].
var lamp_tension_n := 1000.0


# As TractorView's: parts never added to the tree are freed here.
func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE:
		for part: Node in [_box, _hook, _wheels, _lamp, _berm, _pan, _pan_hinge]:
			if part.get_parent() == null:
				part.free()


func build(d: Dictionary) -> void:
	var hook_ahead_m: float = d["hook_ahead_of_wheels_m"]
	var hook_height_m: float = d["hook_height_m"]
	_wheel_height_m = d["sled_wheel_radius_m"]
	_tandem_half_m = _wheel_height_m + TANDEM_TIRE_GAP_M / 2.0
	var wheel_width_m: float = d["sled_wheel_width_m"]
	# The frame over the wheels' tops, the box riding on it.
	var rail_z_m := 2.0 * _wheel_height_m + FRAME_OVER_WHEELS_M
	_rail_z_m = rail_z_m
	_rear_m = rear_of(d)
	lamp_tension_n = d["take_up_tension_n"]
	# The body ends behind the front, free of it: the operator stands there
	# to take the chain off. The pan runs forward under the push plate.
	var face_m := hook_ahead_m - float(d["fender_behind_hook_m"])
	_face_m = face_m
	var nose_m := face_m - PLATE_FRAME_M - 0.04 - FRONT_GAP_M
	var pan_front_m := face_m - PAN_BEHIND_FACE_M
	var pan_back_m := pan_back_of(d)
	_dust = DirtSpray.new(true)
	_dust.position = TrackSpace.point(_rear_m, 0.0, DUST_ABOVE_GROUND_M)
	_dust.set_width(WIDTH_M)
	add_child(_dust)
	_hook.position = TrackSpace.point(hook_ahead_m, 0.0, hook_height_m)
	_pan.add_child(_hook)

	# The pan: a long steel deck as wide as the sled on the track from
	# under the front back to the middle of the sled. (The simulation has
	# its contact's middle at pan_ahead_of_wheels_m; the deck drawn is the
	# real one's length.) The knives under it are in the ground while it is
	# down and show as it is lifted.
	add_child(_pan)
	_pan_length_m = pan_front_m - pan_back_m
	_pan_hinge.position = TrackSpace.point(pan_front_m, 0.0, 0.0)
	_pan.add_child(_pan_hinge)
	var half_m := WIDTH_M / 2.0
	_part("pan", Vector3(-_pan_length_m, -half_m, 0.0), Vector3(0.0, half_m, PAN_THICK_M),
			_pan_hinge, "Pan")
	_part("knives", Vector3(-_pan_length_m * (1.0 - KNIVES_FROM), -half_m, -KNIFE_DEPTH_M),
			Vector3(-_pan_length_m * (1.0 - KNIVES_TO), half_m, 0.0), _pan_hinge, "Knives")
	_add_rams(pan_back_m + RAM_AHEAD_M, pan_front_m)
	var wheels_at_m := nose_m - TRANSPORT_BEHIND_NOSE_M
	_add_transport_wheels(wheels_at_m)

	# The tandem axle at the back, dual wheels at each end of each axle:
	# eight tires, together as wide as the sled, their hubs included.
	add_child(_wheels)
	var tire_m := minf(wheel_width_m, (WIDTH_M - 2.0 * WHEEL_HUB_M - 3.0 * WHEEL_CLEAR_M) / 4.0)
	var inner_m := tire_m / 2.0 + WHEEL_CLEAR_M / 2.0
	var outer_m := inner_m + tire_m + WHEEL_CLEAR_M
	for axle_m: float in [-_tandem_half_m, _tandem_half_m]:
		var axle := Art.axle_cylinder(0.08, 2.0 * outer_m, DARK, 12)
		axle.position = TrackSpace.point(axle_m, 0.0, _wheel_height_m)
		_wheels.add_child(axle)
		for side: float in [-1.0, 1.0]:
			_add_wheel(axle_m, side * inner_m, tire_m)
			_add_wheel(axle_m, side * outer_m, tire_m)
	_add_front(face_m)
	_add_body(rail_z_m, nose_m)

	# The berm, built at a unit size; show_snapshot scales it to the soil.
	var berm_material := StandardMaterial3D.new()
	berm_material.albedo_color = BERM
	berm_material.normal_enabled = true
	berm_material.normal_texture = Art.ground_normal(0.2, 5, 8.0)
	berm_material.roughness = 1.0
	_berm.mesh = Art.cylinder_mesh(1.0, 1.0, BERM_WIDTH_M, 20)
	_berm.material_override = berm_material
	# On the track, not on the sled.
	_berm.top_level = true
	_berm.name = "Berm"
	add_child(_berm)
	_build_box()
	_build_cab(rail_z_m, float(d.get("box_start_ahead_of_wheels_m", 0.0)) - BOX_SIZE_M.z / 2.0)
	_add_sponsors(rail_z_m)
	_show_pushdown(0.0)
	_show_transport()
	_show_lamp(LAMP_DARK)


# The transport wheels: one either side of the pan near its front, each
# on an arm hinged at the pan's edge. Swung down (`transport` 1) the
# wheel stands on the track outside the pan; turned a quarter up (0) it
# lies flat on the pan, its hub up, within the sled's width, under the
# body's raised front.
func _add_transport_wheels(at_m: float) -> void:
	var down := Vector2(WIDTH_M / 2.0 + TRANSPORT_CLEAR_OF_PAN_M + TRANSPORT_WIDTH_M / 2.0,
			TRANSPORT_RADIUS_M)
	var up := Vector2(WIDTH_M / 2.0 - TRANSPORT_CLEAR_OF_PAN_M - TRANSPORT_RADIUS_M,
			PAN_THICK_M + TRANSPORT_WIDTH_M / 2.0)
	# The hinge a quarter turn takes the one to the other about (in the
	# across-up plane, outward and down from up).
	var hinge := Vector2((down.x - up.y + down.y + up.x) / 2.0, 0.0)
	hinge.y = down.y + up.x - hinge.x
	var arm := down - hinge
	for side: float in [-1.0, 1.0]:
		var holder := Node3D.new()
		holder.position = TrackSpace.point(at_m, side * hinge.x, hinge.y)
		holder.set_meta("side", side)
		add_child(holder)
		var bar := _painted(Vector3(TRANSPORT_ARM_M, arm.length(), TRANSPORT_ARM_M), PAINT_DARK)
		bar.position = TrackSpace.point(0.0, side * arm.x / 2.0, arm.y / 2.0)
		bar.rotation.z = side * atan2(arm.x, -arm.y)
		holder.add_child(bar)
		var spin := Node3D.new()
		spin.position = TrackSpace.point(0.0, side * arm.x, arm.y)
		holder.add_child(spin)
		_add_tire(spin, "small_wheel", TRANSPORT_RADIUS_M, TRANSPORT_WIDTH_M, side)
		_transport_wheels.append(holder)
		_transport_spin.append(spin)


# Where the transport wheels and the pan are drawn for `transport`: each
# arm turned a quarter, inward over the pan, when fully up.
func _show_transport() -> void:
	for holder in _transport_wheels:
		holder.rotation.z = -float(holder.get_meta("side")) * PI / 2.0 * (1.0 - transport)
	_pan.position = TrackSpace.point(0.0, 0.0, transport * PAN_LIFT_M)


# Down (1) while the sled goes back to the start line after the pull: from
# the moment the chain is off and the box runs back. Up (0) otherwise: the
# operator lifts them before the next pull. A pull from the line ends
# parked with the chain still on and the sled where it stopped: up.
static func transport_wanted(s: Dictionary) -> float:
	var going_back: bool = s.get("stage", "pulling") in CHAIN_OFF_STAGES \
			and not bool(s.get("chain_hooked", true))
	return 1.0 if going_back else 0.0


# At the start of a run: a whole turn starts with the sled on its transport
# wheels as it came back, and the operator lifts them while the tractor
# comes to the sled; a pull from the line starts with them up.
func start_run(s: Dictionary) -> void:
	transport = 1.0 if s.get("stage", "pulling") == "to_the_sled" else 0.0
	_show_transport()
	# The folding fenders at rest, nothing carried over from the last run.
	_flap_rad = 0.0
	_flap_rate_rad_s = 0.0
	_last_speed_m_s = 0.0
	_travel_m = 0.0
	_show_flaps()


# The slabs in the box: one for each BLOCK_KG of `box_mass_kg`, stood in
# from the box's back towards its front (at most what it holds), the last
# a part-slab as tall as its share of BLOCK_KG: so every lighter or heavier
# step the operator makes shows, the light classes' 10 % steps too.
func show_box_mass(box_mass_kg: float) -> void:
	var count := weight_count(box_mass_kg)
	_slabs.clear()
	for i in count:
		_slabs.append(_slab_at(i, 1.0))
	if count > 0:
		_slabs[count - 1] = _slab_at(count - 1, weight_fill(box_mass_kg) - float(count - 1))
	var multimesh := _box_weights.multimesh
	multimesh.visible_instance_count = count
	for i in count:
		multimesh.set_instance_transform(i, _slabs[i])


# Slabs shown for `box_mass_kg`: whole ones and a part-slab, rounded up.
static func weight_count(box_mass_kg: float) -> int:
	return ceili(weight_fill(box_mass_kg))


# The box's load in slabs, a part-slab as a fraction (at most BOX_SLABS).
static func weight_fill(box_mass_kg: float) -> float:
	return clampf(maxf(box_mass_kg, 0.0) / BLOCK_KG, 0.0, float(BOX_SLABS))


# Slab `i`, `share` of its full height, standing on the box's floor.
func _slab_at(i: int, share: float) -> Transform3D:
	var full: Transform3D = _slab_places[i]
	var bottom_m := full.origin.y - _slab_height_m / 2.0
	return Transform3D(Basis.from_scale(Vector3(1.0, share, 1.0)),
			Vector3(full.origin.x, bottom_m + share * _slab_height_m / 2.0, full.origin.z))


# How tall the last slab shown stands, as a share of a whole one.
func last_slab_share() -> float:
	var count := weights_shown()
	if count <= 0:
		return 0.0
	return _slabs[count - 1].basis.get_scale().y


# Slab `i` as shown, in the box.
func slab(i: int) -> Transform3D:
	return _slabs[i]


func weights_shown() -> int:
	return -1 if _box_weights == null else _slabs.size()


# A model (tools/models) in its place: fitted to the box between two
# corners in track axes (x ahead, y left, z up) [m] on `parent`, in the
# sled's materials.
func _part(model: String, from: Vector3, to: Vector3, parent: Node3D, part_name: String) -> Node3D:
	var part := Art.fitted_model(MODEL % model, to - from, _model_material)
	var middle := (from + to) / 2.0
	part.position = TrackSpace.point(middle.x, middle.y, middle.z)
	part.name = part_name
	parent.add_child(part)
	return part


# The sled's material for a model's slot, by the slot's name.
static func _model_material(slot: String) -> Material:
	match slot:
		"paint_main":
			return Art.paint(PAINT, 0.45)
		"paint_dark":
			return Art.paint(PAINT_DARK, 0.45)
		"band":
			return Art.paint(BAND, 0.45)
		"rim":
			return Art.paint(RIM, 0.35)
		"steel":
			return Art.worn_steel()
		"frame":
			return Art.material(DARK, 0.5, 0.3)
		"engine":
			return Art.paint(ENGINE, 0.6)
		"rubber":
			return Art.material(RUBBER, 0.95)
		"chrome":
			return Art.chrome()
		"aluminium":
			return Art.aluminium()
		"amber":
			return _glowing(AMBER, AMBER_GLOW)
		"tail_lamp":
			return _glowing(TAIL_LAMP, TAIL_GLOW)
		"lamp":
			return _glowing(WORK_LAMP, AMBER_GLOW)
		"reflector":
			return _glowing(REFLECTOR, REFLECTOR_GLOW)
		"glass":
			return _glass()
	push_error("the sled has no material for the slot \"%s\"" % slot)
	return Art.paint(PAINT, 0.45)


static var _slot_materials: Dictionary[String, StandardMaterial3D] = {}


# A lamp or reflector in `colour`, with `glow` of its own light.
static func _glowing(colour: Color, glow: float) -> StandardMaterial3D:
	var key := colour.to_html()
	if not _slot_materials.has(key):
		var m := StandardMaterial3D.new()
		m.albedo_color = colour
		m.roughness = 0.25
		m.emission_enabled = true
		m.emission = colour
		m.emission_energy_multiplier = glow
		_slot_materials[key] = m
	return _slot_materials[key]


static func _glass() -> StandardMaterial3D:
	if not _slot_materials.has("glass"):
		var m := StandardMaterial3D.new()
		m.albedo_color = GLASS
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.roughness = 0.1
		_slot_materials["glass"] = m
	return _slot_materials["glass"]


# The front, on the pan (the chain pulls the pan, and lifts its front): the
# push plate with the hook on its foot, a folding fender on a hinge at each
# end of it, and behind it the mast with the flag under its arm.
func _add_front(face_m: float) -> void:
	_part("front", Vector3(face_m - PLATE_THICK_M, -PLATE_HALF_M, 0.0),
			Vector3(face_m, PLATE_HALF_M, PLATE_HEIGHT_M), _pan, "PushPlate")
	# The folding fenders, unfolded for the pull, angled forward: wider than
	# the sled's road width, folded in to travel (_show_flaps turns them).
	for side: float in [1.0, -1.0]:
		var pivot := Node3D.new()
		pivot.position = TrackSpace.point(face_m - FOLDING_HINGE_BEHIND_M, side * PLATE_HALF_M,
				FOLDING_FENDER_FOOT_M)
		pivot.set_meta("side", side)
		_pan.add_child(pivot)
		_flaps.append(pivot)
		var flap := _part("wing", Vector3(-FOLDING_FENDER_THICK_M / 2.0, 0.0, 0.0),
				Vector3(FOLDING_FENDER_THICK_M / 2.0, FOLDING_FENDER_M, FOLDING_FENDER_HEIGHT_M),
				pivot, "FoldingFender%d" % (0 if side > 0.0 else 1))
		_mirror(flap, side)
	_show_flaps()
	var mast_m := face_m - MAST_BEHIND_FACE_M
	_part("mast", Vector3(mast_m, MAST_SIDE_M - MAST_WIDTH_M / 2.0, PAN_THICK_M),
			Vector3(mast_m + MAST_REACH_M, MAST_SIDE_M + MAST_WIDTH_M / 2.0, MAST_TOP_M), _pan,
			"Mast")
	var cloth := QuadMesh.new()
	cloth.size = FLAG_SIZE_M
	var flag_material := Art.material(FLAG, 0.8).duplicate() as StandardMaterial3D
	flag_material.cull_mode = BaseMaterial3D.CULL_DISABLED
	var flag := Art.instance(cloth, flag_material)
	flag.position = TrackSpace.point(mast_m + MAST_REACH_M, MAST_SIDE_M - FLAG_SIZE_M.x / 2.0,
			MAST_TOP_M - FLAG_SIZE_M.y / 2.0 - 0.09)
	_pan.add_child(flag)


# The models are the left side's: `part`, at its place on the left, moved to
# and mirrored for the right (`side` -1).
static func _mirror(part: Node3D, side: float) -> void:
	part.position.x *= side
	part.scale.x = side


# The push-down cylinders at the pan's back: the barrels on the body, the
# rods on the pan, sliding up into them as it is lifted.
func _add_rams(at_m: float, pan_front_m: float) -> void:
	for side: float in [1.0, -1.0]:
		var half_m := RAM_SIZE_M / 2.0
		var ram := _part("ram", Vector3(at_m - half_m, RAM_SIDE_M - half_m, RAM_FOOT_M),
				Vector3(at_m + half_m, RAM_SIDE_M + half_m, RAM_TOP_M), self,
				"Ram%d" % (0 if side > 0.0 else 1))
		_mirror(ram, side)
		var rod_m := (RAM_FOOT_M + RAM_TOP_M) / 2.0 - PAN_THICK_M
		var rod := Art.cylinder(RAM_ROD_M, rod_m, Color.WHITE, 12)
		rod.material_override = Art.chrome()
		rod.position = TrackSpace.point(at_m - pan_front_m, side * RAM_SIDE_M,
				PAN_THICK_M + rod_m / 2.0)
		_pan_hinge.add_child(rod)


# The body from the tandem to the nose, narrower than the pan, its belly
# down to just over it; over the tandem on each side a cover out to the
# sled's width; and behind it the rear section, closed all round, as wide
# as the sled, from COVER_GROUND_M over the track up, its walls rising
# round the weight box where it starts, open ahead for the box to run out,
# the cab on the deck across them.
func _add_body(rail_z_m: float, nose_m: float) -> void:
	var arch_half_m := _tandem_half_m + _wheel_height_m + WHEEL_FENDER_CLEAR_M
	var half_m := BODY_WIDTH_M / 2.0
	_part("body", Vector3(-arch_half_m, -half_m, PAN_THICK_M + BODY_OVER_PAN_M),
			Vector3(nose_m, half_m, rail_z_m + BOX_LIFT_M - BODY_UNDER_BOX_M), self, "SledBody")
	var cover_half_m := arch_half_m + WHEEL_FENDER_THICK_M
	for side: float in [1.0, -1.0]:
		var cover := _part("cover", Vector3(-cover_half_m, half_m - WHEEL_FENDER_UNDER_M,
				WHEEL_FENDER_FOOT * _wheel_height_m), Vector3(cover_half_m, WIDTH_M / 2.0,
				2.0 * _wheel_height_m + WHEEL_FENDER_CLEAR_M + WHEEL_FENDER_THICK_M), self,
				"WheelFender%d" % (0 if side > 0.0 else 1))
		_mirror(cover, side)
	_part("rear", Vector3(_rear_m, -WIDTH_M / 2.0, COVER_GROUND_M),
			Vector3(-arch_half_m, WIDTH_M / 2.0, _cab_floor_z(rail_z_m)), self, "RearSection")


# The cab's floor over the track: on the rear section's walls, over the box [m].
static func _cab_floor_z(rail_z_m: float) -> float:
	return rail_z_m + BOX_LIFT_M + BOX_SIZE_M.y + COVER_OVER_BOX_M


func _add_wheel(x_m: float, side_m: float, width_m: float) -> void:
	var spin := Node3D.new()
	spin.position = TrackSpace.point(x_m, side_m, _wheel_height_m)
	_wheels.add_child(spin)
	_wheel_spin.append(spin)
	_add_tire(spin, "wheel", _wheel_height_m, width_m, signf(side_m))


# A wheel's model on its spinning hub, its rim facing out to `side`.
func _add_tire(spin: Node3D, model: String, radius_m: float, width_m: float, side: float) -> void:
	var size := Vector3(radius_m, width_m / 2.0, radius_m)
	_mirror(_part(model, -size, size, spin, "Tire"), side)


# The weight box: an open steel box on a tray, the slabs standing in it
# across its width, the first at its back.
func _build_box() -> void:
	var size := BOX_SIZE_M
	_part("box", Vector3(-size.z, -size.x, -size.y) / 2.0, Vector3(size.z, size.x, size.y) / 2.0,
			_box, "WeightBox")
	# Every place a slab can go, the back one first (down the track is -z,
	# so the box's back is +z): show_box_mass() loads as many as the box's
	# mass makes.
	var slabs: Array[Transform3D] = []
	var slab := BoxMesh.new()
	var slab_height_m := size.y - 0.15
	_slab_height_m = slab_height_m
	slab.size = Vector3(size.x - 2.0 * BOX_WALL_M - 0.04, slab_height_m, SLAB_THICK_M)
	for i in BOX_SLABS:
		var z_m := size.z / 2.0 - BOX_WALL_M - SLAB_GAP_M - (i + 0.5) * (SLAB_THICK_M + SLAB_GAP_M)
		slabs.append(Transform3D(Basis(), Vector3(0.0, -size.y / 2.0 + BOX_FLOOR_M + slab_height_m / 2.0,
				z_m)))
	_slab_places = slabs
	_box_weights = Art.many(slab, slabs, Art.material(WEIGHT, 0.6, 0.4))
	# None shown until the box's mass is set (show_box_mass), as _slabs.
	_box_weights.multimesh.visible_instance_count = 0
	_slabs.clear()
	_box.add_child(_box_weights)
	add_child(_box)


# The cab at the very back on the rear section's deck, the operator seated
# in it facing the tractor; the engine's low dark block between the cab and
# the box's rear at its start; the exhaust stack and the lamp's mast at the
# cab's back corners. A class whose box starts far behind the wheels has it
# start beneath the cab, and no engine shown.
func _build_cab(rail_z_m: float, box_rear_m: float) -> void:
	var cab_back_m := _rear_m + CAB_BEHIND_M
	var cab_front_m := cab_back_m + CAB_LENGTH_M
	var cab_x_m := (cab_back_m + cab_front_m) / 2.0
	var deck_z_m := _cab_floor_z(rail_z_m)
	_part("cab", Vector3(cab_back_m, -CAB_ACROSS_M / 2.0, deck_z_m),
			Vector3(cab_front_m, CAB_ACROSS_M / 2.0, deck_z_m + CANOPY_M), self, "Cab")
	# In a high-visibility shirt, seated facing the tractor (TrackSpace's x
	# is the world's -z; People face +z), their hips on the seat.
	var operator := People.operator(OPERATOR)
	operator.rotation.y = PI
	operator.position = TrackSpace.point(cab_x_m + 0.27, 0.0, deck_z_m + 0.05)
	add_child(operator)
	var engine_from_m := cab_front_m + 0.1
	var engine_to_m := box_rear_m - 0.1
	if engine_to_m - engine_from_m > 0.2:
		var deck_m := rail_z_m + DECK_OVER_RAILS_M
		_part("engine", Vector3(engine_from_m, -ENGINE_ACROSS_M / 2.0, deck_m),
				Vector3(engine_to_m, ENGINE_ACROSS_M / 2.0, deck_m + ENGINE_HEIGHT_M), self,
				"Engine")
	var corner_y_m := CAB_ACROSS_M / 2.0 + 0.12
	var stack_from_m := deck_z_m
	var stack_m := deck_z_m + CANOPY_M + 0.4 - stack_from_m
	var exhaust := Art.cylinder(0.07, stack_m, Color(0.75, 0.75, 0.78), 10, 0.25, 0.9)
	exhaust.position = TrackSpace.point(cab_back_m + 0.2, -corner_y_m, stack_from_m + stack_m / 2.0)
	add_child(exhaust)
	var mast_m := deck_z_m + CANOPY_M + 0.5 - stack_from_m
	var mast := Art.cylinder(0.04, mast_m, STEEL, 8, 0.4, 0.6)
	mast.position = TrackSpace.point(cab_back_m + 0.2, corner_y_m, stack_from_m + mast_m / 2.0)
	add_child(mast)
	var lamp_mesh := SphereMesh.new()
	lamp_mesh.radius = 0.14
	lamp_mesh.height = 0.28
	_lamp.mesh = lamp_mesh
	_lamp_material.emission_enabled = true
	_lamp_material.emission_energy_multiplier = 2.0
	_lamp.material_override = _lamp_material
	_lamp.position = TrackSpace.point(cab_back_m + 0.2, corner_y_m, deck_z_m + CANOPY_M + 0.6)
	add_child(_lamp)


# The sponsors' boards, the first listed where it shows most: on the back,
# the next on the weight box's sides, then on the rear section's; fewer
# sponsors fill the rest in turn.
func _add_sponsors(rail_z_m: float) -> void:
	var sponsors := Sponsors.at(Sponsors.SLED)
	if sponsors.is_empty():
		return
	# From the rear section's model to where it is drawn.
	var along := func(x_m: float) -> float: return remap(x_m, REAR_MODEL_ALONG_M.x,
			REAR_MODEL_ALONG_M.y, _rear_m,
			-(_tandem_half_m + _wheel_height_m + WHEEL_FENDER_CLEAR_M))
	var up := func(z_m: float) -> float: return remap(z_m, REAR_MODEL_UP_M.x,
			REAR_MODEL_UP_M.y, COVER_GROUND_M, _cab_floor_z(rail_z_m))
	var low_m: float = up.call(SPONSOR_BACK_UP_M.x)
	var high_m: float = up.call(SPONSOR_BACK_UP_M.y)
	var back := Sponsors.board(sponsors[0],
			Vector2(SPONSOR_BACK_LEFT_M.y - SPONSOR_BACK_LEFT_M.x, high_m - low_m))
	back.position = TrackSpace.point(_rear_m - SPONSOR_OFF_BACK_M,
			(SPONSOR_BACK_LEFT_M.x + SPONSOR_BACK_LEFT_M.y) / 2.0, (low_m + high_m) / 2.0)
	add_child(back)
	_sponsor_boards.append(back)
	var from := Vector2(along.call(SPONSOR_PANEL.position.x), up.call(SPONSOR_PANEL.position.y))
	var to := Vector2(along.call(SPONSOR_PANEL.end.x), up.call(SPONSOR_PANEL.end.y))
	for side: float in [1.0, -1.0]:
		# Facing out: a board's face is +z, the sled's left -x.
		var facing := -side * PI / 2.0
		var on_box := Sponsors.board(sponsors[1 % sponsors.size()], SPONSOR_ON_BOX_M)
		on_box.position = TrackSpace.point(0.0, side * (BOX_SIZE_M.x / 2.0 + SPONSOR_OFF_M), 0.0)
		on_box.rotation.y = facing
		_box.add_child(on_box)
		var panel := Sponsors.board(sponsors[2 % sponsors.size()], to - from)
		panel.position = TrackSpace.point((from.x + to.x) / 2.0,
				side * (WIDTH_M / 2.0 + SPONSOR_OFF_M), (from.y + to.y) / 2.0)
		panel.rotation.y = facing
		add_child(panel)
		_sponsor_boards.append_array([on_box, panel])


# The sponsors' boards: the back's, then per side the weight box's and the
# rear section's.
func sponsor_boards() -> Array[MeshInstance3D]:
	return _sponsor_boards


# A part in the sled's glossy paint.
static func _painted(size: Vector3, colour: Color) -> MeshInstance3D:
	var part := Art.box(size, colour)
	part.material_override = Art.paint(colour, 0.45)
	return part


# The sled's rear behind the wheels: LENGTH_M from its hook, or just past
# a weight box starting further back [m, negative behind].
static func rear_of(d: Dictionary) -> float:
	var box_rear_m := float(d.get("box_start_ahead_of_wheels_m", 0.0)) - BOX_SIZE_M.z / 2.0
	return minf(float(d["hook_ahead_of_wheels_m"]) - LENGTH_M, box_rear_m - REAR_PAST_BOX_M)


# The pan's back edge ahead of the wheels: the middle of the sled, never
# ahead of the simulation's contact [m].
static func pan_back_of(d: Dictionary) -> float:
	return minf((float(d["hook_ahead_of_wheels_m"]) + rear_of(d)) / 2.0,
			float(d["pan_ahead_of_wheels_m"]))


func hook_position() -> Vector3:
	return _hook.global_position


# The middle of the push plate's face, where the tractor's throw stops.
func face_position() -> Vector3:
	return _pan.to_global(TrackSpace.point(_face_m, 0.0, 0.0))



# The track's soil for this pull: the colour and amount of the dust.
func set_soil(d: Dictionary) -> void:
	if _dust == null:
		return
	var moisture := float(d.get("moisture", VenueView.DEFAULT_MOISTURE))
	_dust.set_soil(VenueView.track_colours(
			float(d.get("clay_fraction", VenueView.DEFAULT_CLAY_FRACTION)), moisture), moisture)


func show_snapshot(s: Dictionary, delta: float = 0.0) -> void:
	if _dust != null:
		_dust.show_tread(0.0, float(s["sled_speed_m_s"]))
	position = TrackSpace.point(s["sled_x_m"], s["sled_y_m"], 0.0)
	rotation.y = s["sled_heading_rad"]
	_box.position = TrackSpace.point(s["box_ahead_of_wheels_m"], 0.0,
			_rail_z_m + BOX_LIFT_M + BOX_SIZE_M.y / 2.0)
	_wheel_angle -= float(s["sled_speed_m_s"]) / _wheel_height_m * delta
	for spin in _wheel_spin:
		spin.rotation.x = wrapf(_wheel_angle, -PI, PI)
	_show_pushdown(s["pushdown"])
	_show_pan_back(float(s.get("pan_back_up", 0.0)))
	transport = move_toward(transport, transport_wanted(s), TRANSPORT_RATE_PER_S * delta)
	_show_transport()
	# Down on the track the transport wheels roll with the sled; lifted
	# clear, they stand still.
	if transport >= 1.0:
		_transport_angle -= float(s["sled_speed_m_s"]) / TRANSPORT_RADIUS_M * delta
		for spin in _transport_spin:
			spin.rotation.x = wrapf(_transport_angle, -PI, PI)
	_swing_flaps(float(s["sled_speed_m_s"]), delta)
	_show_berm(s)
	_show_lamp(lamp_colour(s, lamp_tension_n))


# The folding fenders' swing: a change of the sled's speed throws them
# (they lag behind as the sled jerks forward), the spring brings them
# back; a slight shake while the sled moves.
func _swing_flaps(speed_m_s: float, frame_s: float) -> void:
	if frame_s <= 0.0:
		return
	# A long frame (loading, the app resumed) is taken as a short one: the
	# explicit step is stable only below 2 / FLAP_OMEGA_RAD_S.
	var delta := minf(frame_s, FLAP_LONGEST_STEP_S)
	var accel_m_s2 := (speed_m_s - _last_speed_m_s) / delta
	_last_speed_m_s = speed_m_s
	_travel_m += speed_m_s * delta
	var spring := -FLAP_OMEGA_RAD_S * FLAP_OMEGA_RAD_S * _flap_rad \
			- 2.0 * FLAP_DAMPING * FLAP_OMEGA_RAD_S * _flap_rate_rad_s
	# The sled pulled forward, they lag: swung back off their angle.
	var kick := -FLAP_KICK_RAD_PER_M_S * FLAP_OMEGA_RAD_S * accel_m_s2
	_flap_rate_rad_s += (spring + kick) * delta
	_flap_rad += _flap_rate_rad_s * delta
	if absf(_flap_rad) > FLAP_MOST_RAD:
		# Against its stop: it stays there until the spring pulls it back.
		_flap_rad = clampf(_flap_rad, -FLAP_MOST_RAD, FLAP_MOST_RAD)
		_flap_rate_rad_s = 0.0
	_show_flaps()


func _show_flaps() -> void:
	var shake := FLAP_SHAKE_RAD_PER_M_S * minf(absf(_last_speed_m_s), 2.0) \
			* sin(TAU * FLAP_SHAKES_PER_M * _travel_m)
	for pivot in _flaps:
		var side := float(pivot.get_meta("side"))
		# Angled forward (-z is ahead) about the hinge: the angle and its
		# swing, mirrored side to side.
		pivot.rotation.y = -side * clampf(FOLDING_FENDER_ANGLE_RAD + _flap_rad + shake,
				FOLDING_FENDER_ANGLE_RAD - FLAP_MOST_RAD, FOLDING_FENDER_ANGLE_RAD + FLAP_MOST_RAD)


# The folding fenders' angle forward from straight out [rad].
func flap_angle() -> float:
	return 0.0 if _flaps.is_empty() \
			else -float(_flaps[0].get_meta("side")) * _flaps[0].rotation.y


# The lamp: green once the chain pulls on the hook with at least
# `tension_n` while the slack is taken up, and from then on through waiting
# for the flag and the pull, however the chain eases; red once the pull is
# over until the sled drives back, off otherwise.
static func lamp_colour(s: Dictionary, tension_n: float) -> Color:
	match s.get("stage", "pulling"):
		"taking_up_slack":
			if float(s.get("chain_tension_n", 0.0)) >= tension_n:
				return LAMP_GREEN
		"waiting_for_the_flag", "pulling":
			return LAMP_GREEN
		"releasing", "to_the_parking", "clearing_the_sled", "picked_up", "towed_back", "parked":
			if float(s.get("sled_speed_m_s", 0.0)) >= 0.0 and not bool(s.get("sled_back", false)):
				return LAMP_RED
	return LAMP_DARK


func lamp_shown() -> Color:
	return _lamp_material.albedo_color


func _show_lamp(colour: Color) -> void:
	_lamp_material.albedo_color = colour
	_lamp_material.emission = colour
	_lamp_material.emission_energy_multiplier = 0.0 if colour == LAMP_DARK else 2.0


# The berm as a low mound across the pan, half a cylinder flattened to
# BERM_FLATNESS of its depth, holding the simulation's volume: where the
# simulation has it, so it stays behind when the sled drives back.
func _show_berm(s: Dictionary) -> void:
	var volume_m3: float = s["berm_m3"]
	var depth_m := sqrt(2.0 * maxf(volume_m3, 0.0) / (PI * BERM_FLATNESS * BERM_WIDTH_M))
	_berm.visible = depth_m > 0.01
	# Turned a quarter about z, the mesh's own x is up and its y across.
	var lying := Basis(Vector3.UP, float(s["berm_heading_rad"])) * Basis(Vector3.BACK, PI / 2.0)
	_berm.transform = Transform3D(
			lying * Basis.from_scale(Vector3(BERM_FLATNESS * depth_m, 1.0, depth_m)),
			TrackSpace.point(s["berm_x_m"], s["berm_y_m"], 0.0))


# The pan's back up by `up` (0 down to 1 held) of PAN_BACK_LIFT_M, turned
# about its front edge.
func _show_pan_back(up: float) -> void:
	_pan_hinge.rotation.x = -asin(up * PAN_BACK_LIFT_M / _pan_length_m)


func pan_back_lift_m() -> float:
	return -sin(_pan_hinge.rotation.x) * _pan_length_m


func _show_pushdown(share: float) -> void:
	_wheels.position = TrackSpace.point(0.0, 0.0, share * WHEEL_LIFT_M)
