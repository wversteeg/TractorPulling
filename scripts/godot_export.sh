#!/usr/bin/env bash
# Exports the game: a debug APK for phones and the emulator (arm64-v8a and
# x86_64), a release APK for phones (arm64-v8a), the Windows desktop game and
# the web game, from app/godot/export_presets.cfg, into the output directory
# (default build/export): tractor_pulling.apk, tractor_pulling_release.apk,
# windows/ (TractorPulling.exe, its
# console wrapper and the extension's DLL) and web/ (index.html and the
# files it loads, the extension's .wasm among them; serve the directory
# over HTTP, and see scripts/web_game_test.sh; with the privacy policy's page,
# privacy.html).
#
#   scripts/godot_export.sh [--play] <godot binary> [output directory]
#
# With --play it exports only the release build for Google Play instead: a
# signed app bundle, play/tractor_pulling.aab (see "Google Play" below).
#
# Needs:
# - the extension built for each platform: the godot preset (the editor
#   loads it to export), godot-android-arm64, godot-android-x86_64,
#   godot-android-release-arm64, godot-windows (MinGW-w64,
#   g++-mingw-w64-x86-64-posix) and godot-web (Emscripten);
# - Godot's export templates for its version, at least android_debug.apk,
#   android_release.apk, android_source.zip, windows_debug_x86_64.exe (and its _console) and
#   web_dlink_nothreads_release.zip, in Godot's
#   export_templates directory (~/.local/share/godot/export_templates/<version>);
# - ANDROID_HOME, an Android SDK with platform-tools, platform 36 and
#   build-tools 36.1.0, and JAVA_HOME, a JDK 17 or 21 (the Android builds
#   are Godot's Gradle builds; Gradle fetches itself and its libraries): the script writes them
#   into Godot's editor settings.
#
# Both APKs are signed with app/android/debug.keystore: a debug key, like the
# one Android's own debug builds use (password "android"), committed so that
# every APK installs over the last. It is not a secret.
#
# Google Play (--play). Needs, of the above, the godot preset,
# ANDROID_HOME (with platform 36 and build-tools 36.1.0) and JAVA_HOME (17 or
# 21), and:
# - the extension's release library: the godot-android-release-arm64 preset;
# - Godot's android_source.zip template, its Gradle project, which is
#   installed in app/godot/android. Gradle fetches itself, Android's Gradle
#   plugin and the AndroidX libraries at the versions Godot pins there;
# - the Google Play Billing plugin (the shop's purchase): fetched at the
#   version below, checked against its SHA-512, and switched on for this
#   export only, as only a Gradle build can hold it. Gradle fetches
#   Google's billing library, at the version the plugin pins;
# - in a build that sells the game without ads (ad_free_included=false in
#   project.godot), the ads: Poing Studios' AdMob library, fetched and
#   checked the same way, put in by our own tools/godot/ads_export. A build
#   that includes the game without ads carries nothing of AdMob;
# - the upload key, in Godot's variables GODOT_ANDROID_KEYSTORE_RELEASE_PATH,
#   _USER and _PASSWORD (one password for the keystore and its key). Google
#   signs what players install with a key of its own. Without the variables the debug
#   key signs the bundle, named tractor_pulling-debug-key.aab: a check that
#   it builds, which Play refuses.
set -euo pipefail

play=false
if [[ "${1:-}" == --play ]]; then
    play=true
    shift
