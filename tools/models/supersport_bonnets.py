"""The Supersport classes' bonnets and weight box, built in Blender (bpy),
after the owner's photos of real ones, no makes' badges: an old tractor's
upright one (a tall grille of chrome bars, ribbed panels behind it), an
eighties square one (a grille of framed windows under its lamps), a modern
one (a big round nose with a dark mask and swept lamps), an angular one
(gills in the trim, clusters of round lamps) and a low one (a band of four
lamps over flat slats) for the 4.5 t; for the 3.6 t an eighties one (a
bright panel of round lamps over a grid), a seventies one (a framed mesh
over upright bars, lamps on its sides, an air cleaner on top) and a glazed
one (dark windows in its nose and sides). Closed all round, straight down to the frame. Each
is written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/.

Run from the repository root: python tools/models/supersport_bonnets.py

Built with the Super Stock bonnets' shell (super_stock_bonnets.py), the
same size and axes. Material slots by name, for the game to paint:
paint_main, trim, grille, gloss, chrome, lamp, frame, box.
"""
import math

import bpy

from parts import (box, chrome, cylinder, export, frame, gloss, grille, join, lamp, material,
                   paint, reset, socket_box, stainless, trim, tube)
from super_stock_bonnets import (GLOSS, GRILLE, HEIGHT_M, LAMP, LENGTH_M, WIDTH_M, Panel, Shape,
                                 shell)

HALF_M = WIDTH_M / 2.0


def straight(nose_m: float, square: float, edge_m: float, fall_m: float, reach) -> Shape:
    """A bonnet with straight sides down to the frame."""
    return Shape(nose_m, square, edge_m, fall_m, 0.0, reach, foot_width_m=WIDTH_M)


def nose_x(shape: Shape, y: float, z: float) -> float:
    """How far forward the nose is, that far from its middle, that high."""
    share = min(1.0, abs(y) / HALF_M)
    a = math.acos(share ** (shape.nose_square / 2.0))
    return (LENGTH_M + shape.reach(z / HEIGHT_M) - shape.nose_m
            + shape.nose_m * math.sin(a) ** (2.0 / shape.nose_square))


def lowered(shape: Shape, x: float, z: float) -> float:
    """A height on the shell as built, with the fall to the nose."""
    return z * (1.0 - shape.fall_m / HEIGHT_M * min(1.0, x / LENGTH_M) ** 2)


def on_sides(name: str, x: float, z: float, long: float, up: float, slot,
             lean_deg: float = 0.0, proud_m: float = 0.0) -> None:
    for side in (-1.0, 1.0):
        part = box(name, (x, side * (HALF_M + proud_m), z), (long, 0.012, up), slot, 0.003, 1)
        part.rotation_euler = (0.0, math.radians(lean_deg), 0.0)


def round_lamps(shape: Shape, spots: list, radius: float) -> None:
    """Round lamps in chrome bezels on the nose, on both sides."""
    for y, z in spots:
        for side in (-1.0, 1.0):
            x = nose_x(shape, y, z)
            at = lowered(shape, x, z)
            cylinder("bezel", (x - 0.012, side * y, at), radius * 1.22, 0.04, chrome(), "x", 20)
            cylinder("lens", (x + 0.006, side * y, at), radius, 0.02, lamp(), "x", 20)


def upright() -> None:
    shape = straight(0.16, 3.2, 0.12, 0.06, lambda h: -0.05 * h ** 3)
    shape.panels = [
        Panel(GRILLE, 0.5, 0.86, nose=(0.0, 0.84), inset_m=0.03),
        # The ribbed panels behind the nose, tall as the bonnet.
        Panel(GRILLE, 0.08, 0.84, side=(1.42, 1.86), inset_m=0.02),
        Panel(GLOSS, 0.12, 0.8, side=(0.35, 1.36), inset_m=0.003)]
    shell(shape)
    for i in range(-9, 10):
        y = i * 0.049
        x = nose_x(shape, y, 0.68) - 0.012
        box("bar", (x, y, lowered(shape, x, 0.68)), (0.02, 0.018, 0.345), chrome(), 0.006, 1)
    # A chrome strip down the middle under the grille to the foot.
    box("strip", (nose_x(shape, 0.0, 0.25) + 0.003, 0.0, 0.25), (0.012, 0.03, 0.4), chrome(), 0.004,
        1)
    for i in range(9):
        on_sides("rib", 1.445 + i * 0.049, lowered(shape, 1.64, 0.46), 0.016, 0.72, frame(), 0.0,
                 -0.01)
    # A line of the trim over the dark side panel, along the bonnet.
    on_sides("line", 0.86, 0.845, 1.0, 0.022, trim())
    on_sides("name", 1.66, 0.862, 0.4, 0.03, trim(), 1.5)


