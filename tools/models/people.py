"""The people, built in Blender (bpy): the crowd, standing and seated, each
bare-headed and with a cap; the flag official, one arm apart so the game can
wave it; the driver with their hands on the steering wheel (the farm
tractors' or the lower one of the pulling frames), their head apart, and
their full-face helmet. Each is written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/people.py [name ...]

A point here is (left, up, forward) from the feet, in metres, as the game
has them (People: +x their left, +y up, facing +z). Material slots by name,
for the game to colour: shirt, skin, trousers, shoes, hair, gloves; the
helmet's paint_main, trim, visor. A crowd's person stays under 760
triangles, as many as the shapes in code they replace: there are hundreds.
"""
import math
import sys

import bpy  # noqa: F401 (bmesh and mathutils come with it)
import bmesh
from mathutils import Vector

from parts import export, frame, join, material, mesh_object, paint, reset, sheet, trim

# The game's places (People, TractorView): a standing person's left
# shoulder and the hand under it, the seated and standing head's middle,
# and how far a seated body is lowered and set back.
SHOULDER = (0.24, 1.43, 0.0)
ARM_M = 0.62
HEAD_UP_M = 1.66
SEAT_DROP_M = 0.42
SEAT_BACK_M = 0.29
# The steering wheels from the driver's feet: their middle (up, forward),
# how far they tilt back, and where on the rim the hands hold, up from
# level [rad].
FARM_WHEEL = ((0.73, 0.06), 0.85, 0.35)
PRO_WHEEL = ((0.534, 0.049), 1.15, 0.7)
WHEEL_RADIUS_M = 0.18


def slot(name: str):
    return material(name, {"shirt": (0.7, 0.1, 0.06), "skin": (0.75, 0.48, 0.34),
                           "trousers": (0.03, 0.05, 0.12), "shoes": (0.02, 0.02, 0.02),
                           "hair": (0.05, 0.025, 0.012), "gloves": (0.03, 0.03, 0.035),
                           "visor": (0.01, 0.01, 0.015)}[name],
                    0.15 if name == "visor" else 0.8)


def place(p) -> Vector:
    """(left, up, forward) to Blender's x, y, z: its export turns -y to
    forward."""
    return Vector((p[0], -p[2], p[1]))


def loft(name: str, rings: list, sides: int, material_slot, square: float = 1.0) -> None:
    """A closed body through `rings`, each (middle, half across, half deep),
    square to its path; `square` under 1 fills the ellipse's corners."""
    bm = bmesh.new()
    middles = [place(r[0]) for r in rings]
    loops = []
    for i, (_, across, deep) in enumerate(rings):
        along = (middles[min(i + 1, len(rings) - 1)] - middles[max(i - 1, 0)]).normalized()
        left = Vector((1.0, 0.0, 0.0))
        left = (left - along * left.dot(along)).normalized()
        ahead = along.cross(left)
        loop = []
        for k in range(sides):
            a = math.tau * (k + 0.5) / sides
            c, s = (math.copysign(abs(f(a)) ** square, f(a)) for f in (math.cos, math.sin))
            loop.append(bm.verts.new(middles[i] + left * across * c + ahead * deep * s))
        loops.append(loop)
    for a, b in zip(loops, loops[1:]):
        for k in range(sides):
            bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    for loop in (loops[0], loops[-1]):
        bm.faces.new(loop)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh_object(name, bm, [material_slot], True)


def limb(name: str, points: list, sides: int, material_slot, fine: bool) -> None:
    """A round limb through `points`, each (middle, radius); fine, its ends
    are rounded and its bends eased."""
    rings = [(p, r, r) for p, r in points]
    if fine:
        eased = [rings[0]]
        for before, at, after in zip(rings, rings[1:], rings[2:]):
            for other in (before, after):
                eased.append((tuple(a + (b - a) * 0.18 for a, b in zip(at[0], other[0])),
                              at[1], at[2]))
        rings = eased + [rings[-1]]
        ends = []
        for end, other in ((rings[0], rings[1]), (rings[-1], rings[-2])):
            out = [a - b for a, b in zip(end[0], other[0])]
            run = math.hypot(*out)
            ends.append((tuple(a + o / run * end[1] * 0.5 for a, o in zip(end[0], out)),
                         end[1] * 0.6, end[1] * 0.6))
        rings = [ends[0]] + rings + [ends[1]]
    loft(name, rings, sides, material_slot)


