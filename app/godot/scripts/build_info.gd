# Which build of the game this is, from res://build_info.cfg:
# scripts/godot_export.sh writes it as it exports, from git. The build
# number counts the commits along develop's first parents, so each merge to
# develop adds one; the commit names the exact source. A pull request's
# build is marked with it: the develop build it builds on, the PR and the
# PR's own commit ("Build 86 + PR 87 · e8df148"). A game run from the
# project itself (the editor, the tests) has no such file: a development
# build.
class_name BuildInfo
extends RefCounted

const PATH := "res://build_info.cfg"
const SECTION := "build"


# A build to try the game with, which may offer what a public one must not
# (money and classes for nothing): every debug build to download, and any
# that includes the game without ads, as the first closed test does. Once
# the game sells that, its release is the public one, and so is the web
# game: a debug build too, but on a page anyone can open.
static func is_for_testing(debug := OS.is_debug_build() and not OS.has_feature("web"),
		included := bool(ProjectSettings.get_setting(Purchases.INCLUDED_SETTING, false))) -> bool:
	return debug or included


# "Build 86 · 8206bca" (or "Build 86 + PR 87 · e8df148"), or "Development
# build" without the file (or with one that does not read) at `path`.
static func describe(path: String = PATH) -> String:
	var file := ConfigFile.new()
	if file.load(path) != OK:
		return "Development build"
	var number := int(file.get_value(SECTION, "number", 0))
	var commit := str(file.get_value(SECTION, "commit", ""))
	var pr := int(file.get_value(SECTION, "pr", 0))
	if number <= 0:
		return "Development build"
	var text := "Build %d" % number  # not a text
	if pr > 0:
		text += " + PR %d" % pr  # not a text
	return text if commit.is_empty() else "%s · %s" % [text, commit]
