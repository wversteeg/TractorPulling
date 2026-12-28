# The licences of all the game is made of, from the settings: the game's own
# with its sounds and models, the libraries in it, Godot with the parts it
# is built from, and the texts of those parts' licences. A page a button, to
# scroll with a finger; "Back" returns to the settings. Licences are shown as
# written, in no language but their own. A page fills over a few frames, a
# paragraph a label: laying out all of Godot's at once would stop a phone
# for a second. The last page is the privacy policy, in the player's
# language; the web has the same text (scripts/privacy_page.py).
class_name LicencesScreen
extends MenuPanel

signal done

const LICENCES_SIZE := Vector2(1180.0, 690.0)
const TITLE_SIZE := 34
const NAME_SIZE := 20
const TEXT_SIZE := 15
const PAGE_BUTTON_SIZE := Vector2(200.0, 60.0)
const PAGE_FONT_SIZE := 24
const SECTION_GAP := 10
# How much of a page is added in a frame [characters], and what a label costs
# besides its own.
const FRAME_CHARACTERS := 4000
const LABEL_CHARACTERS := 150
# In the game from Google Play, for the shop.
const BILLING := "Google Play Billing Library and Google Play services, copyright Google LLC, under the Android Software Development Kit License: developer.android.com/studio/terms" # not a text
# With the ads in it (Ads).
const GOOGLE_ADS := "Google Mobile Ads SDK and User Messaging Platform, copyright Google LLC, under Google's terms: developers.google.com/admob/terms. With them, under the Apache License 2.0: Guava, Gson, Tink, Error Prone and J2ObjC annotations, copyright Google LLC; OkHttp and Okio, copyright Square, Inc.; JSR 305, copyright FindBugs." # not a text
const BSD_PARTS := "Protocol Buffers, copyright Google Inc., and Cronet, copyright The Chromium Authors, under the 3-clause BSD licence; the Checker Framework's annotations, copyright the Checker Framework developers, under the MIT licence." # not a text
const BSD := "BSD-3-clause" # not a text
const PAGES: Array[String] = ["The game", "Libraries", "Godot", "Licence texts", "Privacy"]
const FILES := "res://licences/LICENSE-%s.txt" # not a text
const PRIVACY_FILE := "res://licences/PRIVACY-%s.txt" # not a text
const SENTENCE_ENDS: Array[String] = [".", ":", ";", "?", "!"]
const SOUNDS_FILE := "res://assets/sounds/LICENSE-engine-sim.txt"
const APACHE := "Apache-2.0" # not a text
const KENNEY := "Models by Kenney (kenney.nl): the tents, the clouds and the garage. CC0 1.0, public domain." # not a text
const ANDROID := "AndroidX, copyright The Android Open Source Project, Google's data transport and Firebase encoders, copyright Google LLC, and Kotlin's standard library and coroutines, copyright JetBrains s.r.o. and Kotlin Programming Language contributors." # not a text

var page_buttons: Array[TouchButton] = []
var back_button: TouchButton
var page := -1
var _scroll := ScrollContainer.new()
var _sections := VBoxContainer.new()
# What the page still has to add: a text, its font size and its colour each.
var _to_add: Array[Array] = []


func _init() -> void:
	panel_size = LICENCES_SIZE


func _ready() -> void:
	super()
	add_title("Privacy and licences", TITLE_SIZE, "Settings")
	var row := add_button_row()
	for i in PAGES.size():
		var button := add_button(row, PAGES[i])
		button.custom_minimum_size = PAGE_BUTTON_SIZE
		button.font_size = PAGE_FONT_SIZE
		button.tapped.connect(show_page.bind(i))
		page_buttons.append(button)
	_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_sections.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_sections.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_sections.add_theme_constant_override("separation", SECTION_GAP)
	_sections.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	_scroll.add_child(_sections)
	add_item(_scroll)
	back_button = add_back_button()
	back_button.tapped.connect(func() -> void: done.emit())


# Page `index` of PAGES, from its top.
func show_page(index: int) -> void:
	page = index
	for i in page_buttons.size():
		page_buttons[i].selected = i == index
		page_buttons[i].queue_redraw()
	for old in _sections.get_children():
		_sections.remove_child(old)
		old.queue_free()
	_to_add.clear()
	for section: PackedStringArray in sections(index):
		_to_add.append([section[0], NAME_SIZE, GarageArt.TEXT])
		for paragraph in section[1].split("\n\n", false):
			_to_add.append([paragraph, TEXT_SIZE, GarageArt.DIM])
	_to_add.reverse()
	_add_some()
	_scroll.scroll_vertical = 0


