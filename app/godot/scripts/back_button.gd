# The way back, the same on every screen that has one: a "‹ Back" card in
# the top left corner of the screen (or of its panel), one step back. A
# screen's way on (its orange button) is never here, so the two are not
# mistaken for each other.
class_name BackButton
extends TouchButton

# Every one is in it: the phone's back button taps the one shown.
const GROUP := &"back_buttons"
const CARD_SIZE := Vector2(120.0, 48.0)
const TEXT_SIZE := 22
# Where it sits in a full screen's top bar, and where the bar's title
# starts beside it, or without it.
const BAR_AT := Vector2(24.0, 8.0)
const TITLE_X := 164.0
const TITLE_ALONE_X := 28.0
# Where it sits in a panel (MenuPanel), or over the replay.
const PANEL_AT := Vector2(24.0, 24.0)


func _init(at: Vector2 = BAR_AT) -> void:
	text = "‹ Back"
	font_size = TEXT_SIZE
	rounded = true
	fires_on_release = true
	position = at
	custom_minimum_size = CARD_SIZE
	size = CARD_SIZE
	add_to_group(GROUP)