def square() -> None:
    shape = straight(0.05, 8.0, 0.035, 0.1, lambda h: 0.05 * h)
    shape.panels = [
        Panel(GRILLE, 0.1, 0.72, nose=(0.0, 0.84), inset_m=0.03),
        Panel(GLOSS, 0.76, 0.92, nose=(0.0, 0.93), inset_m=0.012),
        Panel(GLOSS, 0.76, 0.92, side=(1.72, 1.99), inset_m=0.006)]
    shell(shape)
    # The grille's windows: chrome frames, three across, five up.
    lean = math.atan2(0.05, HEIGHT_M)
    for y in (-0.45, -0.155, 0.155, 0.45):
        x = nose_x(shape, 0.0, 0.41) - 0.008
        bar = box("upright", (x, y, lowered(shape, x, 0.41)), (0.028, 0.03, 0.56), chrome(), 0.006,
                  1)
        bar.rotation_euler = (0.0, lean, 0.0)
    for i in range(6):
        z = 0.12 + i * 0.116
        x = nose_x(shape, 0.0, z) - 0.008
        box("cross", (x, 0.0, lowered(shape, x, z)), (0.026, 0.92, 0.022), chrome(), 0.005, 1)
    for y in (0.4, 0.27):
        for side in (-1.0, 1.0):
            x = nose_x(shape, 0.0, 0.84)
            box("lamp", (x, side * y, lowered(shape, x, 0.84)), (0.02, 0.11, 0.1), lamp(), 0.01, 2)
    # The band in the trim along the top, and the panel's seams under it.
    on_sides("band", 0.86, 0.83, 1.66, 0.1, trim(), 1.6)
    on_sides("band_line", 0.86, 0.755, 1.66, 0.016, frame(), 1.6)
    on_sides("seam", 0.98, 0.4, 0.01, 0.62, frame())
    for i in range(7):
        on_sides("vent", 1.72, 0.2 + i * 0.06, 0.36, 0.024, grille())
    for x in (0.12, 0.86, 1.1):
        on_sides("catch", x, 0.68, 0.05, 0.03, chrome(), 0.0, 0.004)


def modern() -> None:
    shape = straight(0.56, 2.7, 0.17, 0.12,
                     lambda h: -0.26 * h ** 2.4 - 0.04 * (1.0 - min(1.0, h / 0.25)) ** 2)
    shape.panels = [
        # The mask: from the foot up the nose, back to a window each side.
        Panel(GLOSS, 0.06, 0.8, nose=(0.0, 0.62)),
        Panel(GRILLE, 0.12, 0.34, nose=(0.0, 0.5), inset_m=0.02),
        Panel(GLOSS, 0.5, 0.79, side=(1.05, 9.0), inset_m=0.004),
        Panel(GLOSS, 0.5, 0.79, nose=(0.9, 1.0), inset_m=0.004),
        Panel(LAMP, 0.54, 0.76, nose=(0.68, 0.88), inset_m=0.01)]
    shell(shape)
    round_lamps(shape, [(0.14, 0.44), (0.05, 0.44)], 0.03)
    # Stripes in the trim sweeping up along the side to the window.
    for side in (-1.0, 1.0):
        for drop in (0.0, 0.05):
            points = [(0.06, 0.16 - drop), (0.5, 0.18 - drop), (0.9, 0.25 - drop),
                      (1.25, 0.36 - drop * 0.8), (1.52, 0.47 - drop * 0.5)]
            tube("stripe", [(x, side * (HALF_M - 0.002), z) for x, z in points],
                 0.013 if drop == 0.0 else 0.008, trim(), 6)
    on_sides("name", 0.5, 0.64, 0.5, 0.06, trim())
    for i in range(4):
        on_sides("gill", 0.62 + i * 0.07, 0.4, 0.03, 0.14, grille(), -18.0)


