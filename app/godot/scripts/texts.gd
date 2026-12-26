# The game's language. English is what the code and the data files say, and
# the key of its own translation; res://translations holds a .po file for
# every other language (project.godot loads them). A Label or a TouchButton
# given a fixed text translates it itself as it is drawn, so its `text`
# stays English and follows a change of language. Only a text put together
# from parts goes through here: the whole sentence as one key, its numbers
# written as the language writes them. Saves, logs and what the core and
# the extension are asked for stay English.
class_name Texts
extends RefCounted

# The language of the device, or English without a translation in it.
const AUTO := "auto"
const ENGLISH := "en"
# The languages, each by its own name: nobody has to read another to find
# theirs. A new one: its .po file, its line in project.godot, and here.
const LANGUAGES := {ENGLISH: "English", "nl": "Nederlands"}
# Whether the player may pick one yet: not before every text is translated.
const OFFERED := false


# The game in `choice`: AUTO, or one of LANGUAGES. AUTO is English while no
# language is offered; the choice kept stays AUTO, so a player from before
# gets the device's language once it is.
static func apply(choice: String) -> void:
	TranslationServer.set_locale(resolve(choice, OS.get_locale_language() if OFFERED else ENGLISH))


# The language `choice` comes to on a device in the language `device`.
static func resolve(choice: String, device: String) -> String:
	if LANGUAGES.has(choice):
		return choice
	return device if LANGUAGES.has(device) else ENGLISH


# What the settings call `choice`.
static func language_name(choice: String) -> String:
	return String(LANGUAGES.get(choice, "Automatic"))


# The choice after `choice` in the settings, round to AUTO after the last.
static func next_choice(choice: String) -> String:
	var choices: Array = [AUTO] + LANGUAGES.keys()
	return choices[(choices.find(choice) + 1) % choices.size()]


# `text` in the game's language, or as it is without a translation.
static func t(text: String) -> String:
	return text if text.is_empty() else String(TranslationServer.translate(text))


# `one` or `many`, as `count` has it in the game's language, with the count
# in it ("%d step", "%d steps").
static func n(one: String, many: String, count: int) -> String:
	return String(TranslationServer.translate_plural(one, many, absi(count))) % count


# `value` with `decimals` decimals: "12.50", in Dutch "12,50".
static func number(value: float, decimals: int) -> String:
	return (("%." + str(decimals) + "f") % value).replace(".",
			String(TranslationServer.translate(".", "decimal point")))  # not a text


# What stands between the thousands: "1,250", in Dutch "1.250".
static func thousands_mark() -> String:
	return String(TranslationServer.translate(",", "thousands"))


# "1st", "2nd", "3rd", "11th", "22nd"; in Dutch "1e", "2e".
static func ordinal(place: int) -> String:
	var suffix := "th"
	if place % 100 < 11 or place % 100 > 13:
		suffix = ["th", "st", "nd", "rd", "th", "th", "th", "th", "th", "th"][place % 10]
	return "%d%s" % [place, TranslationServer.translate(suffix, "ordinal")]