def ball(name: str, at: tuple, size: tuple, sides: int, rows: int, material_slot,
         low: float = -1.0, high: float = 1.0) -> None:
    """An egg `size` half across, up and deep; only from `low` to `high` of
    its height (-1 to 1), closed there."""
    rings = []
    a0, a1 = math.asin(max(low, -0.97)), math.asin(min(high, 0.97))
    for i in range(rows):
        a = a0 + (a1 - a0) * i / (rows - 1)
        rings.append(((at[0], at[1] + size[1] * math.sin(a), at[2]), size[0] * math.cos(a),
                      size[2] * math.cos(a)))
    loft(name, rings, sides, material_slot)


def hand(at: tuple, name: str, fine: bool) -> None:
    ball("hand", at, (0.036, 0.06, 0.045) if name == "skin" else (0.046, 0.05, 0.05),
         10 if fine else 5, 6 if fine else 3, slot(name))


def shoe(x: float, z: float, fine: bool) -> None:
    n = 10 if fine else 6
    loft("shoe", [((x, 0.05, z - 0.085), 0.035, 0.045), ((x, 0.052, z - 0.05), 0.045, 0.052),
                  ((x, 0.042, z + 0.06), 0.052, 0.042), ((x, 0.03, z + 0.15), 0.036, 0.026)],
         n, slot("shoes"), 0.7)


def torso(up: float, back: float, fine: bool, suit: bool) -> None:
    """Hips to neck, lowered by `up` and set back by `back`."""
    n = 16 if fine else 8
    # Seated, the body leans a little back from the hips.
    lean = 0.05 if back else 0.0
    rows = [(0.86, 0.13, 0.09), (0.92, 0.165, 0.115), (1.04, 0.155, 0.105), (1.2, 0.175, 0.115),
            (1.36, 0.19, 0.115), (1.45, 0.165, 0.09), (1.5, 0.08, 0.062)]
    rings = []
    for y, across, deep in rows:
        rings.append(((0.0, y - up, -back + lean * (1.0 - (y - 0.86) / 0.64)), across, deep))
    loft("torso", rings, n, slot("shirt"), 0.85)
    if not suit:
        # The trousers' top, a little proud of the shirt.
        loft("hips", [((0.0, 0.845 - up, -back + lean), 0.13, 0.095),
                      ((0.0, 0.9 - up, -back + lean), 0.17, 0.12),
                      ((0.0, 0.98 - up, -back + lean * 0.8), 0.166, 0.116)], n,
             slot("trousers"), 0.85)
    if fine:
        # A collar, and on a suit a belt.
        loft("collar", [((0.0, 1.475 - up, -back), 0.09, 0.075),
                        ((0.0, 1.535 - up, -back), 0.068, 0.066)], n, slot("shirt"))
        if suit:
            y = 1.03 - up
            z = -back + lean * 0.65
            loft("belt", [((0.0, y - 0.022, z), 0.162, 0.111), ((0.0, y + 0.022, z), 0.162, 0.111)],
                 n, slot("gloves"), 0.85)


def neck(up: float, back: float, fine: bool) -> None:
    limb("neck", [((0.0, 1.46 - up, -back), 0.052), ((0.0, 1.6 - up, -back), 0.05)],
         12 if fine else 6, slot("skin"), False)


