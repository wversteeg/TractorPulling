# The crowd heard from the track (tools/sounds/crowd.py: ours, no
# recordings): its murmur, growing with its excitement as the sled nears
# the full-pull line, its roar over it as the line comes close, and at a
# full pull the roar at its loudest with an air horn, then applause; a
# good pull that stops short gets applause, the more the further it got.
# How loud it all is goes with the event's size: a small pull's few
# onlookers are barely heard over the engine, a big event's stands are.
#
# Loops (the murmur, the roar) and two sounds played once (the applause,
# the horn), plain samples: the web plays them too. Heard on the track only
# (show_heard()), and none of it with the sound switched off; but the cheer
# and the applause a pull has earned run on under its result.
class_name CrowdSound
extends Node

const FOLDER := "res://assets/sounds/crowd/"
# The whole crowd's level by the event's size [dB].
const SIZE_DB := {"small": -14.0, "club": -6.0, "big": -2.0}
# The murmur from calm to the most excited, and the roar from where it
# starts (a share of the excitement's range) to its loudest [dB].
const MURMUR_CALM_DB := -18.0
const MURMUR_EXCITED_DB := -8.0
const ROAR_FROM := 0.4
const ROAR_DB := -4.0
# A full pull: the roar at its loudest this long, fading over FADE_S; the
# applause after this long; the horn [s, dB].
const CHEER_S := 3.0
const FADE_S := 2.5
const APPLAUSE_AFTER_S := 1.5
const HORN_DB := -6.0
# A pull that stops short gets applause from this share of the full pull
# on, as loud as this at the line [share, dB].
const APPLAUSE_FROM := 0.5
const APPLAUSE_DB := -6.0
# Under this a player is as good as silent, and is stopped [dB].
const SILENT_DB := -60.0
# Changes in level are eased over this long, so none is a step [s].
const EASE_S := 0.4

var enabled := true
var murmur := AudioStreamPlayer.new()
var roar := AudioStreamPlayer.new()
var applause := AudioStreamPlayer.new()
var horn := AudioStreamPlayer.new()
var _size_db: float = SIZE_DB["club"]
var _excitement := 0.0
var _heard := false
# Since the full pull, while the crowd cheers; INF otherwise [s].
var _cheer_s := INF
# The pending applause's level, or SILENT_DB, and when it starts [dB, s].
var _applause_db := SILENT_DB
var _applause_in_s := INF


func _ready() -> void:
	for pair: Array in [[murmur, "murmur"], [roar, "roar"], [applause, "applause"],
			[horn, "horn"]]:
		var player: AudioStreamPlayer = pair[0]
		player.stream = load(FOLDER + str(pair[1]) + ".wav")
		player.volume_db = SILENT_DB
		add_child(player)


# The event's size ("small", "club", "big").
func configure(size: String) -> void:
	_size_db = float(SIZE_DB.get(size, SIZE_DB["club"]))


# How excited the crowd is (0 calm to 1 the sled at the line), and whether
# it is heard (on the track, not behind the menus).
func show_heard(excitement: float, heard: bool) -> void:
	_excitement = clampf(excitement, 0.0, 1.0) if heard else 0.0
	_heard = enabled and (heard or cheering())


# Still cheering or clapping for the pull that ended.
func cheering() -> bool:
	return _cheer_s < CHEER_S + FADE_S or not is_inf(_applause_in_s) or applause.playing


# The pull ended: a full pull, or how far it got as a share of the full
# pull (no applause for a disqualified pull: pass 0).
func pull_ended(full_pull: bool, share: float) -> void:
	if full_pull:
		_cheer_s = 0.0
		if _heard:
			horn.volume_db = _size_db + HORN_DB
			horn.play()
		_applause_db = _size_db + APPLAUSE_DB
		_applause_in_s = APPLAUSE_AFTER_S
	else:
		_applause_db = applause_db(share, _size_db)
		_applause_in_s = 0.0


# The roar of a full pull, and the applause that follows, start afresh
# for the next pull.
func reset() -> void:
	_cheer_s = INF
	_applause_db = SILENT_DB
	_applause_in_s = INF
	horn.stop()
	applause.stop()


# The applause for a pull that stopped at `share` of the full pull [dB].
static func applause_db(share: float, size_db: float) -> float:
	if share < APPLAUSE_FROM:
		return SILENT_DB
	return size_db + APPLAUSE_DB + linear_to_db(clampf(share, 0.0, 1.0))


# The murmur's and the roar's levels, at this excitement and since a full
# pull (INF: none) [dB].
static func levels_db(excitement: float, cheer_s: float, size_db: float) -> Vector2:
	var murmur_db := lerpf(MURMUR_CALM_DB, MURMUR_EXCITED_DB, excitement)
	var rising := clampf((excitement - ROAR_FROM) / (1.0 - ROAR_FROM), 0.0, 1.0)
	if cheer_s < CHEER_S + FADE_S:
		rising = maxf(rising, 1.0 - clampf((cheer_s - CHEER_S) / FADE_S, 0.0, 1.0))
	var roar_db := ROAR_DB + linear_to_db(rising) if rising > 0.0 else SILENT_DB
	return Vector2(size_db + murmur_db, maxf(size_db + roar_db, SILENT_DB))


func _process(delta: float) -> void:
	if not is_inf(_cheer_s):
		_cheer_s += delta
	var target := levels_db(_excitement, _cheer_s, _size_db) if _heard \
			else Vector2(SILENT_DB, SILENT_DB)
	_ease(murmur, target.x, delta)
	_ease(roar, target.y, delta)
	if not is_inf(_applause_in_s):
		_applause_in_s -= delta
		if _applause_in_s <= 0.0:
			_applause_in_s = INF
			if _heard and _applause_db > SILENT_DB:
				applause.volume_db = _applause_db
				applause.play()
	if not _heard:
		for player: AudioStreamPlayer in [applause, horn]:
			player.stop()


# Towards `target_db`, smoothly in the ear's terms (amplitude), stopping
# the player once silent and starting it once it should be heard.
func _ease(player: AudioStreamPlayer, target_db: float, delta: float) -> void:
	var now := db_to_linear(player.volume_db)
	var to := db_to_linear(target_db)
	now = move_toward(now, to, maxf(absf(to - now), 0.05) * delta / EASE_S)
	player.volume_db = maxf(linear_to_db(now), SILENT_DB) if now > 0.0 else SILENT_DB
	var audible := player.volume_db > SILENT_DB
	if audible and not player.playing:
		player.play()
	elif not audible and player.playing:
		player.stop()


# For the tests: what is heard now.
func heard_levels_db() -> Vector2:
	return Vector2(murmur.volume_db if murmur.playing else SILENT_DB,
			roar.volume_db if roar.playing else SILENT_DB)


func applause_pending_db() -> float:
	return _applause_db if not is_inf(_applause_in_s) or applause.playing else SILENT_DB
