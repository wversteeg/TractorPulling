"""The Sport classes' hoods, built in Blender (bpy), after the owner's
photos of real ones, no make's badges: farm tractors' own hoods, on a
pulling frame. Two over an open engine: a sixties one (a flat sheet, an
upright slatted grille in the trim, its panels swept back) and a seventies
one (long and slim, a narrow dark grille). Four closed: a wedge (its nose
leaning forward), a tall boxy one, a nineties one (rounded, dark meshes
round its corners) and a modern one (a dark mask, lamps swept back, gills
in its sides). Each is written as .blend and a preview to art/models/, and
.glb to app/godot/assets/models/.

Run from the repository root: python tools/models/sport_hoods.py

Built as the farm hoods are (farm_hoods.py), as long and as wide; z up
from the top of the frame, HEIGHT_M to the hood's top at the dash.
Material slots by name, for the game to paint: paint_main, trim, grille,
frame, chrome, lamp, stainless.
"""
import math

from farm_hoods import (HALF_M, LENGTH_M, RING_POINTS, WIDTH_M, finish, on_sides, round_lamp,
                        slats, square_lamp)
from parts import (box, chrome, cylinder, frame, grille, lamp, loft, paint, prism, reset, sphere,
                   sheet, stainless, trim, tube)

HEIGHT_M = 0.7


def rounded_prism(name: str, outline: list, half_m: float, slot, bevel_m: float) -> None:
    """A body with this side view, its edges rounded."""
    body = prism(name, outline, -half_m, half_m, slot)
    edge = body.modifiers.new("round", "BEVEL")
    edge.width = bevel_m
    edge.segments = 4
    edge.limit_method = "ANGLE"
    for poly in body.data.polygons:
        poly.use_smooth = True
    body.modifiers.new("normals", "WEIGHTED_NORMAL")


def firewall(top: float) -> None:
    """Behind an open engine, up to the sheet: what the dash stands on."""
    box("firewall", (0.05, 0.0, top / 2), (0.05, WIDTH_M - 0.06, top), frame(), 0.012, 2)


def side_panel(name: str, outline: list, slot, proud_m: float = 0.004) -> None:
    for side in (-1.0, 1.0):
        prism(name, outline, side * (HALF_M - 0.03), side * (HALF_M + proud_m), slot)


def sixties() -> None:
    h, nose = HEIGHT_M, LENGTH_M - 0.16
    sheet = 0.42
    loft("sheet", [(0.0, HALF_M, sheet, h, 9.0), (nose, HALF_M, sheet, h - 0.015, 9.0),
                   (nose + 0.04, HALF_M, sheet, h - 0.015, 9.0)], [paint()], None, RING_POINTS)
    firewall(sheet + 0.02)
    # The grille's housing down to the frame, its visor over it.
    box("housing", (nose + 0.07, 0.0, 0.33), (0.16, WIDTH_M, 0.68), paint(), 0.02, 2)
    box("visor", (nose + 0.09, 0.0, h - 0.025), (0.2, WIDTH_M + 0.02, 0.05), paint(), 0.016, 2)
    box("grille", (nose + 0.155, 0.0, 0.33), (0.02, WIDTH_M - 0.05, 0.6), grille(), 0.0)
    slats(nose + 0.17, WIDTH_M - 0.24, 0.05, 0.62, 15, trim(), 0.02)
    for side in (-1.0, 1.0):
        # Two lamps, one over the other, in a panel each side.
        box("lamps", (nose + 0.165, side * 0.245, 0.33), (0.02, 0.09, 0.6), trim(), 0.006, 1)
        for z in (0.55, 0.44):
            round_lamp(nose + 0.175, side * 0.245, z, 0.04)
    box("post", (nose + 0.18, 0.0, 0.33), (0.016, 0.03, 0.6), chrome(), 0.004, 1)
    # The panels in the trim, swept back from the grille under the sheet.
    side_panel("swoosh", [(nose + 0.14, 0.02), (nose + 0.14, 0.6), (1.25, 0.6), (1.2, 0.53),
                          (1.48, 0.5), (1.6, 0.36), (1.6, 0.02)], trim())
    on_sides("name", 0.72, 0.6, 0.62, 0.055, frame(), HALF_M + 0.002)
    on_sides("name_line", 0.72, 0.6, 0.5, 0.018, trim(), HALF_M + 0.005)
    on_sides("bead", 0.62, sheet + 0.012, 1.2, 0.014, chrome())
    finish("sport_hood_sixties", h)


