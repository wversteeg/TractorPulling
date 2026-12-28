# After a pull: how far the sled went and how the pull ended. After a pull
# at the event, the sled operator's verdict and "Continue" back to the
# event; after a practice pull, "Again" or "Menu". "Replay" plays the pull
# again from beside the track (PullReplay), where one was recorded; "Log"
# shows the pull's data log (LogScreen), where the tractor has a logger;
# without one, a floppy disk saves the pull for diagnosis (RunSave). At an
# event "Standings" shows the event so far with this pull in it. While the
# pickup tows the tractor back the panel stands at the left, the way back
# in view beside it.
class_name ResultScreen
extends MenuPanel

signal again_requested
signal menu_requested
signal continue_requested
signal replay_requested
signal log_requested
signal standings_requested
signal save_requested
signal report_requested

const LINE_SIZE := 28
const DISTANCE_SIZE := 64
const KMH_PER_M_S := 3.6
# How each ending reads; the run names them (TractorPullRun.get_result()).
# A run at an event goes on past the line until the sled stops, so a full
# pull there is judged by the distance.
const ENDINGS := {
	"full_pull": "Full pull!",
	"stalled": "The engine stalled",
	"spun_out": "The wheels spun out",
	"stopped": "The sled stopped",
	"timed_out": "Time is up",
	"out_of_bounds": "Out of bounds: a tire touched the chalk line",
	"engine_broke": "The engine broke: rolled out",
}
# The endings that put a pull out: no distance counts (0 m).
const PUT_OUT := ["out_of_bounds", "engine_broke"]
const RESULT_SIZE := Vector2(960.0, 600.0)
# While towed back: narrower, the buttons in two rows.
const TOWED_SIZE := Vector2(600.0, 640.0)
const ENGINE_BAR_SIZE := Vector2(260.0, 18.0)
const ENGINE_SIZE := 22
const SAVE_SIZE := Vector2(90.0, 90.0)
const SAVE_ICON_FONT_SIZE := 56
const SAVED_SIZE := 18
const ENDING_SIZE := 36
# While towed back: the narrow panel's lines are smaller.
const TOWED_ENDING_SIZE := 26
const TOWED_VERDICT_SIZE := 22
const ENDING_COLOUR := GarageArt.RED
const FULL_PULL_COLOUR := GarageArt.GREEN

var again_button: TouchButton
var menu_button: TouchButton
var continue_button: TouchButton
var replay_button: TouchButton
var log_button: TouchButton
var standings_button: TouchButton
# A floppy disk: the pull saved for diagnosis (RunSave), where the tractor
# has no data logger (with one, the log screen saves it).
var save_button: TouchButton
# An envelope beside it: a problem with the pull reported, the file with it.
var report_button: TouchButton
var _pull: Label
var _distance: Label
var _ending: Label
var _speed: Label
var _verdict: Label
var _saved: Label
# The engine at an event, where it wears: its health after the pull (the
# bar, before it pale), and what broke, if anything.
var engine_row := HBoxContainer.new()
var engine_bar := WearBar.new()
var engine_words: Label


func _init() -> void:
	panel_size = RESULT_SIZE


func _ready() -> void:
	super()
	_distance = add_title("", DISTANCE_SIZE)
	_pull = eyebrow_label
	_pull.visible = true
	_ending = add_line(ENDING_SIZE)
	_speed = add_line(LINE_SIZE - 4, GarageArt.DIM)
	_verdict = add_line(LINE_SIZE)
	engine_row.alignment = BoxContainer.ALIGNMENT_CENTER
	engine_row.add_theme_constant_override("separation", 14)
	var heading := Label.new()
	heading.text = "Engine"
	heading.add_theme_font_size_override("font_size", ENGINE_SIZE)
	heading.add_theme_color_override("font_color", GarageArt.DIM)
	engine_row.add_child(heading)
	engine_bar.custom_minimum_size = ENGINE_BAR_SIZE
	engine_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	engine_row.add_child(engine_bar)
	engine_words = Label.new()
	engine_words.add_theme_font_size_override("font_size", ENGINE_SIZE)
	engine_row.add_child(engine_words)
	add_item(engine_row)
	_saved = add_line(SAVED_SIZE, GarageArt.DIM)
	# The buttons go on to a second row where the panel is too narrow.
	var row := HFlowContainer.new()
	row.add_theme_constant_override("h_separation", int(GAP))
	row.add_theme_constant_override("v_separation", int(GAP / 2.0))
	row.alignment = FlowContainer.ALIGNMENT_CENTER
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_item(row)
	again_button = add_button(row, "Again", "restart")
	again_button.primary = true
	menu_button = add_button(row, "Menu")
	continue_button = add_button(row, "Continue", "continue")
	continue_button.primary = true
	standings_button = add_button(row, "Standings")
	replay_button = add_button(row, "Replay")
	log_button = add_button(row, "Log")
	save_button = add_button(row, "", "save")
	save_button.custom_minimum_size = SAVE_SIZE
	# An icon alone: drawn as big as the other buttons' words and icons.
	save_button.font_size = SAVE_ICON_FONT_SIZE
	report_button = add_button(row, "", "mail")
	report_button.custom_minimum_size = SAVE_SIZE
	report_button.font_size = SAVE_ICON_FONT_SIZE
	report_button.tapped.connect(func() -> void: report_requested.emit())
	again_button.tapped.connect(func() -> void: again_requested.emit())
	menu_button.tapped.connect(func() -> void: menu_requested.emit())
	continue_button.tapped.connect(func() -> void: continue_requested.emit())
	replay_button.tapped.connect(func() -> void: replay_requested.emit())
	standings_button.tapped.connect(func() -> void: standings_requested.emit())
	log_button.tapped.connect(func() -> void: log_requested.emit())
	save_button.tapped.connect(func() -> void: save_requested.emit())


