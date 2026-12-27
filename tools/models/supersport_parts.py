"""The Supersport classes' own parts, built in Blender (bpy), after the
owner's photos of real ones, no makes' badges: a squared rear fender with a
flat top, the round lamps on a fender's front, a cage of three hoops with
flat tops and its rails running out behind it, the ribbed suitcase weight
and the round one with a flat edge, and the arm the weights ahead of the
rear wheels hang on. Each is written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/supersport_parts.py

Sizes in metres; x forward, y left, z up. Material slots by name, for the
game to paint: paint_main, frame, lamp, tail_lamp, chrome, stainless, cage,
weight.
"""
import math

import bpy

from parts import (box, cage, chrome, cylinder, export, frame, join, lamp, material, paint,
                   prism, reset, sheet, socket, socket_box, stainless, tail_lamp, tube)
# The tire the fender is made over, as the molded one.
from rear_fender import INNER_DECK_M, INNER_PAST_M, TIRE_WIDTH_M

# The squared fender from the side, back to front, as (x, z) from the axle:
# a short slope, the flat top, the long slope ahead of the tire and its foot.
# The game copies the first two (TractorView, the plate behind the seat).
FENDER_PATH = ((-0.66, 0.72), (-0.42, 0.93), (0.3, 0.95), (0.72, 0.62), (0.86, 0.3))
# The share of the tire's width it covers, at its back and at its foot, and
# how far its edge folds down and its wall reaches below its top [m].
COVER_BACK = 0.66
COVER_FOOT = 0.34
LIP_M = 0.05
WALL_M = 0.3
SHEET_M = 0.014


def fender() -> None:
    """The right-hand one, its wall to the left (+y); the axle at 0."""
    deck = TIRE_WIDTH_M / 2.0 + INNER_PAST_M + INNER_DECK_M
    inner = TIRE_WIDTH_M / 2.0 + INNER_PAST_M
    rows = []
    # The bends a little rounded: each corner cut by two points.
    path = [FENDER_PATH[0]]
    for before, at, after in zip(FENDER_PATH, FENDER_PATH[1:], FENDER_PATH[2:]):
        for other in (before, after):
            run = math.dist(at, other)
            path.append(tuple(a + (b - a) * 0.025 / run for a, b in zip(at, other)))
    path.append(FENDER_PATH[-1])
    for x, z in path:
        r = math.hypot(x, z)
        along = (x - path[0][0]) / (path[-1][0] - path[0][0])
        cover = COVER_BACK + (COVER_FOOT - COVER_BACK) * along
        outer = inner - TIRE_WIDTH_M * cover
        rows.append([(x - x / r * LIP_M, outer, z - z / r * LIP_M), (x, outer, z),
                     (x, deck, z)])
    sheet("top", rows, SHEET_M, paint(), smooth=False)
    sheet("wall", [[(x, deck - SHEET_M / 2.0, z), (x * low, deck - SHEET_M / 2.0, z * low)]
                   for x, z in path for low in [1.0 - WALL_M / math.hypot(x, z)]], SHEET_M,
          paint(), smooth=False)
    x, z = path[0]
    box("tail", (x - 0.012, inner - 0.12, z - 0.012), (0.04, 0.16, 0.06), frame(), 0.008, 1)
    box("tail_lens", (x - 0.034, inner - 0.12, z - 0.012), (0.012, 0.14, 0.044), tail_lamp(),
        0.004, 1)
    join("fender")
    socket("socket_axle", (0.0, 0.0, 0.0))
    export("ss_fender", (2.6, -2.4, 1.7), (0.1, 0.0, 0.6))


def fender_lamps() -> None:
    """Two round lamps side by side in a dark pod, looking forward, x = 0
    its back, y = 0 between them."""
    box("pod", (0.03, 0.0, 0.0), (0.06, 0.3, 0.15), frame(), 0.03, 3)
    for side in (-1.0, 1.0):
        cylinder("shell", (0.06, side * 0.075, 0.0), 0.066, 0.05, frame(), "x", 24)
        cylinder("bezel", (0.082, side * 0.075, 0.0), 0.066, 0.012, chrome(), "x", 24)
        cylinder("lens", (0.09, side * 0.075, 0.0), 0.054, 0.012, lamp(), "x", 24)
    join("lamps")
    socket_box((0.0, -0.15, -0.075), (0.1, 0.15, 0.075))
    export("ss_fender_lamps", (1.0, -0.5, 0.3), (0.04, 0.0, 0.0))


