# Puts the game's own link in its Android builds (AppLinkExporter).
# scripts/godot_export.sh copies this into addons/ for as long as an export
# takes; only a Gradle build takes it.
@tool
extends EditorPlugin

const AppLinkExporter := preload("app_link_exporter.gd")

var _exporter := AppLinkExporter.new()


func _enter_tree() -> void:
	add_export_plugin(_exporter)


func _exit_tree() -> void:
	remove_export_plugin(_exporter)
