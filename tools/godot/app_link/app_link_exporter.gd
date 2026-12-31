# The link the sign-in's page in the browser goes back to the game by
# (AppSignIn.LINK, web/signed_in.html), in the manifest.
@tool
extends EditorExportPlugin

const FILTER := """<intent-filter>
    <action android:name="android.intent.action.VIEW" />
    <category android:name="android.intent.category.DEFAULT" />
    <category android:name="android.intent.category.BROWSABLE" />
    <data android:scheme="tractorpulling" android:host="sign-in" />
</intent-filter>
"""


func _get_name() -> String:
	return "TractorPullingAppLink"


func _supports_platform(platform: EditorExportPlatform) -> bool:
	return platform is EditorExportPlatformAndroid


# Godot puts it in the game's activity and in the launcher's alias of it,
# which is the one other apps may open.
func _get_android_manifest_activity_element_contents(_platform: EditorExportPlatform,
		_debug: bool) -> String:
	return FILTER
