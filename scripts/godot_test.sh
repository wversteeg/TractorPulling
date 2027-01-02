#!/usr/bin/env bash
# Plays the same two scripted runs (the easy layout, and the pro one with a
# dumped clutch and a brake) through tp_pull and through the Godot
# extension, and checks they end in the same state hashes: the
# binding passes the controls and the time to tp::session unchanged. The
# GDScript also checks the binding's edges (run_test.gd), and the pull
# scene draws the run where it is (scene_test.gd), takes the touch controls
# (touch_test.gd), plays an event's flow (flow_test.gd), sells the class's
# tractor (dealer_test.gd), sells the game without ads (shop_test.gd),
# shows an ad between events (ads_test.gd) and offers a short pull's restart
# (restart_test.gd), keeps its files in a browser (browser_copy_test.gd)
# and online (cloud_test.gd), and the old save on a full storage
# (full_storage_test.gd),
# and speaks Dutch where it fits (language_test.gd; that
# no text is missing, scripts/check_translations.py). The tests check what the scene holds, not how it is
# drawn, so they run headless, without a renderer (seconds, where a
# software renderer takes minutes); two snapshots (snapshots.gd) are drawn
# by the renderer, so the scene's shaders and drawing still run.
#
#   scripts/godot_test.sh <godot binary> [build directory, default build/godot]
#
# Build first: cmake --preset godot && cmake --build --preset godot
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
    echo "usage: $0 <godot binary> [build directory]" >&2
    exit 2
fi

readonly godot="$1"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly root
readonly build="${2:-${root}/build/godot}"
readonly project="${root}/app/godot"
cd "${root}"
# The tests read the game in English, whatever this machine speaks.
export LANG=en_US.UTF-8

# The two scripted runs, driven the same way by tp_pull and by
# app/godot/tests/run_test.gd. Their values live here only: Godot gets them
# as user arguments. The timings (neutral until 0.5 s, the launch at 3 s)
# are tp_pull's kPullSelectGear_s and kPullRevUpEnd_s.
# 4th: a dumped clutch in a taller gear bogs the farm tractor down to a
# stall, the chain pressing its rear tires down; in 4th the easy run pulls
# the full 100 m.
readonly gear=4
readonly stick=0.032        # both runs' steering control, just past the layouts' dead zone
# The pro run's right brake, with a dumped clutch. It pulls the tractor
# onto the chalk line at 38.1 s on purpose, so the run also ends in a
# disqualification: "pro result: out_of_bounds 0.0 m" is the expected end.
readonly brake_right=0.1
readonly tractor=data/tractors/farm_stock_light.toml
readonly sled=data/sleds/light_class.toml
readonly track=data/tracks/ideal_clay_sand.toml

first_hash() {
    grep -m1 'state hash' | sed 's/^ *//'
}
expected_easy="$("${build}/tools/tp_pull" run "${tractor}" "${sled}" "${track}" \
    --gear "${gear}" --easy data/controls/easy.toml --stick "${stick}" --hash -o /dev/null |
    first_hash)"
expected_pro="$("${build}/tools/tp_pull" run "${tractor}" "${sled}" "${track}" \
    --gear "${gear}" --pro data/controls/pro.toml --stick "${stick}" --dump \
    --brake-right "${brake_right}" \
    --hash -o /dev/null | first_hash)"
echo "tp_pull, easy: ${expected_easy}"
echo "tp_pull, pro:  ${expected_pro}"

# The build lists the extension in .godot/extension_list.cfg, so Godot
# loads it at startup (see app/godot/extension/CMakeLists.txt): the editor
# import, which builds the cache of the scripts' class names, is then safe.
if [[ ! -f "${project}/.godot/extension_list.cfg" ]]; then
    echo "${project}/.godot/extension_list.cfg is missing: build the godot preset first" >&2
    exit 1
fi
# Long enough for the touch test under a software renderer (about 5 min
# on a slow machine); a script that hangs still fails.
readonly timeout_s=600
timeout "${timeout_s}" "${godot}" --headless --path "${project}" --import >/dev/null 2>&1 || {
    echo "the Godot import failed" >&2
    exit 1
}

# Godot runs with a renderer where it can, as on a desktop: a GPU driver
# loads libraries of its own (Mesa's brings the system's libstdc++), which a
# headless run never sees. Under Xvfb when there is no display; headless,
# with a warning, when neither is there.
if [[ -n "${DISPLAY:-}" ]]; then
    renderer=("${godot}" --rendering-method gl_compatibility)
elif command -v xvfb-run >/dev/null; then
    renderer=(xvfb-run -a -s "-screen 0 1280x720x24" "${godot}" --rendering-method gl_compatibility)
else
    echo "warning: no display and no xvfb-run: the snapshot is left out" >&2
    renderer=()
fi

