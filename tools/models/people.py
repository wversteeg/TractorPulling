"""The people, built in Blender (bpy): the crowd, standing and seated, each
bare-headed and with a cap; the flag official, one arm apart so the game can
wave it; the driver with their hands on the steering wheel (the farm
and Sport tractors' or the lower one of the Supersport, Pro Stock and Super
Stock), their head apart, and their full-face helmet. Each is written as
.blend and a preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/people.py [name ...]

A point here is (left, up, forward) from the feet, in metres, as the game
has them (People: +x their left, +y up, facing +z). Material slots by name,
for the game to colour: shirt, skin, trousers, shoes, hair, gloves, boots; the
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
# A main person's fingers: their radius, how far apart, and how far from the
# middle of the bar they close round (a wheel's rim, a flag's pole).
FINGER_M = 0.0095
FINGER_EVERY_M = 0.0195
GRIP_M = 0.029


def slot(name: str):
    return material(name, {"shirt": (0.7, 0.1, 0.06), "skin": (0.75, 0.48, 0.34),
                           "trousers": (0.03, 0.05, 0.12), "shoes": (0.02, 0.02, 0.02),
                           "hair": (0.05, 0.025, 0.012), "gloves": (0.03, 0.03, 0.035),
                           "boots": (0.13, 0.055, 0.02), "visor": (0.01, 0.01, 0.015)}[name],
                    0.15 if name == "visor" else 0.8)


def place(p) -> Vector:
    """(left, up, forward) to Blender's x, y, z: its export turns -y to
    forward."""
    return Vector((p[0], -p[2], p[1]))


def loft(name: str, rings: list, sides: int, material_slot, square: float = 1.0,
         left: tuple = (1.0, 0.0, 0.0)) -> None:
    """A closed body through `rings`, each (middle, half across, half deep),
    square to its path; `square` under 1 fills the ellipse's corners, `left`
    is the way across, never along the path."""
    bm = bmesh.new()
    middles = [place(r[0]) for r in rings]
    loops = []
    for i, (_, across, deep) in enumerate(rings):
        along = (middles[min(i + 1, len(rings) - 1)] - middles[max(i - 1, 0)]).normalized()
        across_to = place(left)
        across_to = (across_to - along * across_to.dot(along)).normalized()
        ahead = along.cross(across_to)
        loop = []
        for k in range(sides):
            a = math.tau * (k + 0.5) / sides
            c, s = (math.copysign(abs(f(a)) ** square, f(a)) for f in (math.cos, math.sin))
            loop.append(bm.verts.new(middles[i] + across_to * across * c + ahead * deep * s))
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


def finger(points: list, radius: float, across: Vector, name: str) -> None:
    """Through `points` to a rounded tip."""
    tip = points[-1] + (points[-1] - points[-2]).normalized() * radius * 0.7
    rings = [(p, radius * (1.0 - 0.18 * i / len(points)), radius * (1.0 - 0.18 * i / len(points)))
             for i, p in enumerate(points)]
    loft("finger", rings + [(tip, radius * 0.45, radius * 0.45)], 7, slot(name), left=across)


def fist(at: tuple, bar: tuple, wrist: tuple, over: tuple, name: str) -> None:
    """A hand closed round a bar through `at` along `bar`, the thumb at that
    end; the wrist towards `wrist`, the fingers going round by `over`."""
    at, b = Vector(at), Vector(bar).normalized()
    p = Vector(wrist)
    p = (p - b * p.dot(b)).normalized()
    q = b.cross(p)
    if q.dot(Vector(over)) < 0.0:
        q = -q

    def round_bar(along: float, degrees: float) -> Vector:
        a = math.radians(degrees)
        return at + b * along + (p * math.cos(a) + q * math.sin(a)) * GRIP_M

    loft("palm", [(at + p * 0.082, 0.025, 0.02), (at + p * 0.06 + q * 0.003, 0.032, 0.021),
                  (at + p * 0.036 + q * 0.008, 0.041, 0.021),
                  (at + p * 0.02 + q * 0.02, 0.038, 0.014)], 12, slot(name), 0.8, left=b)
    for k in range(4):
        finger([round_bar((1.5 - k) * FINGER_EVERY_M, a) for a in (45, 85, 125, 165, 205, 245)],
               FINGER_M, b, name)
    # The thumb round the other way, over the bar beside the forefinger.
    finger([at + p * 0.05 + b * 0.02 - q * 0.004, at + p * 0.034 + b * 0.036 - q * 0.018,
            round_bar(0.038, -75), round_bar(0.034, -120), round_bar(0.03, -155)],
           FINGER_M * 1.15, b, name)


def open_hand(wrist: tuple, along: tuple, palm: tuple, thumb: tuple, name: str) -> None:
    """A relaxed hand from the wrist `along`, its palm and its thumb facing
    the ways given."""
    at, d = Vector(wrist), Vector(along).normalized()
    t = Vector(thumb)
    t = (t - d * t.dot(d)).normalized()
    n = d.cross(t)
    if n.dot(Vector(palm)) < 0.0:
        n = -n
    loft("palm", [(at - d * 0.01, 0.025, 0.02), (at + d * 0.025, 0.031, 0.017),
                  (at + d * 0.06, 0.04, 0.015), (at + d * 0.088, 0.037, 0.01)], 12, slot(name), 0.8,
         left=t)
    for k, length in enumerate((0.92, 1.0, 0.94, 0.78)):
        root = at + d * 0.08 + t * (1.5 - k) * FINGER_EVERY_M
        finger([root] + [root + (d * out + n * bent) * length for out, bent in
                         ((0.03, 0.003), (0.055, 0.013), (0.07, 0.028))], FINGER_M, t, name)
    finger([at + d * 0.02 + t * 0.018, at + d * 0.045 + t * 0.042 + n * 0.006,
            at + d * 0.07 + t * 0.05 + n * 0.013, at + d * 0.09 + t * 0.048 + n * 0.02],
           FINGER_M * 1.15, d.cross(t), name)


def boot(x: float, z: float) -> None:
    """A work boot: its shaft up into the trouser leg, the upper, a tongue
    with laces, and a sole with a heel."""
    leather = slot("boots")
    rings = [(-0.1, 0.06, 0.024, 0.026), (-0.088, 0.066, 0.036, 0.04), (-0.04, 0.074, 0.041, 0.05),
             (0.02, 0.067, 0.043, 0.043), (0.07, 0.055, 0.047, 0.031), (0.115, 0.05, 0.048, 0.027),
             (0.15, 0.046, 0.039, 0.022), (0.168, 0.042, 0.022, 0.014)]
    loft("upper", [((x, y, z + ahead), across, up) for ahead, y, across, up in rings], 14, leather,
         0.85)
    loft("shaft", [((x, 0.06, z - 0.03), 0.041, 0.054), ((x, 0.12, z - 0.036), 0.042, 0.05),
                   ((x, 0.2, z - 0.035), 0.044, 0.048)], 14, leather)
    # Along the foot, a slab wider at the ball of it.
    loft("sole", [((x, 0.022, z + ahead), across, 0.011) for ahead, across in
                  ((-0.106, 0.026), (-0.09, 0.04), (-0.03, 0.042), (0.03, 0.045), (0.09, 0.054),
                   (0.14, 0.046), (0.174, 0.024))], 8, slot("shoes"), 0.5)
    loft("heel", [((x, 0.009, z - 0.1), 0.034, 0.009), ((x, 0.009, z - 0.03), 0.041, 0.009)], 8,
         slot("shoes"), 0.5)
    loft("ball", [((x, 0.009, z + 0.04), 0.045, 0.009), ((x, 0.009, z + 0.09), 0.052, 0.009),
                  ((x, 0.013, z + 0.15), 0.038, 0.007)], 8, slot("shoes"), 0.5)
    for y, ahead in ((0.121, 0.012), (0.111, 0.036), (0.099, 0.058)):
        loft("lace", [((x - 0.026, y - 0.007, z + ahead), 0.004, 0.004),
                      ((x, y, z + ahead), 0.004, 0.004),
                      ((x + 0.026, y - 0.007, z + ahead), 0.004, 0.004)], 5, slot("shoes"),
             left=(0.0, 1.0, 0.0))


def shoe(x: float, z: float, fine: bool) -> None:
    if fine:
        boot(x, z)
        return
    n = 6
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
    """To the wrist; a crowd's hand is a plain one, a main person's their
    own (fist, open_hand)."""
    n = 12 if fine else 6
    # From inside the body, so the shoulder rounds into it.
    inside = ((shoulder[0] - math.copysign(0.075, shoulder[0]) * (shoulder[0] != 0.0),
               shoulder[1] + 0.03, shoulder[2]), 0.045)
    if suit:
        # The sleeve ends in the glove's cuff.
        back, end = (tuple(w + (e - w) * share for e, w in zip(elbow, wrist))
                     for share in (0.32, 0.2))
        limb("arm", [inside, (shoulder, 0.062), (elbow, 0.05), (end, 0.036)], n, slot("shirt"),
             fine)
        limb("cuff", [(back, 0.047), (end, 0.042), (wrist, 0.03)], n, slot("gloves"), False)
        return
    cuff = tuple(s + (e - s) * 0.92 for s, e in zip(shoulder, elbow))
    limb("sleeve", [inside, (shoulder, 0.06), (cuff, 0.055)], n, slot("shirt"), fine)
    limb("forearm", [(cuff, 0.04), (elbow, 0.041), (wrist, 0.028)], n, slot("skin"), fine)
    if not fine:
        ball("hand", tuple(w + (w - e) * 0.16 for e, w in zip(elbow, wrist)),
             (0.036, 0.06, 0.045), 5, 3, slot("skin"))


def standing(fine: bool, cap: bool, left_arm: bool = True) -> None:
    n = 12 if fine else 6
    for side in (-1.0, 1.0):
        limb("leg", [((side * 0.085, 0.9, 0.0), 0.088), ((side * 0.095, 0.5, 0.012), 0.062),
                     ((side * 0.105, 0.12 if fine else 0.07, -0.025), 0.058 if fine else 0.052)], n,
             slot("trousers"), fine)
        shoe(side * 0.107, 0.0, fine)
        if side > 0.0 and not left_arm:
            # The shoulder the arm apart turns in.
            limb("shoulder", [((0.12, 1.42, 0.0), 0.05), ((0.2, 1.425, 0.0), 0.064),
                              (SHOULDER, 0.062)], n, slot("shirt"), fine)
            continue
        wrist = (side * 0.275, 0.9, 0.05)
        arm((side * 0.205, 1.41, 0.0), (side * 0.262, 1.13, -0.02), wrist, fine, False)
        if fine:
            open_hand(wrist, (0.0, -1.0, 0.18), (-side, 0.0, 0.0), (-side * 0.3, 0.0, 1.0), "skin")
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
        # A main person's trouser leg ends over the boot's shaft.
        ankle = (0.13, 0.055) if fine else (0.07, 0.05)
        limb("leg", [((side * 0.085, 0.5, -0.27), 0.088), ((side * 0.125, 0.485, 0.03), 0.064),
                     ((side * 0.115, ankle[0], 0.0), ankle[1])], n, legs, fine)
        shoe(side * 0.117, 0.03, fine)
        shoulder = (side * 0.205, 1.41 - up, -back)
        if wheel is None:
            wrist = (side * 0.15, 0.59, -0.09) if fine else (side * 0.15, 0.58, -0.05)
            arm(shoulder, (side * 0.255, 0.73, -0.25), wrist, fine, False)
            if fine:
                open_hand(wrist, (-side * 0.12, -0.12, 1.0), (0.0, -1.0, 0.0), (-side, 0.0, 0.0),
                          "skin")
        else:
            (y, z), tilt, high = wheel
            grip = (side * WHEEL_RADIUS_M * math.cos(high),
                    y + WHEEL_RADIUS_M * math.sin(high) * math.sin(tilt),
                    z + WHEEL_RADIUS_M * math.sin(high) * math.cos(tilt))
            elbow = tuple((a + b) / 2.0 + d for a, b, d in
                          zip(shoulder, grip, (side * 0.085, -0.1, -0.02)))
            # Closed round the rim from outside, the thumbs up it.
            rim = Vector((-side * math.sin(high), math.cos(high) * math.sin(tilt),
                          math.cos(high) * math.cos(tilt)))
            towards = Vector(elbow) - Vector(grip)
            towards = (towards - rim * towards.dot(rim)).normalized()
            fist(grip, rim, towards, (0.0, math.cos(tilt), -math.sin(tilt)), "gloves")
            arm(shoulder, elbow, tuple(Vector(grip) + towards * 0.075), fine, True)
    torso(up, back, fine, suit)
    neck(up, back, fine)
    if not suit:
        head(up, back, fine, cap)


def hanging_arm() -> None:
    """The official's left arm straight down from the shoulder at 0."""
    arm((0.0, -0.02, 0.0), (0.0, -0.3, 0.0), (0.0, -ARM_M + 0.055, 0.0), True, False)


def flag_hand() -> None:
    """The official's left hand, 0 the middle of the pole it holds, which
    runs out of it down (-y): a fist, its wrist to +x with the flag held out
    and to +y with the flag overhead, so rounded between the two."""
    fist((0.0, 0.0, 0.0), (0.0, -1.0, 0.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0), "skin")
    ball("wrist", (0.034, 0.024, 0.0), (0.03, 0.032, 0.026), 12, 8, slot("skin"))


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
        "official_hand": (flag_hand, ((0.35, -0.5, 0.2), (0.0, 0.0, 0.0))),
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
