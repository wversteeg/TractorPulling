"""The Supersport 3.6 t's sound: loops cut from an engine held at steady speeds.

Supplied by the game's owner and not in the repository (see
app/godot/assets/sounds/README.md); the cutting itself is cut_loops.py's.

Run: python tools/sounds/supersport_3600.py held/  (numpy and scipy,
requirements.txt)
Writes app/godot/assets/sounds/supersport_3600/*.wav; app/godot/scripts/
engine_loops.gd plays them: keep the names and speeds there.
"""

import sys
from pathlib import Path

import numpy as np

from cut_loops import cut_held
from engine_model import SOUNDS

FOLDER = SOUNDS / "supersport_3600"
SEED = 4
# The held speeds [rpm], by their file.
HELD = {
    1000: "1_stationair_1000rpm.wav",
    1500: "2_laag_1500rpm.wav",
    2200: "3_midden_2200rpm.wav",
    2700: "4_hoog_2700rpm.wav",
    3200: "5_vol_3200rpm.wav",
}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    FOLDER.mkdir(exist_ok=True)
    cut_held(Path(sys.argv[1]), HELD, FOLDER, np.random.default_rng(SEED))
