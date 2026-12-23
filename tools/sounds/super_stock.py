"""The Super Stock's sound: a six on methanol, three turbos, two open stacks.

Rough and noisy under load, hardly a tone and hardly pulsing, as measured on a
video of a Super Stock's pull; methanol burns without a diesel's knock.

Run: python tools/sounds/super_stock.py  (numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/super_stock/*.wav (engine_model.py).
"""

import numpy as np

from engine_model import Engine, make

SUPER_STOCK = Engine(
    folder="super_stock",
    states={
        "shut": (0.0, 1.0, (1500, 2400, 3840, 6000)),
        "open": (1.0, 1.6, (1500, 3000, 6000)),
        "boost": (1.0, 8.5, (1920, 3000, 4000, 6000)),
    },
    full_charge=11.0,
    top_rpm=6000.0,
    stacks_m=(1.25, 1.36),
    steepening_s=0.30e-3,
    jet=1.2,
    load_bias=1.2,
    load_strength_spread=0.4,
    load_timing_spread=0.12,
    steady_flow=1.0,
    low_roar=2.0,
    late_echo=0.6,
    # A Super Stock's pull from beside the track, and a Pro Stock idling, on
    # board.
    pull_db=np.array([-38, -24, -19, -9, -7.8, -7.8, -10.5, -8.3, -7, -24]),
    idle_db=np.array([-22, -5.5, -3, -12, -11.5, -13, -16, -22, -29, -45]),
    softer_db=np.array([0, 3, 4, 2, 0, 0, -2, -5, -8, -8]),
    soft_rpm=(2400, 6000),
    drive=0.42,
    idle_level_db=-11,
    whistle_db=-19,
)

if __name__ == "__main__":
    make(SUPER_STOCK)
