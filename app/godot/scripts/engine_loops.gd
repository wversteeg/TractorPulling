# An engine's sound from loops made ahead (tools/sounds: the Super Stock's
# cut from a recording, the Pro Stock's from a model of the engine): the
# throttle shut, open, and open pulling at full power, each at several engine
# speeds, and a turbo's whistle.
#
# Every engine loop holds the same cycles of the engine, firing for firing,
# in the same time and at the same rate. They all play all the time as one
# stream (AudioStreamSynchronized), at one pitch, the engine's speed: so all
# are always at the same crank angle, and the loops blended between (the two
# nearest speeds of each state) add up instead of beating against each other.
# The louder or quieter of them follow the throttle and the engine's power,
# and with the throttle open so does the whole: in a pull the throttle stays
# open and the boost up, so the power is what tells a hard spot in the track
# from an easy one. Each turbo stage whistles on its own, its pitch with its
# wheel's speed: up with its stage's boost, and slowly down again on its own
# once the throttle shuts.
#
# Never AudioServer.lock() to set several players at once: Android's driver
# does not wait for it, but plays a whole buffer of silence (some 22 ms).
#
# The mixing is the engine's own work, so this costs a frame almost nothing.
# The web plays only plain samples, no streams made of others: there each
# loop has a player of its own, all set in the same frame (`apart`).
class_name EngineLoops
extends Node

const FOLDER := "res://assets/sounds/"
# The loops' states: the throttle shut, open, and open at full power.
const SHUT := "shut"
const OPEN := "open"
const BOOST := "boost"
# The engines there are loops of, by their folder:
# - speeds_rpm: the engine speeds each state's loops were made at [rpm]
#   (its script's states);
# - stage_hz: each turbo stage's whistle at full speed [Hz], the biggest
#   turbo first, and stage_level, its level: the Pro Stock's after a video
#   of one revved at the line (1.75 kHz rising to 4.3 kHz, the boost still
#   building); none for the Super Stock, whose loops have the recording's;
# - wheel_low_share: a wheel's speed unboosted, a share of the full, and
#   wheel_heard_share, below which it is not heard.
const SUPER_STOCK := "super_stock"
const PRO_STOCK := "pro_stock"
const ENGINES := {
	SUPER_STOCK: {
		"speeds_rpm": {
			SHUT: [1500, 2400, 3840, 6000],
			OPEN: [1500, 3000, 6000],
			BOOST: [1920, 3000, 4000, 6000],
		},
		"stage_hz": [],
		"stage_level": [],
		"wheel_low_share": 0.0,
		"wheel_heard_share": 0.0,
	},
	PRO_STOCK: {
		"speeds_rpm": {
			SHUT: [1350, 2300, 3600, 5400],
			OPEN: [1350, 2700, 5400],
			BOOST: [2000, 3000, 4000, 5400],
		},
		"stage_hz": [4600.0],
		"stage_level": [1.0],
		"wheel_low_share": 0.34,
		"wheel_heard_share": 0.25,
	},
}
# The engine speed the loops play at when their pitch is 1 [rpm], and the
# pitches they may have: a stopping engine turns ever slower.
const REFERENCE_RPM := 3000.0
const PITCH_LOW := 0.1
const PITCH_HIGH := 2.5
# The engine's load, 0 to 1, is its power between these shares of the most
# it makes (a little over it for a moment, as its boost and speed swing); and
# with the throttle open and no load it is as loud as this share. Shut, its
# loops play at SHUT_LEVEL: low enough that revving up unloaded is louder.
const LOAD_FROM_POWER := 0.25
const LOAD_FULL_POWER := 1.05
const UNLOADED_LEVEL := 0.4
const SHUT_LEVEL := 0.7
# Two loops blended have the same firings but not the same hiss: weights
# between adding up to 1 (right for the firings) and their squares doing so
# (right for the hiss).
const BLEND_POWER := 0.85
# The whistle's loop whistles at this pitch [Hz], and grows with the
# wheel's speed by this power.
const WHISTLE_HZ := 1000.0
const WHISTLE_POWER := 1.7
# A wheel spins down by itself, and everything else follows the engine
# (time constants) [s].
const SPIN_DOWN_S := 2.2
const FOLLOW_S := 0.04
# Quieter than this it is silent, and the players stop.
const SILENT := 1e-3