def open_cage() -> None:
    """The cage, in the Pro Stock's cage's box (roll_cage.py), so that the
    game fits either: three hoops, their sides leaning in to flat tops, the
    front one raked back, bars over the top and rails down the sides that
    run out behind the back hoop, clear above the fenders. The head rest is
    a mesh of its own: the driver looking back does not see it
    (TractorView.SEAT_LAYER)."""
    r, top, foot_half, top_half, corner = 0.028, 1.42, 0.4, 0.29, 0.14
    # Each hoop's x at the foot and at the top.
    hoops = ((0.0, 0.0), (0.38, 0.27), (0.72, 0.53))

    def half_at(z: float) -> float:
        return foot_half + (top_half - foot_half) * max(0.0, (z - 0.5) / (top - 0.5))

    def x_at(hoop: tuple, z: float) -> float:
        return hoop[0] + (hoop[1] - hoop[0]) * max(0.0, (z - 0.5) / (top - 0.5))

    for hoop in hoops:
        side = [(foot_half, 0.0), (foot_half, 0.5), (half_at(top - corner), top - corner)]
        bend = [(top_half - corner + corner * math.cos(a), top - corner + corner * math.sin(a))
                for a in [math.pi / 2.0 * i / 6 for i in range(1, 7)]]
        half = side + bend
        points = [(x_at(hoop, z), y, z) for y, z in half]
        points += [(x, -y, z) for x, y, z in reversed(points)]
        tube("hoop", points, r, cage())
    for y in (-0.13, 0.13):
        tube("top_bar", [(hoops[0][1], y, top), (hoops[-1][1], y, top)], r * 0.9, cage())
    for side in (-1.0, 1.0):
        for z, out in ((0.5, 0.0), (0.82, 0.12), (1.12, 0.12)):
            tube("rail", [(-out, side * half_at(z), z), (x_at(hoops[-1], z), side * half_at(z), z)],
                 r * 0.9, cage())
        tube("floor_rail", [(0.0, side * foot_half, 0.06), (0.72, side * foot_half, 0.06)], r,
             cage())
    def back_bar(z: float) -> bpy.types.Object:
        return tube("back_bar", [(0.0, -half_at(z), z), (0.0, half_at(z), z)], r * 0.8, cage())

    for z in (0.5, 0.82):
        back_bar(z)
    join("cage")
    join("HeadRest", [box("pad", (0.04, 0.0, 1.12), (0.05, 0.26, 0.15), frame(), 0.02, 2),
                      back_bar(1.12)])
    socket_box((-r, -foot_half - r, 0.0), (0.72 + r, foot_half + r, top + r))
    export("ss_cage", (2.7, -2.4, 1.9), (0.36, 0.0, 0.72))


def weight() -> bpy.types.Material:
    return material("weight", (0.12, 0.12, 0.13), 0.5, 0.3)


def rounded(half_x: float, half_z: float, cuts: tuple, steps: int = 4) -> list:
    """A rectangle's outline, its corners rounded by `cuts`: front top,
    back top, back bottom, front bottom."""
    out = []
    for i, cut in enumerate(cuts):
        sx = 1.0 if i in (0, 3) else -1.0
        sz = 1.0 if i in (0, 1) else -1.0
        for k in range(steps + 1):
            a = math.pi / 2.0 * (i + k / steps)
            out.append((sx * (half_x - cut) + cut * math.cos(a),
                        sz * (half_z - cut) + cut * math.sin(a)))
    return out


def weights() -> None:
    """The two weights, each 0.4 m long, 0.34 m high and 0.045 m thick,
    seen from its side; its middle at 0. Hung one against the other, their
    thick rims and thin middles read as ribs."""
    shapes = {
        # Hooked at the top, a slot to lift it by.
        "suitcase": rounded(0.2, 0.17, (0.05, 0.03, 0.06, 0.04)),
        # Round, its lower back cut flat.
        "round": [(0.2 * math.cos(a), 0.17 * math.sin(a)) for a in
                  [math.radians(-150 + 10 * i) for i in range(31)]],
    }
    for name, outline in shapes.items():
        reset()
        prism("core", [(x * 0.94, z * 0.94) for x, z in outline], -0.0225, 0.0225, weight())
        prism("rim", outline, -0.016, 0.016, weight())
        if name == "suitcase":
            for side in (-1.0, 1.0):
                box("slot", (0.0, side * 0.0225, 0.115), (0.2, 0.003, 0.04), frame(), 0.0)
                box("rib", (0.0, side * 0.0225, 0.075), (0.3, 0.006, 0.012), weight(), 0.0)
        else:
            for side in (-1.0, 1.0):
                cylinder("eye", (0.0, side * 0.0225, 0.0), 0.035, 0.004, frame(), "y", 20)
        join("weight")
        socket_box((-0.2, -0.0225, -0.17), (0.2, 0.0225, 0.17))
        export(f"ss_weight_{name}", (0.7, -0.8, 0.45), (0.0, 0.0, 0.0))


def weight_arm() -> None:
    """The arm on the left side of the frame the weights ahead of the rear
    wheel hang on: x = 0 the weights' middle, y = 0 the frame's side, z = 0
    the weights' middle. A bright plate along the frame, its holes ahead
    of them, a bar out under them with a stop at its end."""
    prism("plate", [(-0.13, -0.07), (0.6, -0.07), (0.6, 0.05), (0.56, 0.09), (-0.13, 0.09)],
          0.0, 0.008, stainless())
    for x in (0.27, 0.38, 0.49):
        cylinder("hole", (x, 0.008, 0.01), 0.04, 0.004, frame(), "y", 20)
    for x in (-0.09, 0.09):
        box("bar", (x, 0.13, -0.205), (0.05, 0.26, 0.03), frame(), 0.006, 1)
        box("drop", (x, 0.004, -0.13), (0.05, 0.008, 0.16), frame(), 0.004, 1)
    box("stop", (0.0, 0.255, -0.18), (0.26, 0.014, 0.08), stainless(), 0.004, 1)
    join("arm")
    socket_box((-0.3, 0.0, -0.22), (0.6, 0.26, 0.1))
    export("ss_weight_arm", (1.5, 1.6, 0.7), (0.15, 0.1, -0.05))


def main() -> None:
    for build in (fender, fender_lamps, open_cage):
        reset()
        build()
    weights()
    reset()
    weight_arm()


if __name__ == "__main__":
    main()
