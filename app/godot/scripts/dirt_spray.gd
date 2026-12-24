# What a spinning rear tire throws: clods flung back and up off its lugs
# (the rooster tail), a dense spray of fine dirt with them, and the dust
# they raise, which hangs and drifts behind. The clods leave the tread at
# the speed it slips over the ground, so a tire spinning hard throws them
# high and far, one gripping hardly at all. The track's soil colours them;
# a damp track raises little dust and a wet one none. The sled uses the
# dust alone (dust_only): its pan and knives raise it as it slides.
# Particles in the world, so they stay where thrown as the tractor drives
# on; their counts follow the graphics level (Graphics.particles). With the
# sled behind (set_room_m), the sled's push plate and folding fenders catch
# what the tires throw: the throw then moves with the tractor, the clods
# land short of the plate and the dust rises out of the gap, none of it
# left hanging for the sled to drive through.
class_name DirtSpray
extends Node3D

# Clods: how many over their lifetime, their life and size [s, m].
const CLODS := 50
const CLOD_LIFETIME_S := 1.4
const CLOD_SIZE_M := 0.06
# The fine spray: soft puffs, slower (fine dirt loses its speed in the air
# at once), gone sooner; its speed a share of the clods'. Few and large:
# alpha-blended, they cost the most to draw, so none at the low graphics
# level.
const SPRAY := 40
const SPRAY_LIFETIME_S := 0.8
const SPRAY_SPEED := 0.55
const SPRAY_SIZE_M := 0.45
# Thrown back and up at this angle above the track [rad], within a cone.
const THROW_ANGLE_RAD := 0.95
const THROW_SPREAD_DEG := 14.0
# The tread's slip speed [m/s] from which it throws dirt, and at which
# the throw is fullest; clods leave at the slip speed times THROW_SPEED,
# no faster than THROW_FASTEST_M_S.
const THROW_FROM_M_S := 0.4
const THROW_FULL_M_S := 6.0
const THROW_SPEED := 1.0
const THROW_FASTEST_M_S := 11.0
# Dust: how many puffs, their life, and how large they grow [s, m].
const DUST := 20
const DUST_LIFETIME_S := 3.5
const DUST_SIZE_M := 1.4
const DUST_GROWS := 2.6
const DUST_FASTEST_M_S := 1.4
# Dust rises from this ground speed either way (backing up too), or any
# slip [m/s]; the track raises none from this moisture on, the most when
# bone dry.
const DUST_FROM_SPEED_M_S := 0.3
const DUST_GONE_MOISTURE := 0.4
const DUST_MOST_ALPHA := 0.55
const SPRAY_MOST_ALPHA := 0.6
# Dry dust is paler than the track it rises from.
const DUST_LIGHTER := 0.4
# The clods darker than the track's dark shade: damp, from below.
const CLOD_DARKER := 0.2
# The dust drifts with a light breeze, across the track: an acceleration
# standing in for the air's drag towards the wind [m/s²].
const BREEZE := Vector3(0.12, 0.1, 0.0)
# In front of the sled: the dust rises mostly straight up out of the gap,
# drifting back this fast at most, and lives no longer than it takes to
# reach the plate, nor shorter than DUST_SHORTEST_S [m/s, s].
const GAP_DUST_DIRECTION := Vector3(0.0, 1.0, 0.25)
# Otherwise back (+z) and up.
const DUST_DIRECTION := Vector3(0.0, 0.5, 1.0)
const GAP_DUST_BACK_M_S := 0.8
const DUST_SHORTEST_S := 0.6
# The clods leave the tread a little above and behind where they are
# reckoned from: kept this much short of the plate [m].
const ROOM_MARGIN_M := 0.3
const GRAVITY_M_S2 := 9.81

var dust_only := false
# Each made only if thrown, as a child: a node never added would leak.
var _clods: CPUParticles3D
var _spray: CPUParticles3D
var _dust := CPUParticles3D.new()
var _dust_share := 1.0
# How far behind the tires the sled's plate is, or INF with no sled [m].
var _room_m := INF


func _init(only_dust: bool = false) -> void:
	dust_only = only_dust
	if not dust_only:
		_clods = CPUParticles3D.new()
		_set_up_throw(_clods, Graphics.particles(CLODS), CLOD_LIFETIME_S)
		_clods.mesh = _clod_mesh()
		_clods.scale_amount_min = 0.4
		_clods.scale_amount_max = 1.6
		_clods.angle_max = 360.0
		add_child(_clods)
	if not dust_only and Graphics.level >= Graphics.Level.MEDIUM:
		_spray = CPUParticles3D.new()
		_set_up_throw(_spray, Graphics.particles(SPRAY), SPRAY_LIFETIME_S)
		_spray.mesh = Art.puff_mesh(SPRAY_SIZE_M)
		_spray.spread = THROW_SPREAD_DEG * 1.6
		_spray.scale_amount_curve = _growing(0.4, 1.6)
		add_child(_spray)
	_dust.amount = Graphics.particles(DUST)
	_dust.lifetime = DUST_LIFETIME_S
	_dust.emitting = false
	_dust.local_coords = false
	_dust.direction = DUST_DIRECTION
	_dust.spread = 45.0
	_dust.initial_velocity_min = 0.4
	_dust.initial_velocity_max = DUST_FASTEST_M_S
	_dust.gravity = BREEZE
	_dust.damping_min = 0.5
	_dust.damping_max = 1.0
	_dust.angle_max = 360.0
	_dust.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	_dust.emission_box_extents = Vector3(0.3, 0.05, 0.2)
	_dust.scale_amount_curve = _growing(0.5, DUST_GROWS)
	_dust.mesh = Art.puff_mesh(DUST_SIZE_M)
	add_child(_dust)