# The engine these are the loops of (ENGINES).
var engine_name: String
# Whether each loop has a player of its own: only for the web's samples; the
# mixer elsewhere may start them a buffer apart, off their shared crank angle.
var apart: bool
# The loops, state by state in the engine's speeds' order, how loud each is
# now, and the index of each state's first.
var _loops: Array[AudioStream] = []
var _levels := PackedFloat64Array()
var _first := {}
# The loops as one stream (null when apart), the players of it or of each
# loop, and one for each stage's whistle.
var _together: AudioStreamSynchronized = null
var _engine: Array[AudioStreamPlayer] = []
var _speeds_rpm: Dictionary
var _stage_hz: Array
var _stage_level: Array
var _wheel_low_share: float
var _wheel_heard_share: float
var _whistles: Array[AudioStreamPlayer] = []
var _playing := false
var _target := {}
var _rpm := 0.0
var _throttle := 0.0
var _load := 0.0
var _wheels := PackedFloat64Array()
# The most power the engine makes [W], as the run's dimensions have it.
var max_power_w := 0.0
# How loud the whole is, 0 (the engine stopped, or the sound off) to 1.
var _volume := 0.0


func _init(engine := SUPER_STOCK, loops_apart := OS.has_feature("web")) -> void:
	engine_name = engine
	apart = loops_apart
	var made: Dictionary = ENGINES[engine]
	_speeds_rpm = made["speeds_rpm"]
	_stage_hz = made["stage_hz"]
	_stage_level = made["stage_level"]
	_wheel_low_share = made["wheel_low_share"]
	_wheel_heard_share = made["wheel_heard_share"]
	for state: String in _speeds_rpm:
		_first[state] = _loops.size()
		for rpm: int in _speeds_rpm[state]:
			_loops.append(_loop("%s_%d" % [state, rpm]))
	_levels.resize(_loops.size())
	if apart:
		for loop in _loops:
			_engine.append(_player(loop))
	else:
		assert(_loops.size() <= AudioStreamSynchronized.MAX_STREAMS)
		_together = AudioStreamSynchronized.new()
		_together.stream_count = _loops.size()
		for i in _loops.size():
			_together.set_sync_stream(i, _loops[i])
			_together.set_sync_stream_volume(i, _db(0.0))
		_engine.append(_player(_together))
	for i in _stage_hz.size():
		_whistles.append(_player(_loop("whistle")))
	_wheels.resize(_stage_hz.size())
	_wheels.fill(_wheel_low_share)


func _loop(loop: String) -> AudioStream:
	return load(FOLDER + engine_name + "/" + loop + ".wav")


func _player(stream: AudioStream) -> AudioStreamPlayer:
	var player := AudioStreamPlayer.new()
	player.stream = stream
	player.volume_db = _db(0.0)
	add_child(player)
	return player


# The engine as the snapshot has it (empty: silent), followed over the next
# frames.
func show_snapshot(s: Dictionary) -> void:
	_target = s


# Moves the sound on by `delta` [s] and sets the players to it.
func advance(delta: float) -> void:
	var follow := 1.0 - exp(-delta / FOLLOW_S)
	var running: bool = _target.get("engine_running", false)
	_volume += ((1.0 if running else 0.0) - _volume) * follow
	if running:
		_rpm += (float(_target.get("engine_omega_rad_s", 0.0)) * 60.0 / TAU - _rpm) * follow
		_throttle += (float(_target.get("throttle", 0.0)) - _throttle) * follow
		_load += (load_of(float(_target.get("engine_power_w", 0.0)), max_power_w) - _load) * follow
	var stages: PackedFloat64Array = _target.get("stage_boost",
			PackedFloat64Array([_target.get("boost", 0.0)]))
	var spin_down := 1.0 - exp(-delta / SPIN_DOWN_S)
	for i in _wheels.size():
		var boost := stages[i] if running and i < stages.size() else 0.0
		var speed := lerpf(_wheel_low_share, 1.0, sqrt(clampf(boost, 0.0, 1.0)))
		_wheels[i] += (speed - _wheels[i]) * (follow if speed > _wheels[i] else spin_down)
	if not making():
		_stop()
		return
	_set_players()