# Whether the whole page is there.
func filled() -> bool:
	return _to_add.is_empty()


func _process(_delta: float) -> void:
	if visible and not filled():
		_add_some()


func _add_some() -> void:
	var added := 0
	while not filled() and added < FRAME_CHARACTERS:
		var next: Array = _to_add.pop_back()
		_add(next[0], next[1], next[2])
		added += (next[0] as String).length() + LABEL_CHARACTERS


# What page `index` shows: each a name and its text. Only the `android` game
# has Android's libraries in it, and only one `with_ads` those.
static func sections(index: int, android := OS.has_feature("android"),
		with_ads := Engine.has_singleton(Ads.PLUGIN)) -> Array[PackedStringArray]:
	var out: Array[PackedStringArray] = []
	match index:
		0:
			out.append(_section("Tractor Pulling", _file(FILES % "tractor-pulling")))
			out.append(_section("engine-sim", _file(SOUNDS_FILE)))
			out.append(_section("Kenney", KENNEY)) # not a text
		1:
			out.append(_section("godot-cpp", _file(FILES % "godot-cpp")))
			out.append(_section("toml++", _file(FILES % "tomlplusplus")))
			if with_ads:
				out.append(_section("Godot AdMob", _file(FILES % "godot-admob"))) # not a text
				out.append(_section("Google Mobile Ads", GOOGLE_ADS)) # not a text
				out.append(_section("Protocol Buffers, Cronet, Checker Framework", BSD_PARTS # not a text
						+ "\n\n" + String(Engine.get_license_info().get(BSD, ""))))
			if android:
				out.append(_section("Godot Google Play Billing", _file(FILES % "godot-google-play-billing"))) # not a text
				out.append(_section("Google Play Billing Library", BILLING)) # not a text
				out.append(_section("AndroidX, Kotlin", ANDROID + "\n\n" # not a text
						+ String(Engine.get_license_info().get(APACHE, ""))))
		2:
			out.append(_section("Godot Engine", Engine.get_license_text())) # not a text
			# The first is Godot itself.
			for part: Dictionary in Engine.get_copyright_info().slice(1):
				out.append(_section(part["name"], _copyrights(part)))
		3:
			var texts := Engine.get_license_info()
			for licence: String in texts:
				out.append(_section(licence, texts[licence]))
		4:
			out = _privacy(TranslationServer.get_locale().left(2))
	return out


# The policy in `language`, else in English. The first paragraph is the
# title, and one that does not end like a sentence a heading, as in
# scripts/privacy_page.py.
static func _privacy(language: String) -> Array[PackedStringArray]:
	var path := PRIVACY_FILE % language
	var text := _file(path if FileAccess.file_exists(path) else PRIVACY_FILE % Texts.ENGLISH).strip_edges()
	var out: Array[PackedStringArray] = []
	for paragraph in text.split("\n\n", false):
		if out.is_empty() or paragraph.right(1) not in SENTENCE_ENDS:
			out.append(PackedStringArray([paragraph, ""]))
		else:
			out[-1][1] += ("" if out[-1][1].is_empty() else "\n\n") + paragraph
	return out


# Who made a part of Godot, and under which licence (its text is on the last
# page).
static func _copyrights(part: Dictionary) -> String:
	var lines := PackedStringArray()
	for piece: Dictionary in part["parts"]:
		for holder: String in piece["copyright"]:
			lines.append("© " + holder)
		lines.append(piece["license"])
	return "\n".join(lines)


static func _section(title: String, text: String) -> PackedStringArray:
	return PackedStringArray([title, text.strip_edges()])


static func _file(path: String) -> String:
	return FileAccess.get_file_as_string(path)


func _add(text: String, font_size: int, colour: Color) -> void:
	var label := Label.new()
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.add_theme_font_size_override("font_size", font_size)
	label.add_theme_color_override("font_color", colour)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.text = text
	_sections.add_child(label)


func release_buttons() -> void:
	super()
	for button in page_buttons:
		button.release()
