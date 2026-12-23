"""The farm tractors' hoods, built in Blender (bpy), after the makes that
pull in the Dutch Standard 3.5 t class, no make's badges: a square one (a
seventies International's), a round one (a fifties tractor's), a low flat
one (a Fiat's of around 1980), a tall one (an eighties Ford's) and a
modern sloping one. Each is written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/farm_hoods.py

Lofted as the bonnets are (parts.loft), with the grille, lamps, stripes
and vents on it. Sizes in metres; x forward from the dash, y left, z up
from the hood's bottom over the engine. The sockets mark the hood itself,
from the dash to the nose: what stands proud of it stays proud. Material
slots by name, for the game to paint: paint_main, trim, grille, frame,
chrome, lamp.
"""
import math

from parts import (box, chrome, cylinder, export, frame, grille, join, lamp, loft, paint, prism,
                   reset, socket_box, sphere, trim, tube)

LENGTH_M = 1.95
WIDTH_M = 0.62
HALF_M = WIDTH_M / 2.0
RING_POINTS = 48
PROUD_M = 0.004


def body(stations: list) -> None:
    """The hood's sheet metal: closed at the dash and at the nose."""
    loft("hood", stations, [paint()], None, RING_POINTS)


def on_sides(name: str, x: float, z: float, length: float, height: float, slot,
             half_m: float = HALF_M, tilt_rad: float = 0.0) -> None:
    """A flat panel on each side, just proud of the sheet."""
    for side in (-1.0, 1.0):
        b = box(name, (x, side * half_m, z), (length, 2.0 * PROUD_M, height), slot, 0.0)
        b.rotation_euler = (0.0, tilt_rad, 0.0)


def louvres(x0: float, z: float, count: int, height: float, half_m: float = HALF_M) -> None:
    """A row of upright pressed louvres on each side."""
    for side in (-1.0, 1.0):
        for i in range(count):
            b = box("louvre", (x0 + i * 0.055, side * half_m, z), (0.03, 0.022, height), grille(),
                    0.008, 1)
            b.rotation_euler = (0.0, math.radians(-8), 0.0)


def slats(x: float, width: float, bottom: float, top: float, count: int, slot,
          thick: float = 0.012) -> None:
    for i in range(count):
        z = bottom + (top - bottom) * (i + 0.5) / count
        box("slat", (x, 0.0, z), (0.03, width, thick), slot, 0.004, 1)


def round_lamp(x: float, y: float, z: float, radius: float) -> None:
    cylinder("bezel", (x, y, z), radius * 1.18, 0.03, chrome(), "x", 20)
    lens = sphere("lens", (x + 0.012, y, z), radius, lamp())
    lens.scale = (0.3, 1.0, 1.0)


def square_lamp(x: float, y: float, z: float, width: float, height: float) -> None:
    box("bezel", (x, y, z), (0.03, width + 0.02, height + 0.02), chrome(), 0.006, 1)
    box("lens", (x + 0.012, y, z), (0.02, width, height), lamp(), 0.006, 1)


def finish(name: str, height: float, half_m: float = HALF_M) -> None:
    join("hood")
    socket_box((0.0, -half_m, 0.0), (LENGTH_M, half_m, height))
    export(name, (4.2, -2.2, 1.3), (1.05, 0.0, 0.2), 60.0)


def square() -> None:
    """Upright and square: a lip over a deep black grille of slats with
    its lamps inside it, a band down the sides over a black louvred panel."""
    h, nose = 0.5, LENGTH_M - 0.1
    body([(0.0, HALF_M, 0.0, h, 7.0), (0.04, HALF_M, 0.0, h, 7.0), (nose, HALF_M, 0.0, h, 7.0),
          (nose + 0.002, HALF_M - 0.02, 0.0, h - 0.02, 7.0)])
    # The nose: a surround standing out round the grille, the lip on top.
    box("lip", (nose + 0.04, 0.0, h - 0.03), (0.12, WIDTH_M, 0.05), paint(), 0.018)
    for side in (-1.0, 1.0):
        box("cheek", (nose + 0.035, side * (HALF_M - 0.02), h / 2 - 0.08), (0.1, 0.04, h + 0.1),
            paint(), 0.014)
    box("grille", (nose + 0.01, 0.0, h / 2 - 0.08), (0.05, WIDTH_M - 0.07, h + 0.08), grille(),
        0.0)
    slats(nose + 0.045, WIDTH_M - 0.08, -0.1, 0.3, 11, frame())
    box("bar", (nose + 0.055, 0.0, 0.31), (0.03, WIDTH_M - 0.08, 0.018), chrome(), 0.005, 1)
    for side in (-1.0, 1.0):
        round_lamp(nose + 0.05, side * 0.175, 0.385, 0.062)
    box("post", (nose + 0.05, 0.0, 0.385), (0.03, 0.07, 0.12), frame(), 0.006, 1)
    on_sides("band", 0.94, 0.385, 1.78, 0.075, trim())
    on_sides("band_edge", 0.94, 0.335, 1.78, 0.012, frame())
    on_sides("panel", 1.38, 0.17, 0.72, 0.22, frame())
    louvres(1.1, 0.17, 11, 0.17)
    finish("farm_hood_square", h)


