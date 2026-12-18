"""A Pro Stock's roll cage, built in Blender (bpy), after the owner's
photos: a main hoop behind the seat and a front hoop as tall at the dash,
both upright with big rounded corners, joined by three bars over the flat
top (clear over the helmet, so nothing crosses the driver's view); a bar
and a diagonal down each side, a grid of upright bars behind the driver's
back, and stays from the main hoop's top corners back down to the
fenders. Thick tube, as the real ones. Written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/roll_cage.py

Sizes in metres; x forward (the main hoop's feet at x = 0), y left, z up
from the floor. Material slot by name, for the game to paint: cage
(black, chrome or the body's paint, per model).
"""
import math

from parts import arc, cage, export, reset, socket, tube

# The cage [m]: from the main hoop to the front hoop, its width and
# height; the hoops' corner radius; the stays' reach back and how high
# they meet the fenders; the tube's radius (a 60 mm tube, drawn as thick
# as it looks from the grandstand).
LENGTH_M = 1.0
WIDTH_M = 0.8
HEIGHT_M = 1.42
CORNER_M = 0.2
STAY_BACK_M = 0.45
STAY_DOWN_TO = 0.3
TUBE_M = 0.03
# The side bar's height (a share of the cage's); the bars behind the back,
# across from one side to the other, down to the crossbar at BACK_GRID_TO.
SIDE_BAR_AT = 0.55
BACK_BARS = (-0.5, -0.17, 0.17, 0.5)
BACK_GRID_TO = 0.45


def hoop(x: float) -> list:
    """A hoop's points, foot to foot: up its left leg, round its top
    corners and down the right one."""
    half = WIDTH_M / 2.0
    points = [(x, half, 0.0)]
    points += arc((x, half - CORNER_M, HEIGHT_M - CORNER_M), CORNER_M, 0.0, math.pi / 2.0, 8)
    points += arc((x, -half + CORNER_M, HEIGHT_M - CORNER_M), CORNER_M, math.pi / 2.0, math.pi, 8)
    points.append((x, -half, 0.0))
    return points


def build() -> None:
    half = WIDTH_M / 2.0
    tube("main_hoop", hoop(0.0), TUBE_M, cage())
    tube("front_hoop", hoop(LENGTH_M), TUBE_M, cage())
    # Over the flat top: at its middle and where the corners start.
    for y in (-(half - CORNER_M), 0.0, half - CORNER_M):
        tube("top_bar", [(0.0, y, HEIGHT_M), (LENGTH_M, y, HEIGHT_M)], TUBE_M, cage())
    for side in (-1.0, 1.0):
        y = side * half
        z = HEIGHT_M * SIDE_BAR_AT
        tube("side_bar", [(0.0, y, z), (LENGTH_M, y, z)], TUBE_M, cage())
        tube("side_diagonal", [(0.0, y, z), (LENGTH_M, y, 0.05)], TUBE_M * 0.85, cage())
        # A stay from the main hoop's top corner back down to the fender.
        top = (0.0, side * (half - 0.04), HEIGHT_M - CORNER_M * 0.4)
        tube("stay", [top, (-STAY_BACK_M, side * (half - 0.04), HEIGHT_M * STAY_DOWN_TO)],
             TUBE_M, cage())
    # Behind the driver's back: a crossbar and upright bars up to the top.
    low = HEIGHT_M * BACK_GRID_TO
    tube("back_crossbar", [(0.0, half, low), (0.0, -half, low)], TUBE_M, cage())
    for share in BACK_BARS:
        y = share * half
        top_z = HEIGHT_M if abs(y) <= half - CORNER_M else (
            HEIGHT_M - CORNER_M + math.sqrt(max(0.0, CORNER_M ** 2
                                                - (abs(y) - (half - CORNER_M)) ** 2)))
        tube("back_bar", [(0.0, y, low), (0.0, y, top_z)], TUBE_M * 0.8, cage())


def main() -> None:
    reset()
    build()
    socket("socket_floor", (0.0, 0.0, 0.0))
    export("roll_cage", (LENGTH_M + 2.4, -2.6, 1.9), (LENGTH_M / 2.0, 0.0, 0.7))


if __name__ == "__main__":
    main()
