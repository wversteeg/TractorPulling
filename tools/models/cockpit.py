"""What the driver sits at, built in Blender (bpy): a farm tractor's sprung
seat and a pulling tractor's high-backed bucket, their steering wheels, the
dashboard's panel round its two gauges and the column a farm tractor's
stands on. The dials, their ticks and needles are the game's: the engine
sets them. Each is written as .blend and a preview to art/models/, and
.glb to app/godot/assets/models/.

Run from the repository root: python tools/models/cockpit.py [name ...]

Sizes in metres; x forward, y left, z up. Material slots by name, for the
game to paint: frame, vinyl, piping, iron, chrome, amber, aluminium.
"""
import math
import sys

import bpy

from parts import (aluminium, amber, arc, box, chrome, cylinder, export, frame, iron, join,
                   lathe, material, prism, reset, sheet, socket_box, tube)

# The parts keep their size in the game: it fits this box to itself.
UNIT_M = 0.1
# The steering wheel's rim (TractorView.WHEEL_RADIUS_M) and its tube.
WHEEL_M = 0.18
RIM_TUBE_M = 0.019
# A pulling tractor's a little thinner, so its mark stays under the driver's
# line to the dials.
RACING_TUBE_M = 0.0172
MARK_M = 0.0196
# The dashboard's panel, across and up, and its gauges (GAUGE_RADIUS_M).
DASH_M = (0.5, 0.2)
GAUGE_M = 0.06
GAUGE_OUT_M = 0.1


def vinyl():
    return material("vinyl", (0.035, 0.035, 0.04), 0.6)


def piping():
    return material("piping", (0.8, 0.79, 0.75), 0.5)


def unit() -> None:
    socket_box((-UNIT_M, -UNIT_M, -UNIT_M), (UNIT_M, UNIT_M, UNIT_M))


def pedestal() -> None:
    """From under the cushion down to the cab's floor."""
    box("plate", (0.0, 0.0, -0.06), (0.36, 0.34, 0.02), iron(), 0.004, 1)
    # The bellows over the spring.
    lathe("bellows", [(0.0, -0.075), (0.11, -0.075), (0.13, -0.09), (0.11, -0.105),
                      (0.13, -0.125), (0.11, -0.145), (0.13, -0.165), (0.11, -0.185), (0.13, -0.2),
                      (0.13, -0.215), (0.0, -0.215)], frame(), 20)
    bellows = bpy.context.scene.objects["bellows"]
    # Turned round the y axis; stood up here.
    bellows.rotation_euler = (math.pi / 2.0, 0.0, 0.0)
    box("foot", (0.0, 0.0, -0.235), (0.34, 0.34, 0.04), iron(), 0.004, 1)


def cushion(name: str, at: tuple, size: tuple) -> None:
    box(name, at, size, vinyl(), 0.03, 3)


def farm_seat() -> None:
    """0 the cushion's middle, its top 0.05 up; the back 0.22 behind."""
    cushion("base", (0.0, 0.0, 0.0), (0.45, 0.45, 0.1))
    for y in (-0.075, 0.075):
        tube("piping", [(-0.18, y, 0.05), (0.19, y, 0.05)], 0.004, piping(), 6)
    cushion("back", (-0.225, 0.0, 0.25), (0.08, 0.45, 0.34))
    box("shell", (-0.262, 0.0, 0.24), (0.02, 0.4, 0.3), frame(), 0.008, 1)
    for side in (-1.0, 1.0):
        tube("stay", [(-0.05, side * 0.17, -0.055), (-0.262, side * 0.17, -0.04),
                      (-0.275, side * 0.17, 0.02), (-0.275, side * 0.17, 0.3)], 0.013, frame(), 8)
    # The lever it slides with.
    tube("lever", [(0.1, 0.16, -0.06), (0.2, 0.2, -0.06), (0.24, 0.23, -0.04)], 0.007, chrome(), 8)
    pedestal()
    join("seat")
    unit()
    export("seat_farm", (1.2, -1.1, 0.7), (-0.05, 0.0, 0.1))