def seventies() -> None:
    h, nose = HEIGHT_M, LENGTH_M - 0.1
    sheet = 0.42
    # Slim, falling a little to a nose rounded in plan.
    stations = [(x, HALF_M * (1.0 - 0.1 * (x / nose) ** 2), sheet, h - 0.07 * x / nose, 5.0)
                for x in (0.0, 0.4, 0.8, 1.2, 1.5, nose - 0.1)]
    last = stations[-1]
    for i in range(1, 7):
        a = math.pi / 2 * i / 6
        stations.append((nose - 0.1 + 0.1 * math.sin(a), last[1] - 0.06 * (1.0 - math.cos(a)),
                         sheet, last[3] - 0.03 * (1.0 - math.cos(a)), 5.0))
    loft("sheet", stations, [paint()], None, RING_POINTS)
    firewall(sheet + 0.02)
    # The nose's cowl under it, down to the frame: narrower, the grille
    # upright down its middle.
    loft("cowl", [(1.42, 0.25, 0.0, 0.5, 9.0), (1.5, 0.27, 0.0, 0.52, 9.0),
                  (nose - 0.06, 0.26, 0.0, 0.52, 9.0), (nose - 0.015, 0.225, 0.0, 0.52, 9.0)],
         [paint()], None, RING_POINTS)
    box("grille", (nose - 0.005, 0.0, 0.29), (0.04, 0.25, 0.56), grille(), 0.02, 2)
    for y in (-0.08, -0.04, 0.0, 0.04, 0.08):
        box("bar", (nose + 0.018, y, 0.29), (0.012, 0.012, 0.5), frame(), 0.003, 1)
    for side in (-1.0, 1.0):
        square_lamp(nose, side * 0.175, 0.47, 0.075, 0.075)
    # A dark band with a line of the trim, along the sheet.
    for side in (-1.0, 1.0):
        for x0, x1 in ((0.12, 0.62), (0.62, 1.12), (1.12, 1.6)):
            def half(x: float) -> float:
                return HALF_M * (1.0 - 0.1 * (x / nose) ** 2)
            for name, z, up, proud, slot in (("band", 0.545, 0.06, 0.002, frame()),
                                             ("line", 0.545, 0.012, 0.004, trim())):
                b = box(name, ((x0 + x1) / 2, side * ((half(x0) + half(x1)) / 2 + proud), z),
                        (x1 - x0 + 0.004, 0.008, up), slot, 0.0)
                b.rotation_euler = (0.0, 0.0, side * math.atan2(half(x1) - half(x0), x1 - x0))
    cylinder("cap", (1.2, 0.0, h - 0.035), 0.04, 0.05, chrome(), "z", 14)
    finish("sport_hood_seventies", h)


