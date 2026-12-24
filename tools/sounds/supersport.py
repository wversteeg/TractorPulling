"""The Supersports' sounds: loops cut from an engine held at steady speeds.

One set of recordings for each class, supplied by the game's owner and not in
the repository (see app/godot/assets/sounds/README.md); the cutting itself is
cut_loops.py's.

Run: python tools/sounds/supersport.py 3600|4500 held/  (the class's weight
[kg] and its set; numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/supersport_<class>/*.wav; app/godot/scripts/
engine_loops.gd plays them: keep the names and speeds there.
"""

import sys
from pathlib import Path

import numpy as np

from cut_loops import cut_held
from engine_model import SOUNDS

SEED = 4
# Each class's held speeds [rpm], by their file.
HELD = {
    "3600": {
        1000: "1_stationair_1000rpm.wav",
        1500: "2_laag_1500rpm.wav",
        2200: "3_midden_2200rpm.wav",
        2700: "4_hoog_2700rpm.wav",
        3200: "5_vol_3200rpm.wav",
    },
    "4500": {
        760: "1_stationair_760rpm.wav",
        1060: "1b_net_boven_stationair_1060rpm.wav",
        1500: "2_laag_1500rpm.wav",
        1840: "2b_optoeren_1840rpm.wav",
        2200: "3_midden_2200rpm.wav",
        2700: "4_hoog_2700rpm.wav",
        3200: "5_vol_3200rpm.wav",
    },
}


def main(name, held_path):
    folder = SOUNDS / f"supersport_{name}"
    folder.mkdir(exist_ok=True)
    cut_held(held_path, HELD[name], folder, np.random.default_rng(SEED))


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in HELD:
        raise SystemExit(__doc__)
    main(sys.argv[1], Path(sys.argv[2]))