def angular() -> None:
    shape = straight(0.3, 4.4, 0.08, 0.1,
                     lambda h: -0.16 * max(0.0, (h - 0.55) / 0.45) ** 1.6
                     - 0.05 * (1.0 - min(1.0, h / 0.35)))
    shape.panels = [
        Panel(GLOSS, 0.1, 0.86, nose=(0.0, 0.94), inset_m=0.004),
        Panel(GRILLE, 0.16, 0.5, nose=(0.0, 0.6), inset_m=0.025),
        Panel(GRILLE, 0.62, 0.78, nose=(0.3, 0.9), inset_m=0.02),
        # A dark window behind the nose.
        Panel(GLOSS, 0.42, 0.84, side=(1.24, 1.72), inset_m=0.012)]
    shell(shape)
    round_lamps(shape, [(0.24, 0.7), (0.34, 0.7), (0.43, 0.7)], 0.04)
    for z in (0.22, 0.29, 0.36, 0.43):
        x = nose_x(shape, 0.0, z) - 0.012
        box("slat", (x, 0.0, lowered(shape, x, z)), (0.02, 0.62, 0.018), frame(), 0.004, 1)
    # The trim: a slim upright blade down the nose, and two leaning blocks
    # of gills in each side.
    box("blade", (nose_x(shape, 0.0, 0.57) + 0.004, 0.0, 0.545), (0.014, 0.2, 0.03), trim(), 0.004,
        1)
    for x, z in ((0.95, 0.72), (0.62, 0.36)):
        on_sides("gills", x, z, 0.26, 0.24, trim(), -16.0, 0.002)
        for i in range(5):
            on_sides("slit", x + (i - 2) * 0.046, z, 0.016, 0.21, grille(), -16.0, 0.006)
    on_sides("name", 0.42, 0.78, 0.4, 0.09, trim())
    on_sides("crease", 0.62, 0.56, 1.2, 0.012, frame(), 2.0)


def low() -> None:
    shape = straight(0.12, 5.0, 0.055, 0.17, lambda h: -0.09 * (1.0 - h))
    shape.panels = [
        Panel(GRILLE, 0.1, 0.6, nose=(0.0, 0.86), inset_m=0.03),
        Panel(GLOSS, 0.66, 0.86, nose=(0.0, 0.95), inset_m=0.012),
        Panel(GLOSS, 0.66, 0.86, side=(0.1, 1.93), inset_m=0.003)]
    shell(shape)
    round_lamps(shape, [(0.4, 0.76), (0.27, 0.76)], 0.055)
    for i in range(8):
        z = 0.13 + i * 0.063
        x = nose_x(shape, 0.0, z) - 0.01
        box("slat", (x, 0.0, lowered(shape, x, z)), (0.024, 0.9, 0.022),
            chrome() if i % 2 else frame(), 0.005, 1)
    # Two lines of the trim in the dark band.
    for z in (0.7, 0.8):
        on_sides("line", 0.55, z, 0.9, 0.016, trim(), 0.8)
    for i in range(6):
        on_sides("louvre", 1.2 + i * 0.1, 0.36, 0.045, 0.3, grille(), -10.0)