def racing_seat() -> None:
    """The same places as the farm seat's, a shell up behind the shoulders
    with wings round the ribs, harness slots and the straps' ends."""
    cushion("base", (0.0, 0.0, 0.0), (0.45, 0.4, 0.1))
    # The shell from the front: narrow at the hips, wide at the shoulders,
    # a round head.
    outline = [(0.19, -0.04), (0.215, 0.1), (0.225, 0.38), (0.21, 0.46), (0.15, 0.52), (0.13, 0.64),
               (0.09, 0.69)]
    outline += [(-y, z) for y, z in reversed(outline)]
    prism("shell", outline, -0.285, -0.262, frame(), "x")
    cushion("pad", (-0.245, 0.0, 0.24), (0.04, 0.3, 0.4))
    cushion("head", (-0.247, 0.0, 0.59), (0.04, 0.2, 0.13))
    for side in (-1.0, 1.0):
        # The wing: out of the shell and round, deeper low down.
        rows = []
        for z, deep, y in ((-0.045, 0.26, 0.205), (0.08, 0.2, 0.216), (0.28, 0.14, 0.226),
                           (0.42, 0.1, 0.222), (0.47, 0.03, 0.208)):
            rows.append([(-0.27, side * y, z), (-0.27 + 0.6 * deep, side * (y + 0.008), z),
                         (-0.27 + deep, side * (y - 0.002), z)])
        sheet("wing", rows, 0.018, frame())
        box("hip", (0.02, side * 0.216, 0.01), (0.4, 0.022, 0.13), frame(), 0.008, 1)
        box("slot", (-0.2605, side * 0.075, 0.485), (0.006, 0.055, 0.02), iron(), 0.0)
        # The shoulder straps, out of their slots.
        box("strap", (-0.222, side * 0.075, 0.45), (0.006, 0.045, 0.07), piping(), 0.0)
    pedestal()
    join("seat")
    unit()
    export("seat_racing", (1.3, -1.1, 0.8), (-0.05, 0.0, 0.2))


def ring(name: str, radius_m: float, tube_m: float, sides: int = 10, steps: int = 32) -> None:
    """The wheel's rim, a closed ring round z."""
    bpy.ops.mesh.primitive_torus_add(major_radius=radius_m, minor_radius=tube_m,
                                     major_segments=steps, minor_segments=sides)
    obj = bpy.context.object
    obj.name = name
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(frame())


def farm_wheel() -> None:
    """Round z, a T of spokes: two across, one back to the driver, down to
    a hub a little under the rim."""
    ring("rim", WHEEL_M, RIM_TUBE_M)
    for a in (math.pi / 2.0, -math.pi / 2.0, math.pi):
        c, s = math.cos(a), math.sin(a)
        for off in (-0.012, 0.012):
            tube("spoke", [(0.02 * c - off * s, 0.02 * s + off * c, -0.018),
                           (0.09 * c - off * s, 0.09 * s + off * c, -0.014),
                           (0.172 * c - 1.6 * off * s, 0.172 * s + 1.6 * off * c, 0.0)], 0.006,
                 chrome(), 8)
    cylinder("hub", (0.0, 0.0, -0.018), 0.045, 0.036, frame(), "z", 20)
    cylinder("cap", (0.0, 0.0, 0.002), 0.03, 0.012, chrome(), "z", 20)
    join("wheel")
    unit()
    export("wheel_farm", (-0.45, -0.3, 0.45), (0.0, 0.0, 0.0))


def racing_wheel() -> None:
    """A pulling tractor's: flat drilled spokes, a quick release under the
    hub and a mark on the rim's top."""
    ring("rim", WHEEL_M, RACING_TUBE_M)
    for a in (math.pi / 2.0, -math.pi / 2.0, math.pi):
        spoke = box("spoke", (0.095 * math.cos(a), 0.095 * math.sin(a), -0.006),
                    (0.15, 0.042, 0.006), aluminium(), 0.002, 1)
        spoke.rotation_euler = (0.0, 0.0, a)
        for r, hole in ((0.075, 0.012), (0.107, 0.0095), (0.135, 0.007)):
            cylinder("hole", (r * math.cos(a), r * math.sin(a), -0.006), hole, 0.0066, frame(),
                     "z", 12)
    cylinder("plate", (0.0, 0.0, -0.005), 0.05, 0.01, aluminium(), "z", 24)
    cylinder("release", (0.0, 0.0, -0.028), 0.034, 0.04, chrome(), "z", 20)
    cylinder("button", (0.0, 0.0, 0.003), 0.024, 0.012, frame(), "z", 20)
    for i in range(6):
        a = math.pi * (i + 0.5) / 3.0
        cylinder("bolt", (0.038 * math.cos(a), 0.038 * math.sin(a), 0.002), 0.005, 0.006, chrome(),
                 "z", 6)
    tube("mark", arc((0.0, 0.0, 0.0), WHEEL_M, -0.05, 0.05, 4, "xy"), MARK_M, amber(), 10)
    join("wheel")
    unit()
    export("wheel_racing", (-0.45, -0.3, 0.45), (0.0, 0.0, 0.0))


