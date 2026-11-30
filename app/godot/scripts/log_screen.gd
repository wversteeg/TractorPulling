# The pull's data log (the result's "Log", where the class's tractors have
# a data logger): its chart (LogChart) with a button per page, the axis
# (distance or time), "Save" (the whole pull to a file, RunSave, for
# diagnosis) and "Back" to the result. The pull before it in this session
# is laid under it, dashed.
class_name LogScreen
extends MenuPanel

signal back_requested
signal save_requested

const LOG_SIZE := Vector2(1180.0, 660.0)
const CHART_HEIGHT := 380.0
const TITLE_SIZE := 30
const PAGE_BUTTON_SIZE := Vector2(136.0, 64.0)
const PAGE_FONT_SIZE := 24
const SAVED_SIZE := 18

var chart := LogChart.new()
var back_button: TouchButton
var axis_button: TouchButton
var save_button: TouchButton
var page_buttons: Array[TouchButton] = []
var _title: Label
var _saved: Label


func _init() -> void:
	panel_size = LOG_SIZE


func _ready() -> void:
	super()
	_title = add_title("", TITLE_SIZE, "Data log")
	chart.custom_minimum_size = Vector2(0.0, CHART_HEIGHT)
	add_item(chart)
	var row := add_button_row()
	for i in LogChart.PAGES.size():
		var button := add_button(row, String(LogChart.PAGES[i]["name"]))
		button.custom_minimum_size = PAGE_BUTTON_SIZE
		button.font_size = PAGE_FONT_SIZE
		button.tapped.connect(show_page.bind(i))
		page_buttons.append(button)
	axis_button = add_button(row, "")
	axis_button.custom_minimum_size = PAGE_BUTTON_SIZE
	axis_button.font_size = PAGE_FONT_SIZE
	axis_button.tapped.connect(func() -> void: set_by_time(not chart.by_time))
	save_button = add_button(row, "Save")
	save_button.custom_minimum_size = PAGE_BUTTON_SIZE
	save_button.font_size = PAGE_FONT_SIZE
	save_button.tapped.connect(func() -> void: save_requested.emit())
	back_button = add_button(row, "Back")
	back_button.custom_minimum_size = PAGE_BUTTON_SIZE
	back_button.font_size = PAGE_FONT_SIZE
	back_button.primary = true
	back_button.tapped.connect(func() -> void: back_requested.emit())
	_saved = add_line(SAVED_SIZE, GarageArt.DIM)
	show_page(0)
	set_by_time(false)


# `title` names the pull; `data` and `previous` as LogChart.show_log().
func show_log(title: String, data: Dictionary, previous: Dictionary = {}) -> void:
	_title.text = title
	_saved.text = ""
	chart.show_log(data, previous)


# Where the save went (RunSave.write()): a path, "downloaded", or "" for
# nowhere.
func show_saved(where: String) -> void:
	if where.is_empty():
		_saved.text = "The pull could not be saved"
	elif where == "downloaded":
		_saved.text = "Saved: the browser downloads the pull"
	else:
		_saved.text = "Saved to " + where


func show_page(index: int) -> void:
	chart.show_page(index)
	for i in page_buttons.size():
		page_buttons[i].selected = i == index


func set_by_time(on: bool) -> void:
	chart.set_by_time(on)
	axis_button.text = "By time" if on else "By metre"