def wedge() -> None:
    h, nose = HEIGHT_M, LENGTH_M
    # Closed down to the frame, its nose leaning forward to a peak.
    rounded_prism("hood", [(0.0, 0.0), (nose - 0.13, 0.0), (nose, h - 0.1), (nose - 0.03, h - 0.07),
                           (0.25, h), (0.0, h)], HALF_M, paint(), 0.025)
    lean = math.atan2(0.13, h - 0.1)
    b = box("grille", (nose - 0.068, 0.0, 0.29), (0.03, WIDTH_M - 0.07, 0.53), grille(), 0.0)
    b.rotation_euler = (0.0, lean, 0.0)
    for i in range(12):
        z = 0.06 + i * 0.035
        box("slat", (nose - 0.13 + z * math.tan(lean) + 0.022, 0.0, z), (0.02, WIDTH_M - 0.09, 0.01),
            frame(), 0.0)
    for side in (-1.0, 1.0):
        square_lamp(nose - 0.13 + 0.51 * math.tan(lean) + 0.012, side * 0.19, 0.51, 0.13, 0.07)
    # The band down the sides: dark between two lines of the trim, falling
    # with the top.
    for z, up, slot, proud in ((0.53, 0.1, trim(), 0.0), (0.53, 0.076, frame(), 0.002)):
        for side in (-1.0, 1.0):
            b = box("band", (0.93, side * (HALF_M + proud), z), (1.72, 0.01, up), slot, 0.0)
            b.rotation_euler = (0.0, math.radians(1.6), 0.0)
    # The side panel's seam and its catches.
    on_sides("seam", 0.93, 0.43, 1.7, 0.008, frame(), HALF_M)
    on_sides("seam", 0.62, 0.22, 0.008, 0.41, frame(), HALF_M)
    for x in (0.72, 1.6):
        on_sides("catch", x, 0.39, 0.05, 0.025, chrome(), HALF_M + 0.003)
    for i in range(5):
        on_sides("vent", 1.2, 0.12 + i * 0.045, 0.5 - 0.05 * i, 0.016, grille(), HALF_M + 0.001)
    finish("sport_hood_wedge", h)


def boxy() -> None:
    h, nose = HEIGHT_M, LENGTH_M - 0.04
    rounded_prism("hood", [(0.0, 0.0), (nose, 0.0), (nose, h - 0.03), (nose - 0.05, h), (0.0, h)],
                  HALF_M, paint(), 0.02)
    # The top's band in the trim, right round the nose, a dark line in it.
    on_sides("band", nose / 2, 0.59, nose - 0.06, 0.12, trim())
    on_sides("band_line", nose / 2 - 0.2, 0.545, nose - 0.5, 0.014, paint(), HALF_M + 0.002)
    on_sides("name", 1.45, 0.61, 0.42, 0.05, paint(), HALF_M + 0.002)
    box("front_band", (nose + 0.004, 0.0, 0.59), (0.014, WIDTH_M - 0.05, 0.12), trim(), 0.0)
    box("grille", (nose + 0.006, 0.0, 0.28), (0.03, WIDTH_M - 0.08, 0.46), grille(), 0.006, 1)
    for side in (-1.0, 1.0):
        for i in range(9):
            box("slat", (nose + 0.022, side * 0.125, 0.09 + i * 0.03), (0.014, 0.22, 0.012),
                frame(), 0.0)
        square_lamp(nose + 0.02, side * 0.18, 0.435, 0.13, 0.085)
    box("post", (nose + 0.022, 0.0, 0.28), (0.02, 0.025, 0.44), paint(), 0.005, 1)
    # The side: a big pressed panel, a mesh ahead of it, catches.
    on_sides("mesh", 1.62, 0.27, 0.3, 0.4, grille())
    for i in range(8):
        on_sides("rib", 1.62, 0.1 + i * 0.049, 0.3, 0.012, paint(), HALF_M + 0.004)
    for z in (0.06, 0.48):
        on_sides("press", 0.8, z, 1.2, 0.012, frame(), HALF_M - 0.001)
    for x in (0.2, 1.4):
        on_sides("press", x, 0.27, 0.012, 0.42, frame(), HALF_M - 0.001)
    on_sides("handle", 0.8, 0.44, 0.14, 0.022, chrome(), HALF_M + 0.006)
    finish("sport_hood_boxy", h)


