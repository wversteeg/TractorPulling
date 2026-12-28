# The pull's data log (the result's "Log", where the class's tractors have
# a data logger): its chart (LogChart) with a button per page, the axis
# (distance or time) and whether the pull before shows beside the crew
# chief's words, "Back" to the result in the top left and the save icon
# (the whole pull to a file, RunSave, for diagnosis) in the top right, an
# envelope beside it to report a problem with that file (ProblemReport). The
# last pull on this track is laid under it, dashed; the crew chief's
# reading (TractorPullRun.read_log()) shades the chart where they see
# something, and says it in words under it: what to try too, at a level
# where they advise (the promo levels').
class_name LogScreen
extends MenuPanel

signal back_requested
signal save_requested
signal report_requested

const LOG_SIZE := Vector2(1220.0, 660.0)
const CHART_HEIGHT := 350.0
const TITLE_SIZE := 30
const PAGE_BUTTON_SIZE := Vector2(118.0, 64.0)
const PAGE_FONT_SIZE := 22
const NARROW_FONT_SIZE := 19
# The button row's width, and the gap between its buttons: with every page
# shown (an engine that wears, with a pump to set) the buttons narrow to fit.
const ROW_WIDTH := 1130.0
const ROW_GAP := 14
# Back and the save icon in the panel's top corners, and the toggles of
# the axis and the pull before beside the crew chief's words.
const SAVE_SIZE := Vector2(64.0, 64.0)
const SAVE_ICON_FONT_SIZE := 40
const TOGGLE_SIZE := Vector2(160.0, 56.0)
const TOGGLE_FONT_SIZE := 20
const SAVED_SIZE := 18
const CREW_SIZE := 19
# What the crew chief says of each mark, and of each advice.
const SIGHT_WORDS := {
	"bog": "The revs sag from %d m: the engine bogs.",
	"drowned": "White smoke from %d m: the water drowns the burn.",
	"rich": "Too rich from %d m: more methanol than burns well.",
	"lean": "Too lean from %d m: the engine runs hot.",
	"governor": "At the governor from %d m: revs to spare.",
}
const ADVICE_WORDS := {
	"low_end": "Try the fuel curve towards the low end.",
	"top_end": "Try the fuel curve towards the top end.",
	"less_water": "Try less water.",
	"leaner": "Try a leaner mixture.",
	"richer": "Try a richer mixture.",
	"lower_gear": "Try a lower gear.",
}

var chart := LogChart.new()
var back_button: TouchButton
var axis_button: TouchButton
var save_button: TouchButton
var report_button: TouchButton
var previous_button: TouchButton
var page_buttons: Array[TouchButton] = []
var _title: Label
var _saved: Label
var _crew: Label
var _row: HBoxContainer


func _init() -> void:
	panel_size = LOG_SIZE


func _ready() -> void:
	super()
	_title = add_title("", TITLE_SIZE, "Data log")
	chart.custom_minimum_size = Vector2(0.0, CHART_HEIGHT)
	add_item(chart)
	var under := add_button_row()
	under.add_theme_constant_override("separation", ROW_GAP)
	_crew = Label.new()
	_crew.add_theme_font_size_override("font_size", CREW_SIZE)
	_crew.add_theme_color_override("font_color", GarageArt.TEXT)
	_crew.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_crew.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_crew.mouse_filter = Control.MOUSE_FILTER_IGNORE
	under.add_child(_crew)
	axis_button = _toggle(under)
	axis_button.tapped.connect(func() -> void: set_by_time(not chart.by_time))
	previous_button = _toggle(under)
	previous_button.text = "Previous"
	previous_button.tapped.connect(func() -> void: set_show_previous(not chart.show_previous))
	var row := add_button_row()
	row.add_theme_constant_override("separation", ROW_GAP)
	_row = row
	for i in LogChart.PAGES.size():
		var button := add_button(row, String(LogChart.PAGES[i]["name"]))
		button.custom_minimum_size = PAGE_BUTTON_SIZE
		button.font_size = PAGE_FONT_SIZE
		button.tapped.connect(show_page.bind(i))
		page_buttons.append(button)
	back_button = add_back_button()
	back_button.tapped.connect(func() -> void: back_requested.emit())
	save_button = _corner_button("", "save", SAVE_SIZE, SAVE_ICON_FONT_SIZE)
	save_button.position = Vector2(panel_size.x - BackButton.PANEL_AT.x - SAVE_SIZE.x,
			BackButton.PANEL_AT.y)
	save_button.tapped.connect(func() -> void: save_requested.emit())
	report_button = _corner_button("", "mail", SAVE_SIZE, SAVE_ICON_FONT_SIZE)
	report_button.position = save_button.position - Vector2(SAVE_SIZE.x + ROW_GAP, 0.0)
	report_button.tapped.connect(func() -> void: report_requested.emit())
	_saved = add_line(SAVED_SIZE, GarageArt.DIM)
	show_page(0)
	set_by_time(false)
	set_show_previous(true)


