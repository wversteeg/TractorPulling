"""The Pro Stock's sound: a turbo diesel six of 8 litres, one big turbo, one stack.

The firing's note stands clear of the roar, two octaves of it, as measured on
two on-board videos of a Pro Stock (revved at the line, and its pull), over a
diesel's knock.

Run: python tools/sounds/pro_stock.py  (numpy and scipy, requirements.txt)
Writes app/godot/assets/sounds/pro_stock/*.wav (engine_model.py).
"""

import numpy as np

from engine_model import Engine, make

PRO_STOCK = Engine(
    folder="pro_stock",
    states={
        "shut": (0.0, 1.0, (1350, 2300, 3600, 5400)),
        "open": (1.0, 1.5, (1350, 2700, 5400)),
        "boost": (1.0, 5.5, (2000, 3000, 4000, 5400)),
    },
    full_charge=7.0,
    top_rpm=5400.0,
    stacks_m=(1.45, 1.45),  # one stack, heard on both sides
    steepening_s=0.26e-3,
    jet=1.4,
    load_bias=0.6,
    load_strength_spread=0.4,
    load_timing_spread=0.07,
    steady_flow=0.3,
    low_roar=1.0,
    late_echo=0.4,
    # The pull and idling, both on board.
    pull_db=np.array([-25, -17.5, -9.2, -2.8, -11, -14.5, -11.3, -8.8, -16, -32.5]),
    idle_db=np.array([-22, -5.5, -3, -12, -11.5, -13, -16, -22, -29, -45]),
    softer_db=np.array([0, 3, 4, 1, 1, 0, -3, -7, -8, -8]),
    soft_rpm=(2300, 5400),
    drive=0.42,
    idle_level_db=-11,
    whistle_db=-20,
    knock=(0.35, 0.5),
)

if __name__ == "__main__":
    make(PRO_STOCK)