def eighties() -> None:
    shape = straight(0.05, 8.0, 0.03, 0.07, lambda h: 0.06 * h)
    shape.panels = [
        Panel(GRILLE, 0.08, 0.68, nose=(0.0, 0.86), inset_m=0.035),
        Panel(GRILLE, 0.735, 0.955, nose=(0.0, 0.2), inset_m=0.02)]
    shell(shape)
    # The bright lamp panel over the grille, a mesh in its middle.
    top = lowered(shape, LENGTH_M, 0.845)
    x = nose_x(shape, 0.0, 0.845)
    for side in (-1.0, 1.0):
        box("lamp_panel", (x, side * 0.325, top), (0.03, 0.4, 0.2), stainless(), 0.02, 2)
        cylinder("bezel", (x + 0.012, side * 0.33, top), 0.082, 0.03, frame(), "x", 24)
        cylinder("lens", (x + 0.024, side * 0.33, top), 0.066, 0.02, lamp(), "x", 24)
    for i in range(6):
        box("mesh", (x - 0.004, 0.0, top - 0.075 + i * 0.03), (0.02, 0.25, 0.008), stainless(), 0.0)
    # The grid: two heavy uprights, thin crossbars.
    lean = math.atan2(0.06, HEIGHT_M)
    for y, wide in ((-0.455, 0.03), (-0.16, 0.05), (0.16, 0.05), (0.455, 0.03)):
        bar = box("upright", (nose_x(shape, 0.0, 0.38) - 0.01, y, lowered(shape, LENGTH_M, 0.38)),
                  (0.03, wide, 0.56), stainless(), 0.006, 1)
        bar.rotation_euler = (0.0, lean, 0.0)
    for i in range(7):
        z = 0.1 + i * 0.093
        box("cross", (nose_x(shape, 0.0, z) - 0.016, 0.0, lowered(shape, LENGTH_M, z)),
            (0.02, 0.92, 0.016), stainless(), 0.004, 1)
    # The trim: a band along the side, and the panel behind the nose.
    on_sides("band", 1.0, 0.66, 1.94, 0.12, trim(), 1.2)
    on_sides("panel", 1.76, 0.335, 0.36, 0.62, trim(), 0.0, -0.003)
    on_sides("name", 1.25, 0.66, 0.5, 0.06, frame(), 1.2, 0.003)
    on_sides("name_line", 1.25, 0.66, 0.44, 0.022, stainless(), 1.2, 0.006)
    on_sides("crease", 1.0, 0.78, 1.94, 0.01, frame(), 1.4)


def seventies() -> None:
    shape = straight(0.1, 6.0, 0.05, 0.08, lambda h: 0.05 * h)
    shape.panels = [
        Panel(GRILLE, 0.68, 0.9, nose=(0.0, 0.84), inset_m=0.02),
        Panel(GRILLE, 0.16, 0.56, nose=(0.0, 0.78), inset_m=0.03)]
    shell(shape)
    # The mesh's frame in the trim; its wires; upright bars in the paint.
    x = nose_x(shape, 0.0, 0.79)
    middle = lowered(shape, x, 0.79)
    for z in (middle - 0.1, middle + 0.1):
        box("mesh_frame", (x, 0.0, z), (0.02, 0.92, 0.024), trim(), 0.006, 1)
    for side in (-1.0, 1.0):
        box("mesh_frame", (nose_x(shape, 0.45, 0.79) + 0.002, side * 0.45, middle),
            (0.024, 0.024, 0.2), trim(), 0.006, 1)
    for i in range(5):
        box("wire", (x - 0.014, 0.0, middle - 0.06 + i * 0.03), (0.008, 0.88, 0.006), stainless(),
            0.0)
    for i in range(-10, 11):
        box("bar", (nose_x(shape, i * 0.04, 0.36) - 0.014, i * 0.04, lowered(shape, x, 0.36)),
            (0.018, 0.016, 0.375), paint(), 0.004, 1)
    # Lamps in pods on the sides, behind the nose.
    for side in (-1.0, 1.0):
        cylinder("pod", (1.86, side * (HALF_M + 0.03), 0.42), 0.075, 0.16, paint(), "x", 20)
        cylinder("lens", (1.945, side * (HALF_M + 0.03), 0.42), 0.06, 0.02, lamp(), "x", 20)
    # The lifting hood's seam, the side panel under it, catches and names.
    on_sides("seam", 1.0, 0.6, 1.94, 0.012, frame(), 1.0)
    on_sides("seam", 1.62, 0.32, 0.01, 0.54, frame())
    on_sides("seam", 0.42, 0.32, 0.01, 0.54, frame())
    for x in (0.7, 1.4):
        on_sides("catch", x, 0.61, 0.07, 0.022, chrome(), 0.0, 0.006)
    on_sides("name", 0.95, 0.75, 0.4, 0.09, frame(), 1.0)
    on_sides("name_line", 0.95, 0.75, 0.34, 0.03, stainless(), 1.0, 0.004)
    join("bonnet")
    # The air cleaner on top, a mesh drum under a lid, off to the right: the
    # driver sees the track past it.
    y = -0.36
    cleaner = [cylinder("neck", (0.5, y, HEIGHT_M + 0.01), 0.06, 0.08, frame(), "z", 18)]
    cleaner.append(cylinder("drum", (0.5, y, HEIGHT_M + 0.09), 0.105, 0.09, grille(), "z", 28))
    for i in range(3):
        cleaner.append(cylinder("wire", (0.5, y, HEIGHT_M + 0.06 + i * 0.03), 0.108, 0.006,
                                stainless(), "z", 28))
    cleaner.append(cylinder("lid", (0.5, y, HEIGHT_M + 0.145), 0.12, 0.024, frame(), "z", 28))
    join("air_cleaner", cleaner)


