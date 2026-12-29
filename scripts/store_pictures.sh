#!/usr/bin/env bash
# Takes the store page's pictures from the game itself, into store/: the
# banner and, for each language, eight screenshots in the order they are
# shown (store/README.md). Needs the godot build and, without a display,
# xvfb-run; two at a time, a few minutes on a software renderer.
#
#   scripts/store_pictures.sh <godot binary>

set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <godot binary>" >&2
    exit 2
fi
readonly godot="$1"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly root
taken="$(mktemp -d)"
readonly taken
trap 'rm -rf "${taken}"' EXIT

draw() {
    local command=("${godot}")
    if [[ -z "${DISPLAY:-}" ]]; then
        command=(xvfb-run -a -s "-screen 0 1920x1080x24" "${godot}")
    fi
    "${command[@]}" --fixed-fps 60 --rendering-method gl_compatibility \
        --resolution 1920x1080 --path "${root}/app/godot" --script "$@" >"${taken}/log.$BASHPID" 2>&1 || {
        cat "${taken}/log.$BASHPID" >&2
        return 1
    }
}
shots() {
    draw res://tests/snapshots.gd -- res://tests/shots/store.cfg "${taken}" "$@"
}
# Waits for the two under way; `wait` alone forgets a failure.
both() {
    local job
    for job in $(jobs -p); do
        wait "${job}"
    done
}

shots feature super_stock pro_stock &
shots supersport cab_en cab_nl &
both
shots pro_en pro_nl &
(draw res://tests/store_screens.gd -- en "${taken}/en" &&
    draw res://tests/store_screens.gd -- nl "${taken}/nl") &
both

cp "${taken}/feature.jpg" "${root}/store/feature_graphic.jpg"
for language in en nl; do
    to="${root}/store/${language}/screenshots"
    mkdir -p "${to}"
    cp "${taken}/super_stock.jpg" "${to}/1_super_stock.jpg"
    cp "${taken}/cab_${language}.jpg" "${to}/2_cab.jpg"
    cp "${taken}/${language}/garage.jpg" "${to}/3_garage.jpg"
    cp "${taken}/supersport.jpg" "${to}/4_supersport.jpg"
    cp "${taken}/${language}/pit_board.jpg" "${to}/5_pit_board.jpg"
    cp "${taken}/pro_stock.jpg" "${to}/6_pro_stock.jpg"
    cp "${taken}/pro_${language}.jpg" "${to}/7_pro_controls.jpg"
    cp "${taken}/${language}/dealer.jpg" "${to}/8_dealer.jpg"
done
echo "the pictures are in ${root}/store"
