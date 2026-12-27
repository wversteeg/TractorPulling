# Poing Studios' own export script, which names their AdMob library's files
# and the versions of Google's libraries it needs, with the app's AdMob
# number in the manifest: Google's library does not start without it.
@tool
extends "res://addons/admob/android/bin/ads/poing_godot_admob_ads.gd"

const APP_ID_SETTING := "ads/app_id"


func _get_name() -> String:
	return "TractorPullingAds"


func _get_android_manifest_application_element_contents(_platform: EditorExportPlatform,
		_debug: bool) -> String:
	return '<meta-data android:name="com.google.android.gms.ads.APPLICATION_ID" android:value="%s"/>\n' \
			% ProjectSettings.get_setting(APP_ID_SETTING)