def nose_station(fall: float, nose: float, curve_n: float, narrow: float, low: float):
    """A rounded nose's cross-sections: the top falling `fall` over the
    length, curving down over the last `nose` metres to `low`."""
    def station(x: float) -> tuple:
        t = x / LENGTH_M
        top = HEIGHT_M - fall * t ** 1.5
        u = max(0.0, (x - (LENGTH_M - nose)) / nose)
        curve = max(0.0, 1.0 - u ** curve_n) ** (1.0 / curve_n)
        return (x, HALF_M * (1.0 - 0.04 * t) * (1.0 - narrow * u ** 2.2), 0.0,
                low + (top - low) * curve, 4.6)
    return station


def surface_x(station, y: float, z: float) -> float:
    """How far forward a nose is, that far from its middle and that high."""
    x = LENGTH_M
    while x > 1.0:
        _, half, bottom, top, square_ = station(x)
        mid, up = (top + bottom) / 2, (top - bottom) / 2
        u = abs(y) / half
        if u < 1.0 and z < mid + up * (1.0 - u ** square_) ** (1 / square_):
            break
        x -= 0.003
    return x


def bunched(count: int) -> list:
    return [LENGTH_M * (1.0 - (1.0 - i / count) ** 1.9) for i in range(count + 1)]


def side_at(station, x: float) -> float:
    return station(x)[1]


def mask(name: str, station, low: float, high: float, back, inner_m: float, slot,
         proud_m: float = 0.007) -> None:
    """A dark panel over a nose from `low` to `high`, from back(z) on one
    side round the front to `inner_m` from the middle, its edges clean; on
    both sides."""
    rows, columns = 10, 40
    for side in (-1.0, 1.0):
        grid = []
        for i in range(rows + 1):
            z = low + (high - low) * i / rows
            # Along the side at this height, then round the nose.
            points = []
            x = back(z)
            while x < LENGTH_M:
                _, half, bottom, top, square_ = station(x)
                v = abs(z - (top + bottom) / 2) / ((top - bottom) / 2)
                y = half * max(0.0, 1.0 - v ** square_) ** (1 / square_) if z > (
                    top + bottom) / 2 else half
                if v >= 1.0 or y < inner_m:
                    break
                points.append((x, y))
                x += 0.004
            last_y = points[-1][1]
            for k in range(1, 21):
                y = last_y + (inner_m - last_y) * k / 20
                points.append((surface_x(station, y, z), y))
            # Evenly along it.
            far = [0.0]
            for a, b in zip(points, points[1:]):
                far.append(far[-1] + math.dist(a, b))
            row, at = [], 0
            for k in range(columns + 1):
                want = far[-1] * k / columns
                while at < len(far) - 2 and far[at + 1] < want:
                    at += 1
                t = (want - far[at]) / max(far[at + 1] - far[at], 1e-6)
                row.append((points[at][0] + (points[at + 1][0] - points[at][0]) * t,
                            side * (points[at][1] + (points[at + 1][1] - points[at][1]) * t), z))
            grid.append(row)
        sheet(name, grid, 2.0 * proud_m, slot)


def swept_lamps(station, points: list, radius: float) -> None:
    """A slim lens each side, drawn back along the nose through `points`
    (y, z)."""
    for side in (-1.0, 1.0):
        path = [(surface_x(station, y, z) + 0.004, side * y, z) for y, z in points]
        tube("lens", path, radius, lamp(), 8)
        tube("lens_rim", [(x - 0.008, y, z - radius * 1.05) for x, y, z in path], radius * 0.45,
             chrome(), 6)