# The dust rises across `width_m` (the sled's pan) [m].
func set_width(width_m: float) -> void:
	_dust.emission_box_extents.x = width_m / 2.0


# The track's shades (VenueView.track_colours) and its moisture.
func set_soil(shades: Array[Color], moisture: float) -> void:
	_dust_share = clampf(1.0 - moisture / DUST_GONE_MOISTURE, 0.0, 1.0)
	_dust.color_ramp = _fading(shades[1].lightened(DUST_LIGHTER), DUST_MOST_ALPHA * _dust_share)
	if not dust_only:
		_clods.color = shades[0].darkened(CLOD_DARKER)
		if _spray != null:
			_spray.color_ramp = _fading(shades[0], SPRAY_MOST_ALPHA)


# This frame: the tread's speed over the ground, less the ground's
# (`slip_speed_m_s`, 0 for the sled), and the ground speed [m/s].
func show_tread(slip_speed_m_s: float, ground_speed_m_s: float) -> void:
	var throw := clampf((slip_speed_m_s - THROW_FROM_M_S) / (THROW_FULL_M_S - THROW_FROM_M_S),
			0.0, 1.0)
	if not dust_only:
		var speed := minf(minf(slip_speed_m_s * THROW_SPEED, THROW_FASTEST_M_S),
				fastest_short_of_m_s(_room_m))
		_clods.emitting = throw > 0.0
		_clods.initial_velocity_min = 0.6 * speed
		_clods.initial_velocity_max = speed
		if _spray != null:
			_spray.emitting = throw > 0.0
			_spray.initial_velocity_min = 0.5 * SPRAY_SPEED * speed
			_spray.initial_velocity_max = SPRAY_SPEED * speed
	_dust.emitting = _dust_share > 0.0 \
			and (absf(ground_speed_m_s) > DUST_FROM_SPEED_M_S or throw > 0.0)
	# A spinning tire flings its dust out faster (the puffs' life stays).
	_dust.initial_velocity_max = DUST_FASTEST_M_S * (1.0 + throw)


# The sled's plate `room_m` behind the tires, or INF: no sled hooked
# behind. While it is there the throw moves with the tractor, as the plate
# does, and the dust rises out of the gap; it is set up as the plate comes
# and goes (the particles in the air then start afresh, not jumping from
# the world into the tractor's space), and holds in between.
func set_room_m(room_m: float) -> void:
	if dust_only:
		return
	var behind := not is_inf(room_m)
	if behind != not is_inf(_room_m):
		for part: CPUParticles3D in [_clods, _spray, _dust]:
			if part != null:
				part.local_coords = behind
				part.restart()
		_dust.direction = GAP_DUST_DIRECTION if behind else DUST_DIRECTION
		_dust.lifetime = clampf(room_m / GAP_DUST_BACK_M_S, DUST_SHORTEST_S, DUST_LIFETIME_S) \
				if behind else DUST_LIFETIME_S
	_room_m = maxf(room_m, 0.0)


# The fastest a clod may leave the tread at THROW_ANGLE_RAD and come down
# within `room_m` behind it, over flat ground (INF: any) [m/s].
static func fastest_short_of_m_s(room_m: float) -> float:
	if is_inf(room_m):
		return INF
	return sqrt(maxf(room_m - ROOM_MARGIN_M, 0.0) * GRAVITY_M_S2 / sin(2.0 * THROW_ANGLE_RAD))


# Whether the throw moves with the tractor (a sled behind it).
func moves_with_tractor() -> bool:
	return _dust.local_coords


# How the throw looks now, for the tests: emitting, and its fastest clod.
func throwing() -> bool:
	return _clods != null and _clods.emitting


func throw_speed_m_s() -> float:
	return _clods.initial_velocity_max if _clods != null else 0.0


func clod_amount() -> int:
	return _clods.amount if _clods != null else 0


# How many fine-spray puffs it throws: none at the low graphics level.
func spray_amount() -> int:
	return _spray.amount if _spray != null else 0


func raises_dust() -> bool:
	return _dust.emitting


func _set_up_throw(part: CPUParticles3D, amount: int, lifetime_s: float) -> void:
	part.amount = amount
	part.lifetime = lifetime_s
	part.emitting = false
	part.local_coords = false
	# Back (+z) and up, at THROW_ANGLE_RAD.
	part.direction = Vector3(0.0, sin(THROW_ANGLE_RAD), cos(THROW_ANGLE_RAD))
	part.spread = THROW_SPREAD_DEG
	part.gravity = Vector3(0.0, -9.81, 0.0)
	part.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	part.emission_box_extents = Vector3(0.2, 0.05, 0.05)


static func _growing(from: float, to: float) -> Curve:
	var grow := Curve.new()
	grow.max_value = maxf(from, to)
	grow.add_point(Vector2(0.0, from))
	grow.add_point(Vector2(1.0, to))
	return grow


static func _fading(colour: Color, most_alpha: float) -> Gradient:
	var fade := Gradient.new()
	fade.set_color(0, Color(colour, 0.0))
	fade.add_point(0.12, Color(colour, most_alpha))
	fade.set_color(fade.get_point_count() - 1, Color(colour, 0.0))
	return fade


# A clod: a faceted lump, coloured by the particles.
static func _clod_mesh() -> SphereMesh:
	var mesh := SphereMesh.new()
	mesh.radius = CLOD_SIZE_M / 2.0
	mesh.height = CLOD_SIZE_M * 0.7
	mesh.radial_segments = 5
	mesh.rings = 2
	var m := StandardMaterial3D.new()
	m.vertex_color_use_as_albedo = true
	m.roughness = 1.0
	mesh.material = m
	return mesh
