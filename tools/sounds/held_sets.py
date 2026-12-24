"""The sounds cut from an engine held at steady speeds alone: a set a class.

The recordings were supplied by the game's owner and are not in the repository
(see app/godot/assets/sounds/README.md); the cutting itself is cut_loops.py's.

Run: python tools/sounds/held_sets.py <class> held/  (a class of HELD and its
set; numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/<class>/*.wav; app/godot/scripts/
engine_loops.gd plays them: keep the names and speeds there.
"""

import sys
from pathlib import Path

import numpy as np

from cut_loops import SOUNDS, cut_held

SEED = 4
# Each class's held speeds [rpm], by their file.
HELD = {
    "supersport_3600": {
        1000: "1_stationair_1000rpm.wav",
        1500: "2_laag_1500rpm.wav",
        2200: "3_midden_2200rpm.wav",
        2700: "4_hoog_2700rpm.wav",
        3200: "5_vol_3200rpm.wav",
    },
    "supersport_4500": {
        760: "1_stationair_760rpm.wav",
        1060: "1b_net_boven_stationair_1060rpm.wav",
        1500: "2_laag_1500rpm.wav",
        1840: "2b_optoeren_1840rpm.wav",
        2200: "3_midden_2200rpm.wav",
        2700: "4_hoog_2700rpm.wav",
        3200: "5_vol_3200rpm.wav",
    },
    "pro_stock": {
        800: "1_stationair_800rpm.wav",
        1100: "1b_net_boven_stationair_1100rpm.wav",
        1500: "2_laag_1500rpm.wav",
        2100: "2b_optoeren_2100rpm.wav",
        2900: "3_midden_2900rpm.wav",
        4000: "4_hoog_4000rpm.wav",
        5200: "5_vol_5200rpm.wav",
    },
}


def main(name, held_path):
    folder = SOUNDS / name
    folder.mkdir(exist_ok=True)
    cut_held(held_path, HELD[name], folder, np.random.default_rng(SEED))


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in HELD:
        raise SystemExit(__doc__)
    main(sys.argv[1], Path(sys.argv[2]))