def nineties() -> None:
    station = nose_station(0.12, 0.26, 3.2, 0.12, 0.34)
    # The dark meshes at its corners and between them, below the top.
    loft("hood", [station(x) for x in bunched(30)], [paint()], None, 64)
    mask("mask", station, 0.05, 0.44, lambda z: LENGTH_M - 0.32, 0.0, grille())
    for i in range(7):
        z = 0.09 + i * 0.05
        path = []
        for y in (-0.26, -0.2, -0.1, 0.0, 0.1, 0.2, 0.26):
            path.append((surface_x(station, y, z) + 0.009, y, z))
        tube("bar", path, 0.006, frame(), 4)
    for side in (-1.0, 1.0):
        square_lamp(surface_x(station, 0.17, 0.33) + 0.0, side * 0.17, 0.33, 0.13, 0.08)
    # The seam of its lifting hood, stepping down to the back; a handle.
    for side in (-1.0, 1.0):
        path = [(LENGTH_M - 0.36, 0.12), (1.05, 0.12), (0.8, 0.24), (0.34, 0.3), (0.06, 0.46)]
        tube("seam", [(x, side * (side_at(station, x) + 0.0), z) for x, z in path], 0.006, frame(),
             4)
        tube("handle", [(x, side * (side_at(station, x) + 0.012), z) for x, z in
                        ((0.95, 0.27), (0.86, 0.3), (0.7, 0.3))], 0.009, chrome(), 6)
        b = box("name", (0.98, side * (side_at(station, 0.98) + 0.001), 0.47), (0.55, 0.01, 0.05),
                trim(), 0.0)
        b.rotation_euler = (0.0, 0.0, side * -0.012)
    # The air's precleaner standing on top, a mesh drum.
    cylinder("intake", (0.7, -0.14, HEIGHT_M + 0.03), 0.045, 0.12, frame(), "z", 14)
    cylinder("drum", (0.7, -0.14, HEIGHT_M + 0.115), 0.095, 0.08, stainless(), "z", 24)
    for z in (0.075, 0.115, 0.155):
        cylinder("drum_band", (0.7, -0.14, HEIGHT_M + z), 0.1, 0.012, chrome(), "z", 24)
    finish("sport_hood_nineties", HEIGHT_M)


def modern() -> None:
    station = nose_station(0.1, 0.42, 2.5, 0.2, 0.24)

    loft("hood", [station(x) for x in bunched(34)], [paint()], None, 72)
    # The mask: from the nose back along the sides under the lamps, its
    # back edge leaning; a tongue of the paint down its middle.
    mask("mask", station, 0.06, 0.52, lambda z: LENGTH_M - 0.62 + 0.4 * (0.52 - z), 0.065,
         grille())
    swept_lamps(station, [(0.12, 0.44), (0.18, 0.46), (0.23, 0.48), (0.262, 0.5)], 0.026)
    # Two upright grilles in the mask, rounded slats across each.
    for side in (-1.0, 1.0):
        for i in range(6):
            z = 0.11 + i * 0.045
            path = [(surface_x(station, y, z) + 0.008, side * y, z) for y in (0.085, 0.13, 0.18,
                                                                             0.22)]
            tube("slat", path, 0.009, frame() if i % 2 else chrome(), 6)
        # The gills in the side: two rows of slits leaning back.
        for x0, z0, count in ((0.5, 0.5, 4), (0.62, 0.27, 4)):
            for i in range(count):
                x = x0 + i * 0.075
                gill = box("gill", (x, side * (side_at(station, x) - 0.002), z0),
                           (0.032, 0.02, 0.15), grille(), 0.01, 2)
                gill.rotation_euler = (0.0, math.radians(-16), 0.0)
        b = box("name", (0.36, side * (side_at(station, 0.36) + 0.001), 0.63), (0.42, 0.01, 0.045),
                trim(), 0.0)
        b.rotation_euler = (0.0, math.radians(1.0), 0.0)
        tube("crease", [(x, side * (side_at(station, x) + 0.001), z) for x, z in
                        ((0.05, 0.38), (0.6, 0.39), (1.1, 0.36), (1.36, 0.33))], 0.005, frame(), 4)
    badge = sphere("badge", (LENGTH_M - 0.004, 0.0, 0.2), 0.035, chrome())
    badge.scale = (0.3, 1.0, 1.0)
    finish("sport_hood_modern", HEIGHT_M)


def main() -> None:
    for build in (sixties, seventies, wedge, boxy, nineties, modern):
        reset()
        build()


if __name__ == "__main__":
    main()
