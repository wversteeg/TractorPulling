# A problem the player reports: a message to the maker in the player's own
# mail app, with what helps to find it already in it (the build, the
# device, the settings and the career), and a file with it: the career, or
# a pull (RunSave). The game itself sends nothing: the player reads the
# message, writes what went wrong and sends it, or does not.
#
# On Android the message goes as an Intent, the only way to attach a file:
# the file from the game's own folder, which the mail app may read through
# the FileProvider in Godot's Android library. A mailto: link, anywhere
# else, cannot: the player attaches the file.
class_name ProblemReport
extends RefCounted

const ADDRESS := "TractorpullingApp@gmail.com" # not a text
# In the game's own folder, for the mail app to read: the last report's
# file only.
const DIR := "user://report"
const CAREER_FILE := "career.toml" # not a text
# Under the player's own words.
const LINE := "--------" # not a text
const LINE_END := "\r\n" # not a text
# Android's names (Intent), and its flag to let the mail app read the file.
const SEND := "android.intent.action.SEND" # not a text
const SEND_TO := "android.intent.action.SENDTO" # not a text
const EXTRA := "android.intent.extra." # not a text
const GRANT_READ := 1

# What became of a message: a mail app opened with it, as far as the
# platform tells (a browser never does); there is none; or the file could
# not go with it, and nothing opened.
enum Outcome { OPENED, NO_MAIL_APP, NO_FILE }


# Whether a file can go with the message.
static func can_attach() -> bool:
	return OS.has_feature("android")


static func subject() -> String:
	return "Tractor Pulling: %s" % BuildInfo.describe() # not a text


# The message: room for the player's words, then `details` (for the maker,
# so in English), a line each. `file` is the name of the file that goes
# with it ("" for none): `attached`, or for the player to attach.
static func body(details: PackedStringArray, file: String, attached: bool) -> String:
	var lines := PackedStringArray([Texts.t("What went wrong, and what were you doing?"), "", "", ""])
	if not file.is_empty() and not attached:
		lines.append(Texts.t("Please attach the file %s to this message.") % file)
	lines.append(LINE)
	lines.append(BuildInfo.describe())
	lines.append(device())
	lines.append_array(details)
	if not file.is_empty() and attached:
		lines.append("Attached: %s" % file) # not a text
	return "\n".join(lines)


# The device: "Android 16, SM-S942B", or the browser as it names itself.
static func device() -> String:
	if OS.has_feature("web"):
		return "Web, %s" % JavaScriptBridge.eval("navigator.userAgent", true) # not a text
	return "%s %s, %s" % [OS.get_name(), OS.get_version(), OS.get_model_name()] # not a text


# Keeps `text` as the file `name` to go with a report, in place of the last
# report's: its path, "" if it cannot be written.
static func keep(text: String, name: String) -> String:
	DirAccess.make_dir_recursive_absolute(DIR)
	for old in DirAccess.get_files_at(DIR):
		DirAccess.remove_absolute(DIR.path_join(old))
	var path := DIR.path_join(name)
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		return ""
	file.store_string(text)
	file.close()
	return path


# What the player is told once a mail app opened with the message, or none.
static func describe(outcome: Outcome) -> String:
	return (Texts.t("Your mail app opens. Or write to %s.") if outcome == Outcome.OPENED
			else Texts.t("No mail app opened. Write to %s.")) % ADDRESS


# What the player is told of the file `name` they are to attach, saved at
# `where` (RunSave.write()): its last two folders are enough to find it, and
# a whole path may be too long for the line.
static func describe_saved(where: String, name: String) -> String:
	if where.is_empty():
		return Texts.t("The pull could not be saved. Write to %s without it.") % ADDRESS
	if where == RunSave.PERMISSION_ASKED:
		return Texts.t("Not sent: allow the game access to files, then report it again")
	var file := name
	if where != RunSave.DOWNLOADED:
		var parts := where.replace("\\", "/").split("/")
		file = "/".join(parts.slice(maxi(parts.size() - 3, 0)))
	return Texts.t("Attach %s to your mail to %s.") % [file, ADDRESS]


static func mail_link(title: String, text: String) -> String:
	return "mailto:%s?subject=%s&body=%s" % [ADDRESS, title.uri_encode(), # not a text
			text.replace("\n", LINE_END).uri_encode()]


# Opens the message in the player's mail app, with the file at `path` ("" for
# none) where the platform can.
static func send(title: String, text: String, path: String) -> Outcome:
	if OS.has_feature("android"):
		return _send_android(title, text, path)
	var link := mail_link(title, text)
	if OS.has_feature("web"):
		# Not shell_open(): it opens a new tab, which a browser may block.
		JavaScriptBridge.eval("window.location.href = %s" % JSON.stringify(link), true) # not a text
		return Outcome.OPENED
	return Outcome.OPENED if OS.shell_open(link) == OK else Outcome.NO_MAIL_APP


# The message as an Intent, for mail apps only. The
# extras go by a Bundle, whose methods have a name for each type: Godot
# takes the first putExtra() that fits, not the best.
static func _send_android(title: String, text: String, path: String) -> Outcome:
	var activity: Object = Engine.get_singleton("AndroidRuntime").call("getActivity") # not a text
	var intents: Object = JavaClassWrapper.wrap("android.content.Intent") # not a text
	var uris: Object = JavaClassWrapper.wrap("android.net.Uri") # not a text
	var bundles: Object = JavaClassWrapper.wrap("android.os.Bundle") # not a text
	if activity == null or intents == null or uris == null or bundles == null:
		return Outcome.NO_MAIL_APP
	var extras: Object = bundles.call("Bundle") # not a text
	extras.call("putStringArray", EXTRA + "EMAIL", PackedStringArray([ADDRESS])) # not a text
	extras.call("putString", EXTRA + "SUBJECT", title) # not a text
	extras.call("putString", EXTRA + "TEXT", text) # not a text
	if not path.is_empty():
		var uri := _uri_for(activity, path)
		if uri == null:
			return Outcome.NO_FILE
		extras.call("putParcelable", EXTRA + "STREAM", uri) # not a text
	var mail_apps: Object = intents.call("Intent", SEND_TO) # not a text
	mail_apps.call("setData", uris.call("parse", "mailto:")) # not a text
	var intent: Object = intents.call("Intent", SEND) # not a text
	intent.call("setType", "application/octet-stream" if not path.is_empty() else "text/plain") # not a text
	intent.call("putExtras", extras) # not a text
	intent.call("addFlags", GRANT_READ) # not a text
	intent.call("setSelector", mail_apps) # not a text
	activity.call("startActivity", intent) # not a text
	# Android throws where no app takes it.
	return Outcome.OPENED if JavaClassWrapper.get_exception() == null else Outcome.NO_MAIL_APP


# What the mail app reads the file at `path` by; null if the FileProvider
# does not give it out (it throws).
static func _uri_for(activity: Object, path: String) -> Object:
	var files: Object = JavaClassWrapper.wrap("java.io.File") # not a text
	var providers: Object = JavaClassWrapper.wrap("androidx.core.content.FileProvider") # not a text
	if files == null or providers == null:
		return null
	return providers.call("getUriForFile", activity, # not a text
			"%s.fileprovider" % activity.call("getPackageName"), # not a text
			files.call("File", ProjectSettings.globalize_path(path))) # not a text