func _set_players() -> void:
	var pitch := clampf(_rpm / REFERENCE_RPM, PITCH_LOW, PITCH_HIGH)
	var weights := state_weights(_throttle, _load)
	var loudness := _volume * load_level(_throttle, _load)
	for state: String in _speeds_rpm:
		var levels := speed_weights(_speeds_rpm[state], _rpm)
		for i in levels.size():
			_levels[int(_first[state]) + i] = float(weights[state]) * levels[i]
	for player in _engine:
		player.pitch_scale = pitch
	for i in _loops.size():
		if apart:
			_engine[i].volume_db = _db(loudness * _levels[i])
		else:
			_together.set_sync_stream_volume(i, _db(_levels[i]))
	if not apart:
		_engine[0].volume_db = _db(loudness)
	for i in _whistles.size():
		_whistles[i].pitch_scale = _stage_hz[i] * _wheels[i] / WHISTLE_HZ
		_whistles[i].volume_db = _db(_volume * _stage_level[i] * whistle_level(_wheels[i]))
	if not _playing:
		_playing = true
		for player in players():
			player.play()


func _stop() -> void:
	if _playing:
		_playing = false
		for player in players():
			player.stop()


# A level as decibels, never quite silent: no infinities for the web's mixer.
static func _db(level: float) -> float:
	return linear_to_db(maxf(level, 1e-5))


# How hard an engine making `power_w` of its most works, 0 to 1.
static func load_of(power_w: float, most_w: float) -> float:
	if most_w <= 0.0:
		return 0.0
	return clampf((power_w / most_w - LOAD_FROM_POWER) / (LOAD_FULL_POWER - LOAD_FROM_POWER),
			0.0, 1.0)


# How loud the loops play, 0 to 1: by the load, the more so the wider the
# throttle is open; idling, a load says nothing.
static func load_level(throttle: float, load_share: float) -> float:
	return lerpf(SHUT_LEVEL, lerpf(UNLOADED_LEVEL, 1.0, load_share), clampf(throttle, 0.0, 1.0))


# How much of each state's loops is heard: the throttle blends from shut to
# open, the load from open to full power.
static func state_weights(throttle: float, load_share: float) -> Dictionary:
	var open := clampf(throttle, 0.0, 1.0)
	return {
		SHUT: pow(1.0 - open, BLEND_POWER),
		OPEN: pow(open * (1.0 - load_share), BLEND_POWER),
		BOOST: pow(open * load_share, BLEND_POWER),
	}


# How much of the loops made at `speeds_rpm` (rising) is heard at `rpm`: the
# nearest on either side, by how near; past the ends the last alone.
static func speed_weights(speeds_rpm: Array, rpm: float) -> PackedFloat64Array:
	var weights := PackedFloat64Array()
	weights.resize(speeds_rpm.size())
	var above := 0
	while above < speeds_rpm.size() and float(speeds_rpm[above]) < rpm:
		above += 1
	if above == 0 or above == speeds_rpm.size():
		weights[mini(above, speeds_rpm.size() - 1)] = 1.0
		return weights
	# By the ratio of the speeds, as the ear hears pitch.
	var share := log(rpm / float(speeds_rpm[above - 1])) \
			/ log(float(speeds_rpm[above]) / float(speeds_rpm[above - 1]))
	weights[above - 1] = pow(1.0 - share, BLEND_POWER)
	weights[above] = pow(share, BLEND_POWER)
	return weights


# How loud a stage whistles with its wheel at `speed` (a share of its full).
func whistle_level(speed: float) -> float:
	return pow(clampf((speed - _wheel_heard_share) / (1.0 - _wheel_heard_share), 0.0, 1.0),
			WHISTLE_POWER)


# Whether anything is heard, or is about to be.
func making() -> bool:
	return bool(_target.get("engine_running", false)) or _volume > SILENT


# Every player: the engine's, then the whistles'.
func players() -> Array[AudioStreamPlayer]:
	return _engine + _whistles


# The engine's loops, for tests.
func loops() -> Array[AudioStream]:
	return _loops


# How many turbo stages whistle.
func stage_count() -> int:
	return _whistles.size()


# A stage's wheel speed, a share of its full speed, for tests.
func wheel_speed(stage: int) -> float:
	return _wheels[stage]


# How loud the loops of `state` are together now, for tests.
func state_level(state: String) -> float:
	var level := 0.0
	var speeds: Array = _speeds_rpm[state]
	for i in speeds.size():
		level += _levels[int(_first[state]) + i]
	return _volume * level
