"""A Pro Stock's roll cage, built in Blender (bpy), after the owner's
photos: a main hoop behind the seat leaning back a little, a lower front
hoop over the dash leaning back further, four bars over the top bending
from one to the other, two bars down each side and a brace across the
back hoop. Written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/.

Run from the repository root: python tools/models/roll_cage.py

Sizes in metres; x forward (the main hoop's feet at x = 0), y left, z up
from the floor. Material slot by name, for the game to paint: cage
(black, chrome or the body's paint, per model).
"""
import math

from parts import arc, cage, export, reset, socket, tube

# The cage [m]: from the main hoop's feet to the front hoop's, its width
# and height; the front hoop's height; how far each leans back at the
# top; the hoops' corner radius and the tube's radius (45 mm tube).
LENGTH_M = 1.0
WIDTH_M = 0.8
HEIGHT_M = 1.3
FRONT_HEIGHT_M = 1.05
MAIN_LEAN_M = 0.1
FRONT_LEAN_M = 0.25
CORNER_M = 0.16
TUBE_M = 0.0225
TOP_BARS = (-0.5, -0.17, 0.17, 0.5)
SIDE_BARS = (0.38, 0.62)


def hoop(x_foot: float, lean_m: float, height_m: float) -> list:
    """A hoop's points, foot to foot: up its left leg (leaning back as it
    rises), round its top corners and down the right one."""
    half = WIDTH_M / 2.0
    top_x = x_foot - lean_m
    points = [(x_foot, half, 0.0)]
    corner = arc((0.0, half - CORNER_M, height_m - CORNER_M), CORNER_M, 0.0, math.pi / 2.0, 6)
    corner += arc((0.0, -half + CORNER_M, height_m - CORNER_M), CORNER_M, math.pi / 2.0, math.pi, 6)
    for _, y, z in corner:
        points.append((x_foot - lean_m * z / height_m, y, z))
    points.append((x_foot, -half, 0.0))
    del top_x
    return points


def at_height(points: list, share_of_half: float, height_m: float) -> tuple:
    """The point on a hoop's top across at `share_of_half` of its half
    width (1 its left side), on the straight top or round its corner."""
    half = WIDTH_M / 2.0
    y = share_of_half * half
    best = min(points[1:-1], key=lambda p: abs(p[1] - y) + (0.0 if p[2] > height_m - CORNER_M
                                                            else 10.0))
    return best


def build() -> None:
    main = hoop(0.0, MAIN_LEAN_M, HEIGHT_M)
    front = hoop(LENGTH_M, FRONT_LEAN_M, FRONT_HEIGHT_M)
    tube("main_hoop", main, TUBE_M, cage())
    tube("front_hoop", front, TUBE_M, cage())
    # Over the top, bending from one hoop's top to the other's.
    for share in TOP_BARS:
        a = at_height(main, share, HEIGHT_M)
        b = at_height(front, share, FRONT_HEIGHT_M)
        mid = ((a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0, max(a[2], b[2]) + 0.04)
        tube("top_bar", [a, mid, b], TUBE_M * 0.85, cage())
    # Down each side, and a brace across the back hoop.
    half = WIDTH_M / 2.0
    for side in (-1.0, 1.0):
        for share in SIDE_BARS:
            za, zb = HEIGHT_M * share, FRONT_HEIGHT_M * share
            tube("side_bar", [(-MAIN_LEAN_M * share, side * half, za),
                              (LENGTH_M - FRONT_LEAN_M * share, side * half, zb)],
                 TUBE_M * 0.85, cage())
    tube("back_brace", [(0.0, half, 0.05), (-MAIN_LEAN_M * 0.8, -half, HEIGHT_M * 0.8)],
         TUBE_M * 0.85, cage())


def main() -> None:
    reset()
    build()
    socket("socket_floor", (0.0, 0.0, 0.0))
    export("roll_cage", (LENGTH_M + 2.4, -2.6, 1.9), (LENGTH_M / 2.0, 0.0, 0.7))


if __name__ == "__main__":
    main()
