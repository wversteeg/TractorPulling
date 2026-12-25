"""What the pickup tractor lifts a pulling tractor by, built in Blender
(bpy): the pole on its three-point linkage, a square tube back to a pin that
stands up at its end, with one brace down to it, and the hook on every
pulling tractor's nose, a flat bar out of its weight box with a hole in its
eye that the pin goes up into. Written as .blend and
a preview each to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/pickup_hitch.py

Sizes in metres; x forward, y left, z up. The pole from where the lower
links turn on the pickup tractor (the game turns it there to raise it), the
hook from the middle of its hole. Material slots by name, for the game to
paint: paint_main, steel.
"""
from parts import box, cylinder, export, lathe, material, paint, reset, socket, steel, tube

# The pole: its pin this far behind the links' turning point and this much
# below it (PickupView has both), standing this far up over the shoulder
# that carries the eye.
PIN_BEHIND_M = 2.3
PIN_BELOW_M = 0.0
PIN_UP_M = 0.12
PIN_RADIUS_M = 0.025
POLE_M = 0.1
# The linkage: the lower links' length, how far apart, and the top link's
# height over them.
LINKS_M = 0.6
LINKS_APART_M = 0.8
TOP_LINK_M = 0.5
# The brace from the top of the upright down to the pole, this far behind
# the links' turning point.
BRACE_BEHIND_M = 1.75
# The hook: its eye's radius, the hole's, the bar's width, thickness and
# length back under the nose.
EYE_RADIUS_M = 0.075
HOLE_RADIUS_M = 0.034
BAR_WIDTH_M = 0.09
BAR_THICK_M = 0.03
BAR_LENGTH_M = 0.6
RISER_M = 0.22


def pole() -> None:
    for side in (-1.0, 1.0):
        tube("lower_link", [(0.0, side * 0.3, 0.0), (-LINKS_M, side * LINKS_APART_M / 2.0, 0.0)],
             0.03, steel())
    tube("top_link", [(0.0, 0.0, TOP_LINK_M), (-LINKS_M, 0.0, TOP_LINK_M)], 0.028, steel())
    box("cross_bar", (-LINKS_M, 0.0, 0.0), (0.1, LINKS_APART_M + 0.06, 0.1), paint())
    box("upright", (-LINKS_M, 0.0, TOP_LINK_M / 2.0), (0.09, 0.1, TOP_LINK_M + 0.06), paint())
    # Straight back and a little down, its top the shoulder under the eye.
    under = BAR_THICK_M / 2.0 + POLE_M / 2.0
    end = (-PIN_BEHIND_M - 0.07, 0.0, -PIN_BELOW_M - under)
    start = (-LINKS_M, 0.0, -0.02)
    length = ((start[0] - end[0]) ** 2 + (start[2] - end[2]) ** 2) ** 0.5
    beam = box("pole", ((start[0] + end[0]) / 2.0, 0.0, (start[2] + end[2]) / 2.0),
               (length, POLE_M, POLE_M), paint())
    beam.rotation_euler = (0.0, -(start[2] - end[2]) / length, 0.0)
    tube("brace", [(-LINKS_M, 0.0, TOP_LINK_M), (-BRACE_BEHIND_M, 0.0, -PIN_BELOW_M - under)], 0.035,
         paint())
    cylinder("pin", (-PIN_BEHIND_M, 0.0, -PIN_BELOW_M + PIN_UP_M / 2.0 - 0.02), PIN_RADIUS_M,
             PIN_UP_M + 0.04, steel(), "z", 16)


def hook() -> None:
    red = material("paint_main", (0.7, 0.05, 0.04), 0.4)
    half = BAR_THICK_M / 2.0
    ring = lathe("eye", [(HOLE_RADIUS_M, half), (EYE_RADIUS_M, half), (EYE_RADIUS_M, -half),
                         (HOLE_RADIUS_M, -half), (HOLE_RADIUS_M, half)], red, 24)
    ring.rotation_euler = (1.5707963, 0.0, 0.0)
    back = HOLE_RADIUS_M + 0.015
    box("bar", (-back - BAR_LENGTH_M / 2.0, 0.0, 0.0),
        (BAR_LENGTH_M, BAR_WIDTH_M, BAR_THICK_M - 0.004), red, 0.004)
    # Up from its back end to the tractor, inside the weight box or behind
    # the weights.
    box("riser", (-back - BAR_LENGTH_M + 0.02, 0.0, RISER_M / 2.0), (0.04, BAR_WIDTH_M, RISER_M),
        red, 0.004)


def main() -> None:
    reset()
    pole()
    socket("socket_pin", (-PIN_BEHIND_M, 0.0, -PIN_BELOW_M))
    export("pickup_pole", (-3.6, -2.4, 1.4), (-1.1, 0.0, 0.05))
    reset()
    hook()
    export("pickup_hook", (0.5, -0.55, 0.45), (-0.2, 0.0, 0.0))


if __name__ == "__main__":
    main()
