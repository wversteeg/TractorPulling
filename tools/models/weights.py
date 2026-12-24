"""The ballast a farm or Sport tractor carries, built in Blender (bpy): the
suitcase weight, the bracket on the nose a row of them hangs on, and the
flat slab bolted on behind the axle, under the belly and on a Sport
tractor's bumper. Each is written as .blend and a preview to art/models/,
and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/weights.py [name ...]

Sizes in metres; x forward, y left, z up. Material slots by name, for the
game to paint: weight, iron, chrome.
"""
import sys

import bpy

from parts import box, chrome, cylinder, export, iron, join, material, prism, reset, socket_box

# The suitcase from its side: its half length and height; the bar it hooks
# over, from its middle, and that bar's thickness.
HALF_M = 0.2
BAR_AT_M = (-0.165, 0.06)
BAR_M = 0.066
THICK_M = 0.045


def weight() -> bpy.types.Material:
    return material("weight", (0.75, 0.55, 0.05), 0.5, 0.3)


def suitcase() -> None:
    """Hooked over the bar at its back, a handle on top; its rim thinner
    than its middle, so a row of them reads one by one."""
    body = [(-0.2, -0.15), (-0.15, -0.2), (0.15, -0.2), (0.2, -0.15), (0.2, 0.06), (0.15, 0.11),
            (-0.2, 0.11), (-0.2, 0.098), (-0.128, 0.098), (-0.128, 0.022), (-0.2, 0.022)]
    prism("rim", body, -0.015, 0.015, weight())
    core = [(-0.18, -0.14), (-0.14, -0.18), (0.14, -0.18), (0.18, -0.14), (0.18, 0.05),
            (0.14, 0.09), (-0.115, 0.09), (-0.115, 0.01), (-0.18, 0.01)]
    prism("core", core, -THICK_M / 2.0, THICK_M / 2.0, weight())
    # The handle, open under it.
    prism("handle", [(-0.16, 0.1), (-0.115, 0.1), (-0.1, 0.165), (0.07, 0.165), (0.085, 0.1),
                     (0.13, 0.1), (0.105, 0.2), (-0.135, 0.2)], -0.014, 0.014, weight())
    join("weight")
    socket_box((-HALF_M, -THICK_M / 2.0, -HALF_M), (HALF_M, THICK_M / 2.0, HALF_M))
    export("weight_suitcase", (0.8, -0.8, 0.45), (0.0, 0.0, 0.0))


def bracket() -> None:
    """0 the hanging suitcases' middle: the bar, a lower one they rest
    against, and two arms back under the hood."""
    x, z = BAR_AT_M
    box("bar", (x, 0.0, z), (BAR_M, 0.66, BAR_M), iron(), 0.006, 1)
    box("rest", (-0.225, 0.0, -0.12), (0.05, 0.6, 0.06), iron(), 0.006, 1)
    for side in (-1.0, 1.0):
        prism("arm", [(x, 0.09), (x, 0.03), (-0.2, -0.15), (-0.25, -0.15), (-0.32, 0.0),
                      (-0.75, 0.0), (-0.75, 0.09)], side * 0.17 - 0.012, side * 0.17 + 0.012,
              iron())
        box("stop", (x, side * 0.325, z), (0.09, 0.014, 0.1), iron(), 0.003, 1)
        for at in (-0.36, -0.44):
            cylinder("bolt", (at, side * 0.186, 0.045), 0.012, 0.012, chrome(), "y", 6)
    join("bracket")
    socket_box((-0.1, -0.1, -0.1), (0.1, 0.1, 0.1))
    export("weight_bracket", (1.2, -1.2, 0.7), (-0.2, 0.0, 0.0))


def slab() -> None:
    """1 m across and up, for the game to fit: a flat plate, its edge
    stepped, a rib across its face and the bolts through it."""
    def cut(half: float, corner: float) -> list:
        return [(half, half - corner), (half - corner, half), (corner - half, half),
                (-half, half - corner), (-half, corner - half), (corner - half, -half),
                (half - corner, -half), (half, corner - half)]
    prism("rim", cut(0.5, 0.06), -0.3, 0.3, weight(), "x")
    prism("core", cut(0.47, 0.05), -0.5, 0.5, weight(), "x")
    for side in (-1.0, 1.0):
        for z in (-0.3, 0.3):
            cylinder("bolt", (0.0, side * 0.36, z), 0.03, 1.12, chrome(), "x", 6)
    box("rib", (0.0, 0.0, 0.0), (1.08, 0.5, 0.16), weight(), 0.0)
    join("slab")
    socket_box((-0.5, -0.5, -0.5), (0.5, 0.5, 0.5))
    export("weight_slab", (2.2, -1.8, 1.2), (0.0, 0.0, 0.0))


def main() -> None:
    builds = {"weight_suitcase": suitcase, "weight_bracket": bracket, "weight_slab": slab}
    for name in sys.argv[1:] or builds:
        reset()
        builds[name]()


if __name__ == "__main__":
    main()