def head(up: float, back: float, fine: bool, cap: bool) -> None:
    n, rows = (16, 11) if fine else (8, 6)
    at = (0.0, HEAD_UP_M - up, -back + 0.012)
    ball("head", at, (0.083, 0.122, 0.1), n, rows, slot("skin"))
    if fine:
        # The jaw, the nose and the ears.
        ball("jaw", (0.0, at[1] - 0.06, at[2] + 0.022), (0.06, 0.058, 0.07), 12, 7, slot("skin"))
        ball("nose", (0.0, at[1] - 0.012, at[2] + 0.1), (0.013, 0.024, 0.018), 8, 5, slot("skin"))
        for side in (-1.0, 1.0):
            ball("ear", (side * 0.084, at[1] - 0.008, at[2] - 0.008), (0.012, 0.03, 0.02), 8, 5,
                 slot("skin"))
            ball("eye", (side * 0.032, at[1] + 0.018, at[2] + 0.089), (0.011, 0.008, 0.008), 6, 4,
                 slot("hair"))
    # Hair over the crown and down the back; only its rim under a cap.
    ball("hair", (0.0, at[1] + 0.022, at[2] - 0.011), (0.09, 0.116, 0.1), n, rows - 2, slot("hair"),
         -0.45 if cap else -0.3, 0.25 if cap else 1.0)
    if cap:
        ball("cap", (0.0, at[1] + 0.045, at[2] - 0.004), (0.097, 0.073, 0.112), n,
             6 if fine else 4, slot("shirt"), 0.0)
        y, z = at[1] + 0.047, at[2] + 0.1
        loft("peak", [((0.0, y, z - 0.03), 0.078, 0.007),
                      ((0.0, y - 0.004, z + 0.035), 0.07, 0.007),
                      ((0.0, y - 0.012, z + 0.075), 0.04, 0.005)], n, slot("shirt"))


def arm(shoulder: tuple, elbow: tuple, wrist: tuple, fine: bool, suit: bool) -> None:
    n = 12 if fine else 6
    # From inside the body, so the shoulder rounds into it.
    inside = ((shoulder[0] - math.copysign(0.075, shoulder[0]) * (shoulder[0] != 0.0),
               shoulder[1] + 0.03, shoulder[2]), 0.045)
    if suit:
        limb("arm", [inside, (shoulder, 0.062), (elbow, 0.05), (wrist, 0.038)], n,
             slot("shirt"), fine)
        hand(wrist, "gloves", fine)
        return
    cuff = tuple(s + (e - s) * 0.92 for s, e in zip(shoulder, elbow))
    limb("sleeve", [inside, (shoulder, 0.06), (cuff, 0.055)], n, slot("shirt"), fine)
    limb("forearm", [(cuff, 0.04), (elbow, 0.041), (wrist, 0.028)], n, slot("skin"), fine)
    fingers = tuple(w + (w - e) * 0.16 for e, w in zip(elbow, wrist))
    hand(fingers, "skin", fine)


def standing(fine: bool, cap: bool, left_arm: bool = True) -> None:
    n = 12 if fine else 6
    for side in (-1.0, 1.0):
        limb("leg", [((side * 0.085, 0.9, 0.0), 0.088), ((side * 0.095, 0.5, 0.012), 0.062),
                     ((side * 0.105, 0.07, -0.02), 0.052)], n, slot("trousers"), fine)
        shoe(side * 0.107, 0.0, fine)
        if side > 0.0 and not left_arm:
            # The shoulder the arm apart turns in.
            limb("shoulder", [((0.12, 1.42, 0.0), 0.05), ((0.2, 1.425, 0.0), 0.064),
                              (SHOULDER, 0.062)], n, slot("shirt"), fine)
            continue
        arm((side * 0.205, 1.41, 0.0), (side * 0.262, 1.13, -0.02), (side * 0.275, 0.9, 0.05),
            fine, False)
    torso(0.0, 0.0, fine, False)
    neck(0.0, 0.0, fine)
    head(0.0, 0.0, fine, cap)


