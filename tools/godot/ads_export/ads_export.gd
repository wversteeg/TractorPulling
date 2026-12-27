# Puts the ads in the build for Google Play (AdsExporter).
# scripts/godot_export.sh --play copies this into addons/ and fetches the
# library it needs. Poing Studios' whole editor plugin does the same, but
# downloads parts of itself, unchecked, while it exports.
@tool
extends EditorPlugin

const AdsExporter := preload("ads_exporter.gd")

var _exporter := AdsExporter.new()


func _enter_tree() -> void:
	add_export_plugin(_exporter)


func _exit_tree() -> void:
	remove_export_plugin(_exporter)
