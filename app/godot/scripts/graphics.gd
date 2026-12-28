# The graphics quality the player picks in the settings (low, medium or
# high) and what each level draws. Low is for a slow phone: no shadows,
# no edge smoothing, the 3D scene drawn at three quarters of the screen's
# resolution, coarser models sooner, half the particles and round tires.
# Low is a phone's default until medium is measured on one (docs/
# future_improvements.md). Medium: shadows near the camera, 2x edge
# smoothing, every particle, the tires squashed on the ground and the sky's
# clouds. High, a computer's default: further shadows, 4x edge smoothing,
# finer clouds, the venue reflected in the paint and chrome, and the
# materials' finish (the paint's clear coat, the steel's grain:
# Art.set_high_quality). Low draws the sky without its clouds. All of it
# follows a change at once but the particles, which follow at the
# tractor's next build.
class_name Graphics
extends RefCounted

enum Level { LOW, MEDIUM, HIGH }

# As the settings file keeps them.
const NAMES: Array[String] = ["low", "medium", "high"]
const MSAA: Array[Viewport.MSAA] = [Viewport.MSAA_DISABLED, Viewport.MSAA_2X, Viewport.MSAA_4X]
# The 3D scene drawn at this share of the screen's resolution, scaled up.
const RENDER_SCALE: Array[float] = [0.75, 1.0, 1.0]
# The sun's shadows, as far from the camera as the tractor and the sled
# need [m]; none at 0.
const SHADOW_DISTANCE_M: Array[float] = [0.0, 40.0, 60.0]
# The sun's shadow map in this many slices by distance: each part in more
# than one of them is drawn once for each.
const SHADOW_SPLITS: Array[DirectionalLight3D.ShadowMode] = [
	DirectionalLight3D.SHADOW_ORTHOGONAL, DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS,
	DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS]
# Models switch to their coarser versions once their detail would be this
# small on screen (Viewport.mesh_lod_threshold) [px].
const LOD_THRESHOLD_PX: Array[float] = [4.0, 1.0, 1.0]
# Particles (dust, dirt, smoke, flames): this share of their full count.
const PARTICLE_SHARE: Array[float] = [0.5, 1.0, 1.0]
# The sky's clouds drawn with this many octaves of detail; none, only the
# sky's gradient greyed by the weather, at 0 (shaders/sky.gdshader).
const SKY_OCTAVES: Array[int] = [0, 4, 5]

# How often the big screen at the track's end draws its live picture anew
# (TrackEnd) [Hz].
const SCREEN_RATE_HZ: Array[float] = [6.0, 12.0, 12.0]

# The frame rates the player may cap the game at [frames/s]. Without a cap
# it draws as many as the screen shows, 120 a second on many phones, which
# runs them hot; at 60 it looks as smooth on most and costs half.
const FRAME_RATES: Array[int] = [30, 60, 120]
const DEFAULT_FRAME_RATE := 60

# The device's default until the settings are read, so a phone never draws
# a frame at a level above its own.
static var level := default_level()
# The cap on the frame rate the player chose (cap_frame_rate).
static var frame_rate := DEFAULT_FRAME_RATE


# A phone low, a computer high.
static func default_level() -> Level:
	return Level.LOW if OS.has_feature("mobile") else Level.HIGH


# The level a settings file names, or `fallback` for a name it does not know.
static func from_name(name: String, fallback: Level) -> Level:
	var index := NAMES.find(name)
	return fallback if index < 0 else index as Level


# The tires drawn squashed by their load (TractorView), or round.
static func tires_squash() -> bool:
	return level >= Level.MEDIUM


# The sky's cloud detail (VenueView.light()).
static func sky_octaves() -> int:
	return SKY_OCTAVES[level]


# The venue reflected in the paint and chrome (VenueView.set_reflections()),
# or only the sky.
static func reflections() -> bool:
	return level == Level.HIGH


# How many of `full` particles to emit; at least one.
static func particles(full: int) -> int:
	return maxi(1, roundi(full * PARTICLE_SHARE[level]))


# `rate` if it is one of FRAME_RATES, else the default: what a settings
# file holds.
static func frame_rate_from(rate: int) -> int:
	return rate if rate in FRAME_RATES else DEFAULT_FRAME_RATE


# Draws at most `rate` frames a second (one of FRAME_RATES); the screen's
# own rate caps it too. The simulation's steps do not change with it.
static func cap_frame_rate(rate: int) -> void:
	frame_rate = rate
	Engine.max_fps = rate


# Sets the level and draws the scene in `viewport`, lit by `sun`, at it.
static func apply(new_level: Level, viewport: Viewport, sun: DirectionalLight3D) -> void:
	level = new_level
	Art.set_high_quality(level == Level.HIGH)
	viewport.msaa_3d = MSAA[level]
	viewport.scaling_3d_scale = RENDER_SCALE[level]
	viewport.mesh_lod_threshold = LOD_THRESHOLD_PX[level]
	if sun != null:
		sun.shadow_enabled = SHADOW_DISTANCE_M[level] > 0.0
		sun.directional_shadow_mode = SHADOW_SPLITS[level]
		sun.directional_shadow_max_distance = maxf(SHADOW_DISTANCE_M[level], 1.0)