def front_at(station, y: float, z: float) -> float:
    """Where a nose's surface is, that far from its middle and that high:
    the frontmost cross-section reaching there."""
    x = LENGTH_M
    while x > 1.0:
        _, half, bottom, top, square_ = station(x)
        mid, up = (top + bottom) / 2, (top - bottom) / 2
        u = abs(y) / half
        if u < 1.0 and z < mid + up * (1.0 - u ** square_) ** (1 / square_):
            break
        x -= 0.003
    return x


def rounded() -> None:
    """An older tractor's: rounded all over, narrowing to a tall rounded
    nose with upright chrome bars over a dark grille; its lamps on stalks
    at its sides."""
    h, nose = 0.4675, 0.3

    def station(x: float) -> tuple:
        t = x / LENGTH_M
        half = HALF_M * (1.0 - 0.12 * t * t)
        u = max(0.0, (x - (LENGTH_M - nose)) / nose)
        top = h - 0.02 * t
        return (x, half * (1.0 - 0.45 * u ** 2.6), -0.02 - 0.08 * min(1.0, 2.0 * u),
                top - 0.13 * u ** 2.6, 2.7)

    xs = [(LENGTH_M - nose) * i / 6 for i in range(6)]
    xs += [LENGTH_M - nose + nose * math.sin(math.pi / 2 * i / 12) for i in range(13)]
    loft("hood", [station(x) for x in xs], [paint(), grille()],
         lambda x, y, z, n: 1 if x > LENGTH_M - 0.001 else 0, RING_POINTS)
    # The grille down the nose's face: a dark shield, bright bars on it.
    outline = [(-0.13, -0.08), (0.13, -0.08), (0.145, 0.2), (0.1, 0.275), (0.0, 0.295),
               (-0.1, 0.275), (-0.145, 0.2)]
    prism("shield", outline, LENGTH_M - 0.06, LENGTH_M + 0.012, grille(), "x")
    for k in range(len(outline)):
        a, b = outline[k], outline[(k + 1) % len(outline)]
        tube("surround", [(LENGTH_M + 0.012, *a), (LENGTH_M + 0.012, *b)], 0.011, chrome(), 4)
    for i in range(-3, 4):
        top = 0.28 - 0.012 * abs(i) ** 1.6
        box("bar", (LENGTH_M + 0.016, i * 0.036, (top - 0.075) / 2), (0.02, 0.012, top + 0.075),
            chrome(), 0.004, 1)
    box("crest", (LENGTH_M - 0.012, 0.0, 0.33), (0.05, 0.08, 0.045), trim(), 0.015, 2)
    # A bright strip along the top.
    box("spine", (0.8, 0.0, h - 0.008), (1.5, 0.022, 0.02), chrome(), 0.006, 1)
    for side in (-1.0, 1.0):
        cylinder("stalk", (1.62, side * 0.31, 0.27), 0.014, 0.16, frame(), "y", 8)
        pod = sphere("pod", (1.61, side * 0.385, 0.28), 0.085, chrome())
        pod.scale = (1.15, 1.0, 1.0)
        lens = sphere("lens", (1.665, side * 0.385, 0.28), 0.078, lamp())
        lens.scale = (0.72, 1.0, 1.0)
    louvres(0.95, 0.13, 8, 0.15, HALF_M - 0.012)
    on_sides("name", 0.45, 0.2, 0.42, 0.035, chrome(), HALF_M - 0.001)
    finish("farm_hood_round", h)


def low() -> None:
    """Flat and angular: a top like a table, a wide black mask leaning
    forward with oblong lamps in it, a black band down each side."""
    h, nose = 0.344, LENGTH_M - 0.12
    body([(0.0, HALF_M, 0.0, h, 12.0), (nose - 0.02, HALF_M, 0.0, h, 12.0),
          (nose + 0.03, HALF_M - 0.004, 0.02, h - 0.004, 12.0)])
    mask = box("mask", (nose + 0.045, 0.0, h / 2 - 0.06), (0.1, WIDTH_M + 0.02, h + 0.1), grille(),
               0.012)
    mask.rotation_euler = (0.0, math.radians(7), 0.0)
    box("visor", (nose + 0.055, 0.0, h - 0.008), (0.15, WIDTH_M + 0.03, 0.03), paint(), 0.01)
    for i in range(8):
        z = -0.09 + i * 0.033
        box("slat", (nose + 0.09 + (z - 0.1) * 0.12, 0.0, z), (0.03, WIDTH_M - 0.05, 0.01),
            frame(), 0.003, 1)
    for side in (-1.0, 1.0):
        square_lamp(nose + 0.108, side * 0.2, 0.235, 0.15, 0.085)
    box("name", (nose + 0.104, 0.0, 0.235), (0.02, 0.15, 0.03), chrome(), 0.004, 1)
    on_sides("band", 0.92, 0.25, 1.78, 0.09, frame())
    on_sides("line", 0.92, 0.196, 1.78, 0.012, trim())
    on_sides("mesh", 1.5, 0.095, 0.5, 0.13, grille())
    louvres(1.29, 0.095, 9, 0.11)
    box("vent", (1.35, 0.0, h), (0.4, 0.3, 0.012), grille(), 0.004, 1)
    finish("farm_hood_low", h)