fi
readonly play
if [[ $# -lt 1 || $# -gt 2 ]]; then
    echo "usage: $0 [--play] <godot binary> [output directory]" >&2
    exit 2
fi

godot="$(realpath "$1")"
readonly godot
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly root
output="$(realpath -m "${2:-${root}/build/export}")"
readonly output
readonly project="${root}/app/godot"

if [[ "${play}" == true ]]; then
    libraries=(linux.template_debug.x86_64.so android.template_release.arm64.so)
else
    libraries=(linux.template_debug.x86_64.so android.template_debug.arm64.so
        android.template_debug.x86_64.so android.template_release.arm64.so
        windows.template_debug.x86_64.dll
        web.template_release.wasm32.nothreads.wasm)
fi
for library in "${libraries[@]}"; do
    if [[ ! -f "${project}/bin/libtp_godot.${library}" ]]; then
        echo "app/godot/bin/libtp_godot.${library} is missing: build its preset first" >&2
        exit 1
    fi
done
if [[ -z "${ANDROID_HOME:-}" || -z "${JAVA_HOME:-}" ]]; then
    echo "set ANDROID_HOME (the Android SDK) and JAVA_HOME (a JDK)" >&2
    exit 1
fi

export GODOT_ANDROID_KEYSTORE_DEBUG_PATH="${root}/app/android/debug.keystore"
export GODOT_ANDROID_KEYSTORE_DEBUG_USER=androiddebugkey
export GODOT_ANDROID_KEYSTORE_DEBUG_PASSWORD=android
bundle="${output}/play/tractor_pulling.aab"
# Only a bundle for Play takes an upload key: the release APK always has the
# debug key, also where one is set, to install over the debug APK.
if [[ "${play}" == false || -z "${GODOT_ANDROID_KEYSTORE_RELEASE_PATH:-}" ]]; then
    if [[ "${play}" == true ]]; then
        echo "no upload key (GODOT_ANDROID_KEYSTORE_RELEASE_PATH): signing with the debug key"
        bundle="${output}/play/tractor_pulling-debug-key.aab"
    fi
    export GODOT_ANDROID_KEYSTORE_RELEASE_PATH="${GODOT_ANDROID_KEYSTORE_DEBUG_PATH}"
    export GODOT_ANDROID_KEYSTORE_RELEASE_USER="${GODOT_ANDROID_KEYSTORE_DEBUG_USER}"
    export GODOT_ANDROID_KEYSTORE_RELEASE_PASSWORD="${GODOT_ANDROID_KEYSTORE_DEBUG_PASSWORD}"
fi
readonly bundle

# The Play Billing plugin, and the ads', into the project, for as long as the export takes.
readonly billing_version=3.3.0
readonly billing_sha512=68bfe3f4bc438a2b774615d6e7bf29d742b6867c1c88d9a7720bffd24eefe54288f15276bbe507dec2f363c3398a15ad5003d19fa53dcb8b8e8daf8d34fe60d8
# Built for Godot 4.7.2, as the file's name says: another Godot, another file.
readonly admob_version=v5.1.0
readonly admob_sha512=d45bbfb804658da9edeecd901cb21cd774bfb4cfbe818cb9897b2e708adb5b623e582841ca7be6dc240991f99d0f87cf1525b1694788d585fe66890abe034ed1
with_ads=false
scratch="$(mktemp -d)"
cp "${project}/project.godot" "${project}/export_presets.cfg" "${scratch}/"
trap 'cp "${scratch}/project.godot" "${scratch}/export_presets.cfg" "${project}/"
    rm -rf "${scratch}" "${project}/addons/app_link" "${project}/addons/GodotGooglePlayBilling" \
        "${project}/addons/admob" "${project}/addons/ads_export" "${project}/build_info.cfg"' EXIT
# The game's own link, by which signing in comes back from the browser.
rm -rf "${project}/addons/app_link"
mkdir -p "${project}/addons"
cp -r "${root}/tools/godot/app_link" "${project}/addons/"
plugins='"res://addons/app_link/plugin.cfg"'
if [[ "${play}" == true ]]; then
    curl -fsSL -o "${scratch}/billing.zip" \
        "https://github.com/godot-sdk-integrations/godot-google-play-billing/releases/download/${billing_version}/godot-google-play-billing.zip"
    echo "${billing_sha512}  ${scratch}/billing.zip" | sha512sum --check --quiet
    rm -rf "${project}/addons/GodotGooglePlayBilling"
    unzip -q "${scratch}/billing.zip" -d "${project}/addons"
    plugins+=', "res://addons/GodotGooglePlayBilling/plugin.cfg"'
    if grep -q '^ad_free_included=false$' "${project}/project.godot"; then
        with_ads=true
        curl -fsSL -o "${scratch}/admob.zip" \
            "https://github.com/poingstudios/godot-admob-plugin/releases/download/${admob_version}/android-template-v4.7.2.zip"
        echo "${admob_sha512}  ${scratch}/admob.zip" | sha512sum --check --quiet
        rm -rf "${project}/addons/admob" "${project}/addons/ads_export"
        mkdir -p "${project}/addons/admob/android/bin"
        # Its own part only: the rest is for other advertisers' networks.
        unzip -q "${scratch}/admob.zip" 'ads/*' -d "${project}/addons/admob/android/bin"
        cp -r "${root}/tools/godot/ads_export" "${project}/addons/"
        plugins+=', "res://addons/ads_export/plugin.cfg"'
    fi
fi
printf '\n[editor_plugins]\n\nenabled=PackedStringArray(%s)\n' "${plugins}" \
    >>"${project}/project.godot"
# Godot's Gradle project afresh (the first Android export installs it): it
# would keep one of another version.
rm -rf "${project}/android"

readonly timeout_s=600
# The import builds the cache of the scripts' class names first, and makes
# the editor settings if there are none yet.
timeout "${timeout_s}" "${godot}" --headless --path "${project}" --import >/dev/null 2>&1 || {
    echo "the Godot import failed" >&2
    exit 1
}

# The SDKs, in the editor settings of this Godot's version (e.g. 4.7): Godot
# reads them from there only.
version="$("${godot}" --headless --version | grep -oE '^[0-9]+\.[0-9]+')"
settings="${XDG_CONFIG_HOME:-${HOME}/.config}/godot/editor_settings-${version}.tres"
if [[ ! -f "${settings}" ]]; then
    echo "no Godot editor settings at ${settings}" >&2
    exit 1
fi
set_editor_setting() {
    local key="$1" value="$2"
    sed -i "\|^${key} = |d" "${settings}"
    echo "${key} = \"${value}\"" >>"${settings}"
}
set_editor_setting export/android/android_sdk_path "${ANDROID_HOME}"
set_editor_setting export/android/java_sdk_path "${JAVA_HOME}"

# The build: its number counts the commits along the first parents, so each
# merge commit on develop adds one, and its commit names the source. The
# game reads them from build_info.cfg (BuildInfo, shown in the settings);
# the file is removed after the export, so the project itself stays a
# development build. A shallow clone would count wrong: CI checks out the
# whole history.
#
# A pull request's build (TP_PR_NUMBER and TP_PR_HEAD set, as CI does on a
# pull request) is checked out as GitHub's merge commit, which no branch
# keeps: it is marked with the PR instead, numbered as the develop it
# builds on (the merge's first parent), and names the PR's own head commit.
if [[ "$(git -C "${root}" rev-parse --is-shallow-repository)" == true ]]; then
    echo "a shallow clone: the build number needs the whole history (git fetch --unshallow)" >&2
    exit 1
fi
build_pr="${TP_PR_NUMBER:-0}"
if [[ "${build_pr}" -gt 0 ]]; then
    build_number="$(git -C "${root}" rev-list --count --first-parent HEAD^1)"
    build_commit="$(git -C "${root}" rev-parse --short "${TP_PR_HEAD:?TP_PR_HEAD: the PR head commit}")"
else
    build_number="$(git -C "${root}" rev-list --count --first-parent HEAD)"
    build_commit="$(git -C "${root}" rev-parse --short HEAD)"
fi
readonly build_pr build_number build_commit
printf '[build]\nnumber=%d\ncommit="%s"\npr=%d\n' "${build_number}" "${build_commit}" \
    "${build_pr}" >"${project}/build_info.cfg"
echo "build ${build_number} (${build_commit}), PR ${build_pr}"

# Exports one preset to `path`, as a debug export unless given another
# export option (and more after it); Godot may exit 0 after an error, so
# the file is checked too.
export_preset() {
    local preset="$1" path="$2"
    shift 2
    local options=("${@:---export-debug}")
    mkdir -p "$(dirname "${path}")"
    rm -f "${path}"
    timeout "${timeout_s}" "${godot}" --headless --path "${project}" \
        "${options[@]}" "${preset}" "${path}" 2>&1 | grep -v 'savepack | Storing File' || true
    if [[ ! -s "${path}" ]]; then
        echo "the ${preset} export made no ${path}" >&2
        exit 1
    fi
    echo "exported ${preset}: ${path}"
}

if [[ "${play}" == true ]]; then
    # The build's number as the version code, in the presets file for as long
    # as the export takes: Godot reads it from there only. The debug APK
    # keeps 1, so that any build installs over any other.
    presets="${project}/export_presets.cfg"
    sed -i -E "/^name=\"Android Play\"/,/^\[preset\.[0-9]+\]/ s|^version/code=.*|version/code=${build_number}|" "${presets}"
    export_preset "Android Play" "${bundle}" --install-android-build-template --export-release
    "${root}/scripts/check_play_bundle.py" "${bundle}" --version-code "${build_number}" \
        --data "${project}/data" --ads "${with_ads}"
    exit 0
fi

# The data files every export must carry: the repository's own, as the
# project's copy may be an old one.
mapfile -t data_files < <(cd "${root}" && find data -name '*.toml')
if [[ "${#data_files[@]}" -eq 0 ]]; then
    echo "no data files in ${root}/data" >&2
    exit 1
fi
# And the sponsors' list, a file Godot packs only because the presets name it.
data_files+=(assets/sponsors/sponsors.cfg)

aapt2="$(find "${ANDROID_HOME}/build-tools" -name aapt2 2>/dev/null | sort -V | tail -1 || true)"
readonly aapt2
if [[ ! -x "${aapt2}" ]]; then
    echo "no aapt2 in ${ANDROID_HOME}/build-tools: install the build-tools (36.1.0)" >&2
    exit 1
fi
# A half-made export can still be a file: an APK must carry the game's own
# link (tools/godot/app_link), the extension's
# libraries given after its path, every data file, the licences that ask to
# go with every copy, and the privacy policy.
check_apk() {
    local apk="$1" library licence file files manifest
    shift
    manifest="$("${aapt2}" dump xmltree --file AndroidManifest.xml "${apk}")"
    for file in 'scheme.*"tractorpulling"' 'host.*"sign-in"'; do
        if ! grep -q "${file}" <<<"${manifest}"; then
            echo "${apk##*/} has no link of the game's own: nobody comes back signed in" >&2
            exit 1
        fi
    done
    files="$(unzip -l "${apk}")"
    for library in "$@"; do
        if ! grep -q " lib/${library}\$" <<<"${files}"; then
            echo "${apk##*/} has no ${library}" >&2
            exit 1
        fi
    done
    for file in "${data_files[@]}"; do
        if ! grep -q " assets/${file}\$" <<<"${files}"; then
            echo "${apk##*/} has no ${file}" >&2
            exit 1
        fi
    done
    for licence in assets/sounds licences; do
        for file in "${project}/${licence}"/{LICENSE,PRIVACY}*.txt; do
            [[ -f "${file}" ]] || continue
            if ! grep -q " assets/${licence}/${file##*/}\$" <<<"${files}"; then
                echo "${apk##*/} has no ${file##*/}" >&2
                exit 1
            fi
        done
    done
}

export_preset Android "${output}/tractor_pulling.apk" --install-android-build-template --export-debug
check_apk "${output}/tractor_pulling.apk" \
    arm64-v8a/libtp_godot.android.template_debug.arm64.so \
    x86_64/libtp_godot.android.template_debug.x86_64.so
export_preset "Android Release" "${output}/tractor_pulling_release.apk" --export-release
check_apk "${output}/tractor_pulling_release.apk" \
    arm64-v8a/libtp_godot.android.template_release.arm64.so
export_preset "Windows Desktop" "${output}/windows/TractorPulling.exe"
if [[ ! -f "${output}/windows/libtp_godot.windows.template_debug.x86_64.dll" ]]; then
    echo "the Windows export has no extension DLL next to it" >&2
    exit 1
fi
export_preset Web "${output}/web/index.html" --export-release
if [[ ! -f "${output}/web/libtp_godot.web.template_release.wasm32.nothreads.wasm" ]]; then
    echo "the web export has no extension next to it" >&2
    exit 1
fi
# The privacy policy's public page, at the game's address + privacy.html.
"${root}/scripts/privacy_page.py" "${output}/web/privacy.html"
# Signing in on a phone passes by here, and how to delete an account.
cp "${root}"/web/*.html "${output}/web/"
# The two carry the licences and the data files too: a pack names its files
# in plain text.
for file in "${project}"/assets/sounds/LICENSE*.txt "${project}"/licences/*.txt \
    "${data_files[@]/#/${project}/}"; do
    for pack in "${output}/windows/TractorPulling.exe" "${output}/web/index.pck"; do
        if ! grep -qaF "${file#"${project}/"}" "${pack}"; then
            echo "${pack##*/} has no ${file#"${project}/"}" >&2
            exit 1
        fi
    done
done
