# The player's settings, kept on the device between launches: the control
# layout (easy or pro) and how they steer (the on-screen slider, or tilting
# the phone), whether the HUD says what to do next in a turn, whether the
# engine is heard, which haptics the phone gives (by Haptics.KEYS), and
# whether the HUD shows the debug line (the wheels' speed and slip, for
# testing) and the frame rate, the cap on the frame rate, the camera picked
# on the pull, and the language.
# A missing or unreadable file gives the defaults: easy, with the slider,
# guided, with sound and every haptic, no debug line and no frame rate
# shown, at most 60 frames a second, the far camera, in the device's language.
class_name GameSettings
extends RefCounted

const SECTION := "controls"
const HUD_SECTION := "hud"
const SOUND_SECTION := "sound"
const HAPTICS_SECTION := "haptics"
const GRAPHICS_SECTION := "graphics"
const LANGUAGE_SECTION := "language"
const CAMERA_SECTION := "camera"
# The share of full boost the brakes may be set to let go at.

var pro := false
var tilt := false
var guidance := true
var sound := true
var debug := false
var fps := false
# Texts.AUTO or one of Texts.LANGUAGES.
var language := Texts.AUTO
# The graphics level (Graphics.Level): by default high on a computer, low
# on a phone, where the frame time is tight.
var graphics := Graphics.default_level()
# At most this many frames a second, one of Graphics.FRAME_RATES.
var frame_rate := Graphics.DEFAULT_FRAME_RATE
# The camera last picked on the pull.
var view := CameraRig.View.CHASE
# Haptics.KEYS's names: on or off; a name missing is on.
var haptics := {}


# The settings in the file at `path`, or the defaults.
static func read(path: String) -> GameSettings:
	var settings := GameSettings.new()
	var file := ConfigFile.new()
	if file.load(path) == OK:
		settings.pro = bool(file.get_value(SECTION, "pro", false))
		settings.tilt = bool(file.get_value(SECTION, "tilt", false))
		settings.guidance = bool(file.get_value(HUD_SECTION, "guidance", true))
		settings.sound = bool(file.get_value(SOUND_SECTION, "on", true))
		settings.debug = bool(file.get_value(HUD_SECTION, "debug", false))
		settings.fps = bool(file.get_value(HUD_SECTION, "fps", false))
		settings.language = String(file.get_value(LANGUAGE_SECTION, "choice", settings.language))
		if file.has_section_key(GRAPHICS_SECTION, "level"):
			settings.graphics = Graphics.from_name(
					String(file.get_value(GRAPHICS_SECTION, "level")), settings.graphics)
		elif file.has_section_key(GRAPHICS_SECTION, "high"):
			# Kept before there were three levels: high or low.
			settings.graphics = Graphics.Level.HIGH \
					if bool(file.get_value(GRAPHICS_SECTION, "high")) else Graphics.Level.LOW
		settings.frame_rate = Graphics.frame_rate_from(int(file.get_value(GRAPHICS_SECTION,
				"frame_rate", settings.frame_rate)))
		settings.view = CameraRig.view_from_name(
				String(file.get_value(CAMERA_SECTION, "view", "")))
		if file.has_section(HAPTICS_SECTION):
			for key in file.get_section_keys(HAPTICS_SECTION):
				settings.haptics[key] = bool(file.get_value(HAPTICS_SECTION, key, true))
	return settings


# Writes the settings to `path`; an error leaves them for this launch only.
func write(path: String) -> Error:
	var file := ConfigFile.new()
	file.set_value(SECTION, "pro", pro)
	file.set_value(SECTION, "tilt", tilt)
	file.set_value(HUD_SECTION, "guidance", guidance)
	file.set_value(SOUND_SECTION, "on", sound)
	file.set_value(HUD_SECTION, "debug", debug)
	file.set_value(HUD_SECTION, "fps", fps)
	file.set_value(GRAPHICS_SECTION, "level", Graphics.NAMES[graphics])
	file.set_value(GRAPHICS_SECTION, "frame_rate", frame_rate)
	file.set_value(LANGUAGE_SECTION, "choice", language)
	file.set_value(CAMERA_SECTION, "view", CameraRig.view_name(view))
	for key: String in haptics:
		file.set_value(HAPTICS_SECTION, key, bool(haptics[key]))
	var error := file.save(path)
	if error == OK:
		BrowserCopy.keep(path)
	return error
