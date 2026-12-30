#!/usr/bin/env bash
# The game's online career (CloudCareer) against Firebase's own emulator on
# this machine: signing in, keeping and finding a career, deleting the
# account, and the rules in firebase/firestore.rules that keep one player
# out of another's career. Run it after a change to either. Not in CI, which
# plays the same against a stand-in (cloud_test.gd).
#
#   scripts/firebase_test.sh <godot binary>
#
# Needs Node and Java 11 or later; fetches Firebase's tools (pinned) with
# npx, and those the emulator.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <godot binary>" >&2
    exit 2
fi
godot="$(realpath "$1")"
readonly godot
readonly tools=firebase-tools@14.27.0
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
readonly root
cd "${root}/firebase"
# A "demo-" project never reaches Firebase itself.
npx --yes "${tools}" emulators:exec --only auth,firestore --project demo-tractor-pulling \
    "timeout 120 '${godot}' --headless --path '${root}/app/godot' --script res://tests/cloud_test.gd -- --emulator"