def corners(half_y: float, half_z: float, cut: float, steps: int = 4) -> list:
    """A rectangle's outline (y, z) with its corners rounded."""
    out = []
    for i, (sy, sz) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for k in range(steps + 1):
            a = math.pi / 2.0 * (i + k / steps)
            out.append((sy * (half_y - cut) + cut * math.cos(a),
                        sz * (half_z - cut) + cut * math.sin(a)))
    return out


def dashboard() -> None:
    """0 the panel's middle, its face 0.03 towards the driver (-x): a hood
    over the top, a chrome bezel for each dial, a lamp each side, the key
    and a row of switches."""
    y, z = DASH_M[0] / 2.0, DASH_M[1] / 2.0
    prism("board", corners(y, z, 0.03), -0.03, 0.03, frame(), "x")
    prism("back", corners(y - 0.03, z - 0.02, 0.03), 0.025, 0.07, frame(), "x")
    # The hood's edge stands out over the gauges, against the sun.
    rows = [[(x, across, up) for across, up in ((-y, 0.055), (-y + 0.01, 0.088), (-y + 0.05, 0.106),
                                                (0.0, 0.109), (y - 0.05, 0.106), (y - 0.01, 0.088),
                                                (y, 0.055))] for x in (-0.055, 0.0, 0.08)]
    sheet("hood", rows, 0.009, vinyl())
    for side in (-1.0, 1.0):
        out = side * GAUGE_OUT_M
        tube("bezel", arc((-0.034, out, 0.0), GAUGE_M + 0.007, 0.0, 2.0 * math.pi, 28), 0.0075,
             chrome(), 8)
        cylinder("lamp_ring", (-0.031, side * 0.21, 0.05), 0.018, 0.01, chrome(), "x", 14)
        cylinder("lamp", (-0.034, side * 0.21, 0.05), 0.013, 0.014, amber(), "x", 14)
        for i, up in enumerate((0.005, -0.045)):
            cylinder("collar", (-0.031, side * 0.21, up), 0.012, 0.01, chrome(), "x", 10)
            tube("switch", [(-0.03, side * 0.21, up),
                            (-0.052, side * 0.21, up + (0.012 if i == 0 else -0.012))], 0.0045,
                 chrome(), 8)
    cylinder("key_ring", (-0.032, 0.0, -0.05), 0.015, 0.012, chrome(), "x", 16)
    box("key", (-0.046, 0.0, -0.05), (0.022, 0.006, 0.02), iron(), 0.0)
    cylinder("small_ring", (-0.031, 0.0, 0.04), 0.013, 0.01, chrome(), "x", 14)
    cylinder("small_lamp", (-0.034, 0.0, 0.04), 0.009, 0.014, amber(), "x", 12)
    join("dashboard")
    unit()
    export("dashboard", (-0.75, -0.3, 0.25), (0.0, 0.0, 0.0))


def dash_column() -> None:
    """The column under it, 1 m high for the game to fit, 0.34 wide and
    0.14 deep: narrower at the floor, a panel in its face, a louvre a side."""
    prism("column", [(-0.12, -0.5), (0.12, -0.5), (0.17, 0.3), (0.17, 0.5), (-0.17, 0.5),
                     (-0.17, 0.3)], -0.055, 0.07, frame(), "x")
    prism("cover", [(-0.09, -0.4), (0.09, -0.4), (0.13, 0.25), (-0.13, 0.25)], -0.066, -0.05,
          iron(), "x")
    for y, z in ((-0.078, -0.37), (0.078, -0.37), (-0.112, 0.21), (0.112, 0.21)):
        cylinder("screw", (-0.067, y, z), 0.007, 0.006, chrome(), "x", 8)
    for i in range(4):
        box("louvre", (-0.067, 0.0, -0.18 + 0.06 * i), (0.008, 0.12, 0.02), frame(), 0.0)
    box("foot", (0.0, 0.0, -0.49), (0.14, 0.3, 0.02), iron(), 0.0)
    join("column")
    socket_box((-0.07, -0.17, -0.5), (0.07, 0.17, 0.5))
    export("dash_column", (-1.8, -0.9, 0.5), (0.0, 0.0, 0.0))


def main() -> None:
    builds = {"seat_farm": farm_seat, "seat_racing": racing_seat, "wheel_farm": farm_wheel,
              "wheel_racing": racing_wheel, "dashboard": dashboard, "dash_column": dash_column}
    for name in sys.argv[1:] or builds:
        reset()
        builds[name]()


if __name__ == "__main__":
    main()