# `title` names the pull, `result` is the run's get_result(). `entry` is
# the event's log entry for the pull (TractorPullEvent.record_pull()), or {}
# for a practice pull. `can_replay`: a replay of it was recorded;
# `can_log`: the tractor has a data logger, its log can be shown; `towed`:
# the pickup is towing it back meanwhile.
func show_result(title: String, result: Dictionary, entry: Dictionary,
		can_replay: bool = false, can_log: bool = false, towed: bool = false) -> void:
	place(TOWED_SIZE if towed else RESULT_SIZE, towed)
	_ending.add_theme_font_size_override("font_size", TOWED_ENDING_SIZE if towed else ENDING_SIZE)
	_verdict.add_theme_font_size_override("font_size", TOWED_VERDICT_SIZE if towed else LINE_SIZE)
	var distance_m: float = result["distance_m"]
	_pull.text = title.to_upper()
	_distance.text = EventTexts.metres(distance_m)
	var ending := ending_name(result)
	_ending.text = ENDINGS.get(ending, ending)
	_ending.add_theme_color_override("font_color",
			FULL_PULL_COLOUR if ending == "full_pull" else ENDING_COLOUR)
	_speed.text = Texts.t("%s s, top speed %s km/h") % [Texts.number(float(result["time_s"]), 1),
			Texts.number(float(result["top_speed_m_s"]) * KMH_PER_M_S, 1)]
	var verdict := "" if entry.is_empty() else EventTexts.verdict(entry)
	var moved := int(entry.get("moved_back", 0))
	if moved > 0:
		_verdict.text = Texts.n("You move back %d place and pull again later",
				"You move back %d places and pull again later", moved)
	else:
		_verdict.text = "" if verdict.is_empty() \
				else Texts.t("The sled operator: %s") % verdict
	_show_engine(entry)
	var practice := entry.is_empty()
	again_button.visible = practice
	menu_button.visible = practice
	continue_button.visible = not practice
	standings_button.visible = not practice
	replay_button.visible = can_replay
	log_button.visible = can_log
	save_button.visible = not can_log
	report_button.visible = not can_log
	_saved.text = ""


# The engine's line for an event's pull: hidden for a practice pull and an
# engine that does not wear.
func _show_engine(entry: Dictionary) -> void:
	var broke := String(entry.get("breakage", ""))
	var before := float(entry.get("wear_before", 0.0))
	var after := float(entry.get("wear_after", 0.0))
	engine_row.visible = entry.has("wear_before") and (before > 0.0 or after > 0.0
			or not broke.is_empty())
	engine_bar.wear = 1.0 if not broke.is_empty() else after
	engine_bar.preview = before
	# What broke takes the bar's place: a long line, over two where the panel
	# is narrow.
	engine_bar.visible = broke.is_empty()
	engine_words.autowrap_mode = TextServer.AUTOWRAP_OFF if broke.is_empty() \
			else TextServer.AUTOWRAP_WORD_SMART
	engine_words.size_flags_horizontal = Control.SIZE_FILL if broke.is_empty() \
			else Control.SIZE_EXPAND_FILL
	engine_words.text = engine_text(entry)
	engine_words.add_theme_color_override("font_color",
			GarageArt.TEXT if broke.is_empty() else ENDING_COLOUR)


# What the pull did to the engine: its health before and after, or what
# broke.
static func engine_text(entry: Dictionary) -> String:
	var broke := String(entry.get("breakage", ""))
	if not broke.is_empty():
		return Texts.t("The %s broke: out for the rest of the event, rebuilt after it") \
				% Texts.t(broke)
	var before := WearBar.words(float(entry.get("wear_before", 0.0)))
	var after := WearBar.words(float(entry.get("wear_after", 0.0)))
	return after if before == after else "%s → %s" % [Texts.t(before),
			Texts.t(after)]


# How the run ended (TractorPullRun.get_result()): a full pull, as the run
# judges it, or why the sled stopped.
static func ending_name(result: Dictionary) -> String:
	return "full_pull" if result.get("full_pull", false) else String(result.get("ending", ""))


# The line that says how the run ended, "" while it is on.
static func ending_text(result: Dictionary) -> String:
	if result.is_empty():
		return ""
	var ending := ending_name(result)
	return Texts.t(String(ENDINGS.get(ending, ending)))


# Where the save went (RunSave.write()).
func show_saved(where: String) -> void:
	_saved.text = RunSave.describe(where)


# A line under the result, as show_saved()'s.
func show_words(words: String) -> void:
	_saved.text = words