# Runs a test script in Godot and sets `output`. A script error leaves Godot
# running instead of quitting, so a timeout fails it; and GDScript abandons
# a function that hits an error and carries on, so the error is looked for.
play() {
    play_with "${godot}" --headless -- "$@"
}

# play()'s work with the Godot command line before "--", the test's after.
play_with() {
    local command=()
    while [[ "$1" != "--" ]]; do
        command+=("$1")
        shift
    done
    shift
    output="$(timeout "${timeout_s}" "${command[@]}" --path "${project}" "$@" 2>&1)" || {
        echo "${output:-}"
        echo "Godot failed or did not quit within ${timeout_s} s: $*" >&2
        exit 1
    }
    echo "${output}"
    if grep -q 'SCRIPT ERROR' <<<"${output}"; then
        echo "the Godot test script hit an error: $*" >&2
        exit 1
    fi
}

"${root}/scripts/check_translations.py"
# The pull scene: drawn where the run has it, at a fixed 60 fps.
play --fixed-fps 60 --script res://tests/scene_test.gd
# The touch controls: simulated fingers drive the scene.
play --fixed-fps 60 --script res://tests/touch_test.gd
# The privacy policy has the same headings in the game and on its web page.
page="$(mktemp)"
"${root}/scripts/privacy_page.py" "${page}"
page_headings="$(sed -nE 's|^<h[12]>(.*)</h[12]>$|\1|p' "${page}")"
rm -f "${page}"
if [[ -z "${page_headings}" ||
    "$(sed -n 's/^privacy heading: //p' <<<"${output}")" != "${page_headings}" ]]; then
    echo "the privacy policy's page has other headings than the game" >&2
    exit 1
fi
# The copies the game in a browser keeps of its files, with a stand-in browser.
play --script res://tests/browser_copy_test.gd
# The career kept online, with a stand-in for Google and Firebase.
play --fixed-fps 60 --script res://tests/cloud_test.gd
# A save with the storage full: files are cut short at 1 KiB, as there.
# shellcheck disable=SC2016  # bash -c expands it
play_with bash -c 'trap "" XFSZ; ulimit -f 1; exec "$@"' full_storage \
    "${godot}" --headless -- --script res://tests/full_storage_test.gd
# The game's flow: start screen, qualifying, pull-off, the next event.
play --fixed-fps 60 --script res://tests/flow_test.gd
# The tractor dealer on the shipped career: buying, the paint shop.
play --fixed-fps 60 --script res://tests/dealer_test.gd
# The shop, with a stand-in for Google Play.
play --fixed-fps 60 --script res://tests/shop_test.gd
# The ads between events, with a stand-in for AdMob.
play --fixed-fps 60 --script res://tests/ads_test.gd
# A whole turn, a scripted driver from the parking to the sled and back
# (15 fps: its thousands of frames).
play --fixed-fps 15 --script res://tests/turn_test.gd
# The same in a class whose tractors are towed back: the pickup, the result
# while it tows.
play --fixed-fps 15 --script res://tests/tow_test.gd
# The guide for a new player: a first launch through the first event.
play --fixed-fps 15 --script res://tests/guide_test.gd
# A pull stopped short of 30 m: the restart choice.
play --fixed-fps 30 --script res://tests/restart_test.gd
# The menus in Dutch: every text fits its place.
play --fixed-fps 60 --script res://tests/language_test.gd
# Drawn: two of the game's cameras on a pull, by the renderer.
if [[ ${#renderer[@]} -gt 0 ]]; then
    shots="$(mktemp -d)"
    trap 'rm -rf "${shots}"' EXIT
    play_with "${renderer[@]}" --fixed-fps 60 --resolution 1280x720 -- \
        --script res://tests/snapshots.gd -- res://tests/shots/cameras.cfg "${shots}" chase cab
    for shot in chase cab; do
        if [[ ! -s "${shots}/${shot}.png" ]]; then
            echo "the snapshot ${shot} was not drawn" >&2
            exit 1
        fi
    done
fi

play --script res://tests/run_test.gd -- --gear="${gear}" --stick="${stick}" \
    --brake-right="${brake_right}"
actual_easy="$(grep -m1 'easy state hash' <<<"${output}" | sed 's/^easy //' || true)"
actual_pro="$(grep -m1 'pro state hash' <<<"${output}" | sed 's/^pro //' || true)"

status=0
for layout in easy pro; do
    expected_var="expected_${layout}"
    actual_var="actual_${layout}"
    if [[ -z "${!actual_var}" ]]; then
        echo "the Godot ${layout} run printed no state hash" >&2
        status=1
    elif [[ "${!actual_var}" != "${!expected_var}" ]]; then
        echo "the Godot ${layout} run ended in a different state than tp_pull's" >&2
        status=1
    fi
done
if [[ "${status}" -eq 0 ]]; then
    echo "the same state hashes through the Godot extension"
fi
exit "${status}"