# A small toggle in `row` (its caller lights it or names its state).
func _toggle(row: HBoxContainer) -> TouchButton:
	var button := add_button(row, "")
	button.custom_minimum_size = TOGGLE_SIZE
	button.font_size = TOGGLE_FONT_SIZE
	button.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	return button


# A button in a corner of the panel, outside its column.
func _corner_button(text: String, icon: String, button_size: Vector2,
		font_size: int) -> TouchButton:
	var button := TouchButton.new()
	button.text = text
	button.icon = icon
	button.rounded = true
	button.fires_on_release = true
	button.font_size = font_size
	button.custom_minimum_size = button_size
	button.size = button_size
	_box.get_parent().add_child(button)
	return button


# `title` names the pull; `data` and `previous` as LogChart.show_log();
# `marks` the crew chief's reading of `data` (TractorPullRun.read_log()),
# with what to try where `advise`.
func show_log(title: String, data: Dictionary, previous: Dictionary = {}, marks: Array = [],
		advise: bool = true) -> void:
	_title.text = title
	_saved.text = ""
	_crew.text = crew_words(marks, advise)
	chart.show_log(data, previous, marks)
	previous_button.visible = chart.has_previous()
	for i in page_buttons.size():
		page_buttons[i].visible = LogChart.shown(i, data)
	if not LogChart.shown(chart.page, data):
		show_page(0)
	_fit_buttons()


# Every button in the row as wide as fits them all, at most PAGE_BUTTON_SIZE.
func _fit_buttons() -> void:
	var shown: Array[TouchButton] = []
	for child in _row.get_children():
		if child is TouchButton and (child as TouchButton).visible:
			shown.append(child)
	var fit := (ROW_WIDTH - ROW_GAP * (shown.size() - 1)) / maxi(shown.size(), 1)
	for button in shown:
		button.custom_minimum_size.x = minf(PAGE_BUTTON_SIZE.x, fit)
		button.font_size = PAGE_FONT_SIZE if fit >= PAGE_BUTTON_SIZE.x else NARROW_FONT_SIZE


# The crew chief's reading in words: each mark where it starts, and what
# to try where `advise`.
static func crew_words(marks: Array, advise: bool) -> String:
	var said: Array[String] = []
	for mark: Dictionary in marks:
		var sight: String = SIGHT_WORDS.get(String(mark.get("sight", "")), "")
		if sight.is_empty():
			continue
		said.append(Texts.t(sight) % roundi(float(mark.get("from_m", 0.0))))
		var advice: String = ADVICE_WORDS.get(String(mark.get("advice", "")), "")
		if advise and not advice.is_empty():
			said.append(Texts.t(advice))
	if said.is_empty():
		return Texts.t("Crew chief: nothing in the log to change.")
	return Texts.t("Crew chief: %s") % " ".join(said)


# Where the save went (RunSave.write()): a path, "downloaded", or "" for
# nowhere.
func show_saved(where: String) -> void:
	_saved.text = RunSave.describe(where)


# A line under the buttons, as show_saved()'s.
func show_words(words: String) -> void:
	_saved.text = words


func show_page(index: int) -> void:
	chart.show_page(index)
	for i in page_buttons.size():
		page_buttons[i].selected = i == index


func set_by_time(on: bool) -> void:
	chart.set_by_time(on)
	axis_button.text = "By time" if on else "By metre"


# The pull before laid under this one, or hidden; the toggle lit while shown.
func set_show_previous(on: bool) -> void:
	chart.set_show_previous(on)
	previous_button.selected = on