def tall() -> None:
    """High and boxy: an upright nose, its grille in two halves with the
    lamps low in a panel in the trim; a step in the sides."""
    h, nose = 0.617, LENGTH_M - 0.07
    body([(0.0, HALF_M, 0.0, h, 9.0), (nose, HALF_M, 0.0, h - 0.015, 9.0),
          (nose + 0.035, HALF_M - 0.02, 0.0, h - 0.04, 8.0)])
    box("face", (nose + 0.03, 0.0, 0.2), (0.06, WIDTH_M - 0.07, 0.66), grille(), 0.012)
    for side in (-1.0, 1.0):
        for i in range(12):
            box("slat", (nose + 0.062, side * 0.135, 0.255 + i * 0.024), (0.014, 0.23, 0.009),
                chrome() if i % 4 == 0 else frame(), 0.0)
    box("post", (nose + 0.06, 0.0, 0.38), (0.03, 0.03, 0.3), chrome(), 0.006, 1)
    box("lamps", (nose + 0.055, 0.0, 0.175), (0.03, WIDTH_M - 0.09, 0.12), trim(), 0.01)
    for side in (-1.0, 1.0):
        square_lamp(nose + 0.072, side * 0.185, 0.175, 0.12, 0.08)
    slats(nose + 0.06, WIDTH_M - 0.1, -0.11, 0.09, 6, frame())
    on_sides("band", 0.9, 0.5, 1.72, 0.1, trim())
    on_sides("name", 0.55, 0.5, 0.5, 0.045, frame(), HALF_M + 0.003)
    # The side panel with its mesh, a handle to lift it off by.
    on_sides("mesh", 1.42, 0.24, 0.62, 0.3, grille())
    for i in range(6):
        on_sides("rib", 1.42, 0.12 + i * 0.048, 0.62, 0.01, paint(), HALF_M + 0.004)
    on_sides("handle", 0.92, 0.3, 0.12, 0.02, chrome(), HALF_M + 0.008)
    finish("farm_hood_tall", h)


def sloped() -> None:
    """A modern one: falling to a rounded nose with a black mask, slim
    lamps drawn back round its corners, big meshes in the sides."""
    h = 0.5325

    def station(x: float) -> tuple:
        t = x / LENGTH_M
        top = h - 0.15 * t ** 1.6
        half = HALF_M * (1.0 - 0.06 * t)
        u = max(0.0, (x - (LENGTH_M - 0.34)) / 0.34)
        curve = max(0.0, 1.0 - u ** 2.4) ** (1.0 / 2.4)
        return (x, half * (1.0 - 0.16 * u * u), -0.04 * u, 0.1 + (top - 0.1) * curve, 4.2)

    xs = [LENGTH_M * (1.0 - (1.0 - i / 26) ** 1.7) for i in range(27)]
    loft("hood", [station(x) for x in xs], [paint(), grille()],
         lambda x, y, z, n: 1 if x > LENGTH_M - 0.3 and abs(y) < 0.2 and z < 0.32
         or x > LENGTH_M - 0.02 else 0, 64)
    box("chin", (LENGTH_M - 0.07, 0.0, -0.05), (0.14, 0.5, 0.2), grille(), 0.03)
    for i in range(4):
        box("slat", (LENGTH_M + 0.002, 0.0, -0.11 + i * 0.045), (0.02, 0.42, 0.01), chrome()
            if i == 3 else frame(), 0.003, 1)

    # The lamps: a slim lens each side of the mask, drawn back round it.
    for side in (-1.0, 1.0):
        inner, outer = (0.09, 0.225), (0.235, 0.25)
        a = (front_at(station, *inner), *inner)
        b = (front_at(station, *outer), *outer)
        lens = box("lens", ((a[0] + b[0]) / 2 + 0.004, side * (a[1] + b[1]) / 2,
                            (a[2] + b[2]) / 2), (0.05, 0.16, 0.036), lamp(), 0.012, 2)
        lens.rotation_euler = (side * 0.17, 0.0, side * math.atan2(a[0] - b[0], b[1] - a[1]))
    for side in (-1.0, 1.0):
        half = station(1.25)[1]
        for i in range(5):
            b = box("mesh", (1.0 + i * 0.12, side * half, 0.2 - i * 0.008), (0.085, 0.03, 0.2),
                    grille(), 0.012, 1)
            b.rotation_euler = (0.0, math.radians(18), 0.0)
        # A stripe falling with the top.
        for x in (0.32, 0.62):
            b = box("stripe", (x, side * (station(x)[1] - 0.002), 0.36), (0.3, 0.016, 0.05),
                    trim(), 0.0)
            b.rotation_euler = (0.0, math.radians(3), 0.0)
    finish("farm_hood_sloped", h)


def main() -> None:
    for build in (square, rounded, low, tall, sloped):
        reset()
        build()


if __name__ == "__main__":
    main()