def glazed() -> None:
    shape = straight(0.34, 3.4, 0.14, 0.05, lambda h: -0.2 * max(0.0, h - 0.4) ** 1.7)
    shape.panels = [
        Panel(GLOSS, 0.5, 0.85, nose=(0.0, 0.72), inset_m=0.012),
        # The side window, and the scooped slits behind it.
        Panel(GLOSS, 0.26, 0.82, side=(1.2, 1.72), inset_m=0.016),
        Panel(GRILLE, 0.04, 0.12, nose=(0.0, 0.8), inset_m=0.012),
        Panel(LAMP, 0.28, 0.45, nose=(0.42, 0.66), inset_m=0.01),
        Panel(LAMP, 0.28, 0.45, nose=(0.16, 0.36), inset_m=0.01)]
    shell(shape)
    for i in range(5):
        on_sides("slit", 0.98 - i * 0.11, 0.5, 0.024, 0.42, grille(), 14.0, -0.002)
    # The trim's arcs behind the slits.
    for side in (-1.0, 1.0):
        for k in range(3):
            r = 0.3 + 0.07 * k
            tube("arc", [(0.42 - r * math.cos(a) * 0.9, side * (HALF_M - 0.004),
                          0.48 + r * math.sin(a)) for a in
                         [math.radians(-60 + 12 * i) for i in range(11)]], 0.012 - 0.002 * k,
                 trim(), 6)


# The weight box's length, its handle included [m].
BOX_LENGTH_M = 0.523


def boxed() -> bpy.types.Material:
    return material("box", (0.2, 0.2, 0.22), 0.35, 0.3)


def weight_box() -> None:
    """A big box BOX_LENGTH_M long, 1 m wide and 0.4 m high, x = 0 its back: a
    folded front with a rolled lip, ribs down its corners, a bar to lift
    it by and a towing eye."""
    box("body", (0.235, 0.0, 0.2), (0.47, 0.97, 0.4), boxed(), 0.018, 3)
    for y in (-0.47, -0.44, -0.41, 0.41, 0.44, 0.47):
        box("rib", (0.472, y, 0.2), (0.022, 0.014, 0.36), boxed(), 0.004, 1)
    box("lip", (0.468, 0.0, 0.385), (0.034, 0.97, 0.03), boxed(), 0.008, 2)
    for side in (-1.0, 1.0):
        for z in (0.1, 0.3):
            cylinder("bolt", (0.474, side * 0.34, z), 0.014, 0.016, chrome(), "x", 6)
    tube("handle", [(0.47, -0.16, 0.13), (0.51, -0.13, 0.12), (0.51, 0.13, 0.12),
                    (0.47, 0.16, 0.13)], 0.013, chrome(), 8)
    box("tray", (0.23, 0.0, 0.401), (0.36, 0.84, 0.008), gloss(), 0.0)


def main() -> None:
    for name, build in {"upright": upright, "square": square, "modern": modern,
                        "angular": angular, "low": low, "eighties": eighties,
                        "seventies": seventies, "glazed": glazed}.items():
        reset()
        build()
        if name != "seventies":
            # Joined already, its air cleaner on its own.
            join("bonnet")
        socket_box((0.0, -HALF_M, 0.0), (LENGTH_M, HALF_M, HEIGHT_M))
        export(f"bonnet_ss_{name}", (LENGTH_M + 2.0, -2.5, 1.5), (LENGTH_M * 0.5, 0.0, 0.45))
    reset()
    weight_box()
    join("weight_box")
    socket_box((0.0, -0.5, 0.0), (BOX_LENGTH_M, 0.5, 0.4))
    export("ss_weight_box", (1.9, -1.3, 1.0), (0.24, 0.0, 0.2))


if __name__ == "__main__":
    main()