def seated(fine: bool, cap: bool, wheel: tuple | None = None) -> None:
    """On a seat 0.45 m up, the hands on the knees or on a steering wheel."""
    n = 12 if fine else 6
    suit = wheel is not None
    legs = slot("shirt") if suit else slot("trousers")
    up, back = SEAT_DROP_M, SEAT_BACK_M
    for side in (-1.0, 1.0):
        limb("leg", [((side * 0.085, 0.5, -0.27), 0.088), ((side * 0.125, 0.485, 0.03), 0.064),
                     ((side * 0.115, 0.07, 0.0), 0.05)], n, legs, fine)
        shoe(side * 0.117, 0.03, fine)
        shoulder = (side * 0.205, 1.41 - up, -back)
        if wheel is None:
            arm(shoulder, (side * 0.255, 0.73, -0.25), (side * 0.15, 0.58, -0.05), fine, False)
        else:
            (y, z), tilt, high = wheel
            grip = (side * WHEEL_RADIUS_M * math.cos(high),
                    y + WHEEL_RADIUS_M * math.sin(high) * math.sin(tilt),
                    z + WHEEL_RADIUS_M * math.sin(high) * math.cos(tilt))
            elbow = tuple((a + b) / 2.0 + d for a, b, d in
                          zip(shoulder, grip, (side * 0.085, -0.1, -0.02)))
            arm(shoulder, elbow, grip, fine, True)
    torso(up, back, fine, suit)
    neck(up, back, fine)
    if not suit:
        head(up, back, fine, cap)


def hanging_arm() -> None:
    """The official's left arm straight down from the shoulder at 0."""
    arm((0.0, -0.02, 0.0), (0.0, -0.3, 0.0), (0.0, -ARM_M + 0.05, 0.0), True, False)


def helmet() -> None:
    """A full-face helmet, 0 the head's middle: the shell, a dark visor
    round its front, a band under it and the edge round the neck."""
    n = 24
    ball("shell", (0.0, 0.012, 0.0), (0.142, 0.158, 0.165), n, 14, paint(), -0.86)
    # The chin bar stands out ahead of the shell.
    ball("chin", (0.0, -0.075, 0.035), (0.118, 0.075, 0.142), n, 9, paint(), -0.8)
    rows = []
    for i in range(6):
        up = math.radians(-20.0 + 48.0 * i / 5)
        rows.append([place((0.146 * math.cos(up) * math.sin(a), 0.012 + 0.162 * math.sin(up),
                            0.169 * math.cos(up) * math.cos(a)))
                     for a in (math.radians(-80.0 + 10.0 * k) for k in range(17))])
    sheet("visor", rows, 0.006, slot("visor"))
    loft("edge", [((0.0, -0.137, 0.0), 0.08, 0.095), ((0.0, -0.121, 0.0), 0.092, 0.108)], n,
         frame())
    ball("band", (0.0, 0.012, -0.001), (0.144, 0.16, 0.167), n, 4, trim(), 0.6, 0.76)


def main() -> None:
    look = ((2.4, -3.7, 1.7), (0.0, 0.0, 0.88))
    low = ((2.2, -2.9, 1.4), (0.0, 0.1, 0.68))
    models = {
        "person_standing": (lambda: standing(False, False), look),
        "person_standing_cap": (lambda: standing(False, True), look),
        "person_seated": (lambda: seated(False, False), low),
        "person_seated_cap": (lambda: seated(False, True), low),
        "official": (lambda: standing(True, True, left_arm=False), look),
        "official_arm": (hanging_arm, ((0.9, -1.3, 0.1), (0.0, 0.0, -0.3))),
        "operator": (lambda: seated(True, True), low),
        "driver": (lambda: seated(True, False, FARM_WHEEL), low),
        "driver_pro": (lambda: seated(True, False, PRO_WHEEL), low),
        "driver_head": (lambda: head(SEAT_DROP_M, SEAT_BACK_M, True, True),
                        ((0.45, -0.6, 1.4), (0.0, 0.28, 1.25))),
        "driver_helmet": (helmet, ((0.6, -0.8, 0.3), (0.0, 0.0, 0.0))),
    }
    for name in sys.argv[1:] or models:
        build, view = models[name]
        reset()
        build()
        join(name)
        export(name, *view)


if __name__ == "__main__":
    main()
