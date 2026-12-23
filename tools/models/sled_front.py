"""The sled's front and pan, built in Blender (bpy), after the owner's
photos of Dutch transfer sleds: the pan, a steel deck with an orange edge
beam along each side (amber lamps between strips of reflector), the knives
bolted under it in chevrons; the push plate across the front, two rubber
faced panels in steel frames with a notch between them, its foot curved
under as a ski; the folding fender at each of its ends; the mast behind it
with an arm forward. Written as .blend and a preview to art/models/, and
.glb to app/godot/assets/models/.

Run from the repository root: python tools/models/sled_front.py

Sizes in metres, as they are on the sled: x ahead of its rear wheels, y
left, z up from the track (the folding fender from its hinge). Material
slots by name, for the game to paint.
"""
import math

from parts import (amber, arc, box, chrome, cylinder, export, frame, join, nominal, paint,
                   paint_dark, prism, reflector, reset, rubber, sled_paint, socket_box,
                   steel, tube)

HALF_WIDTH_M = 1.275
# The pan [m]: its back and front edges, its deck's thickness, the edge
# beams', and how far apart the lamps on them are.
PAN_BACK_M = 2.25
PAN_FRONT_M = 8.35
PAN_THICK_M = 0.12
EDGE_M = 0.05
LAMPS = 8
# The knives [m]: an angle bar each, how long and how deep under the pan.
KNIFE_M = 0.42
KNIFE_DEPTH_M = 0.05
# The push plate [m]: its face, its back, its top, its half width and the
# notch between its panels; its foot's radius.
FACE_M = 8.4
PLATE_BACK_M = 8.26
PLATE_TOP_M = 1.25
PLATE_HALF_M = 1.23
NOTCH_HALF_M = 0.27
NOTCH_BOTTOM_M = 0.5
FOOT_M = 0.3
# The hook, on a tongue low on the front [m].
HOOK_M = 8.5
HOOK_HEIGHT_M = 0.08
# A folding fender [m]: from its hinge out, its height, its thickness.
WING_M = 0.8
WING_HEIGHT_M = 0.95
WING_THICK_M = 0.15
# The mast [m]: where it stands, its height, how far its arm reaches.
MAST_M = 7.72
MAST_TOP_M = 3.22
MAST_REACH_M = 0.55


def pan() -> None:
    middle = (PAN_BACK_M + PAN_FRONT_M) / 2.0
    length = PAN_FRONT_M - PAN_BACK_M
    inner = HALF_WIDTH_M - EDGE_M
    # The deck, its back edge cut under.
    prism("deck", [(PAN_BACK_M + 0.08, 0.0), (PAN_FRONT_M, 0.0), (PAN_FRONT_M, PAN_THICK_M),
                   (PAN_BACK_M, PAN_THICK_M), (PAN_BACK_M, 0.05)], -inner, inner, steel())
    # Seams where its plates are welded together.
    for i in range(1, 4):
        box("seam", (PAN_BACK_M + length * i / 4.0, 0.0, PAN_THICK_M + 0.002),
            (0.03, 2.0 * inner, 0.006), frame(), 0.0)
    for side in (-1.0, 1.0):
        out = HALF_WIDTH_M - 0.008
        box("edge", (middle, side * (inner + out) / 2.0, PAN_THICK_M / 2.0 + 0.003),
            (length, out - inner, PAN_THICK_M + 0.006), paint(), 0.008, 1)
        step = length / LAMPS
        for i in range(LAMPS):
            at = PAN_BACK_M + step * (i + 0.5)
            cylinder("lamp_ring", (at, side * (out + 0.001), 0.066), 0.045, 0.008, rubber(), "y", 12)
            cylinder("lamp", (at, side * (out + 0.003), 0.066), 0.034, 0.01, amber(), "y", 12)
            if i + 1 < LAMPS:
                box("strip", (at + step / 2.0, side * (out + 0.001), 0.066),
                    (step - 0.13, 0.004, 0.045), reflector(), 0.0)
        # The racks by the pan's back that carry the push-down knives,
        # their pins standing out of them.
        for k in range(2):
            at = 2.95 + 0.5 * k
            box("rack", (at, side * 1.03, PAN_THICK_M + 0.14), (0.34, 0.26, 0.2), frame(), 0.02, 1)
            for x in (-0.11, 0.11):
                cylinder("pin", (at + x, side * 1.03, PAN_THICK_M + 0.28), 0.024, 0.16, chrome(),
                         "z", 8)
        # The lug the transport wheel's arm hinges on.
        for x in (-0.09, 0.09):
            box("lug", (6.65 + x, side * 1.2, PAN_THICK_M + 0.02), (0.03, 0.08, 0.06),
                paint_dark(), 0.0)
    nominal(PAN_BACK_M, PAN_FRONT_M, HALF_WIDTH_M, 0.0, PAN_THICK_M)


def knives() -> None:
    """The knives under the pan: angle bars bolted on in chevrons, each on
    its foot with two gussets, a bead of hard metal along its edge."""
    for row, (x, y) in enumerate(((3.1, 0.75), (3.9, 0.3), (4.8, 0.85), (5.8, 0.4))):
        for side in (-1.0, 1.0):
            turn = side * math.radians(28.0)
            at = (x, side * y)

            def place(obj, back=0.0, along=0.0, z=0.0):
                obj.rotation_euler = (0.0, 0.0, turn)
                obj.location = (at[0] - back * math.cos(turn) - along * math.sin(turn),
                                at[1] - back * math.sin(turn) + along * math.cos(turn), z)

            place(box("foot", (0, 0, 0), (0.1, KNIFE_M, 0.012), paint_dark(), 0.0), 0.05, 0.0,
                  -0.006)
            place(box("blade", (0, 0, 0), (0.014, KNIFE_M, KNIFE_DEPTH_M), steel(), 0.0), 0.0, 0.0,
                  -KNIFE_DEPTH_M / 2.0)
            place(box("bead", (0, 0, 0), (0.024, KNIFE_M, 0.012), chrome(), 0.004, 1), 0.0, 0.0,
                  -KNIFE_DEPTH_M)
            for along in (-0.13, 0.0, 0.13):
                place(cylinder("bolt", (0, 0, 0), 0.02, 0.016, paint_dark(), "z", 6), 0.055, along,
                      -0.018)
    nominal(2.7, 6.2, HALF_WIDTH_M, -KNIFE_DEPTH_M, 0.0)


def front() -> None:
    # The foot: curved under from the face to the pan, as a ski.
    centre = (FACE_M - FOOT_M, 0.0, FOOT_M)
    foot = [(x, z) for x, _, z in arc(centre, FOOT_M, -math.pi / 2.0, 0.0, 8, "xz")]
    outline = foot + [(FACE_M, NOTCH_BOTTOM_M), (PLATE_BACK_M, NOTCH_BOTTOM_M), (PLATE_BACK_M, 0.3),
                      (PLATE_BACK_M - 0.16, 0.12), (PLATE_BACK_M - 0.16, 0.0)]
    prism("foot", outline, -PLATE_HALF_M, PLATE_HALF_M, steel())
    for side in (-1.0, 1.0):
        y0, y1 = NOTCH_HALF_M, PLATE_HALF_M
        mid, across = side * (y0 + y1) / 2.0, y1 - y0
        up = (NOTCH_BOTTOM_M + PLATE_TOP_M) / 2.0
        tall = PLATE_TOP_M - NOTCH_BOTTOM_M
        # The panel's steel back and the rubber face standing in its frame.
        box("panel", ((PLATE_BACK_M + FACE_M) / 2.0 - 0.03, mid, up),
            (FACE_M - PLATE_BACK_M - 0.06, across, tall), frame(), 0.0)
        for k in (-1.0, 1.0):
            box("rubber", (FACE_M - 0.035, mid + k * across / 4.0, up),
                (0.07, across / 2.0 - 0.09, tall - 0.12), rubber(), 0.025, 2)
        for y in (y0 + 0.02, (y0 + y1) / 2.0, y1 - 0.02):
            box("post", (FACE_M - 0.05, side * y, up), (0.1, 0.04, tall), paint_dark(), 0.006, 1)
        for z in (NOTCH_BOTTOM_M + 0.02, PLATE_TOP_M - 0.02):
            box("bar", (FACE_M - 0.05, mid, z), (0.1, across, 0.04), paint_dark(), 0.006, 1)
        # The flange along its top, leaning back, with its bolts.
        prism("flange", [(FACE_M, PLATE_TOP_M), (FACE_M, PLATE_TOP_M + 0.03),
                         (PLATE_BACK_M - 0.12, PLATE_TOP_M + 0.09),
                         (PLATE_BACK_M - 0.12, PLATE_TOP_M + 0.06)],
              min(side * y0, side * y1), max(side * y0, side * y1), steel())
        # Gussets from the plate back down to the pan.
        for y in (0.42, 1.18):
            prism("gusset", [(PLATE_BACK_M, 0.1), (PLATE_BACK_M, PLATE_TOP_M - 0.05),
                             (PLATE_BACK_M - 0.1, PLATE_TOP_M - 0.05), (7.72, 0.14), (7.72, 0.1)],
                  side * y - 0.02, side * y + 0.02, paint())
        # The hinge the folding fender turns on, at the plate's end.
        cylinder("hinge", (FACE_M - 0.15, side * (PLATE_HALF_M - 0.01), 0.55), 0.04, 0.95, paint(),
                 "z", 14)
        for z in (0.2, 0.55, 0.9):
            cylinder("collar", (FACE_M - 0.15, side * (PLATE_HALF_M - 0.01), z), 0.05, 0.09,
                     steel(), "z", 14)
        for i in range(6):
            cylinder("bolt", (FACE_M - 0.09, side * (PLATE_HALF_M + 0.001), 0.55 + 0.11 * i), 0.014,
                     0.012, chrome(), "y", 6)
        # A fold-down work lamp behind the plate's top, and its bracket.
        box("lamp_box", (PLATE_BACK_M - 0.2, side * 0.62, PLATE_TOP_M + 0.02), (0.1, 0.18, 0.12),
            frame(), 0.015, 1)
    # The notch's sill, worn by the chain, and a brace behind it.
    box("sill", ((PLATE_BACK_M + FACE_M) / 2.0, 0.0, NOTCH_BOTTOM_M + 0.012),
        (FACE_M - PLATE_BACK_M, 2.0 * NOTCH_HALF_M, 0.03), steel(), 0.01, 1)
    box("cross", (PLATE_BACK_M - 0.05, 0.0, PLATE_TOP_M - 0.2), (0.07, 2.0 * PLATE_HALF_M - 0.1, 0.1),
        paint_dark(), 0.01, 1)
    # The tongue out of the foot to the hook, and the hook's ring.
    prism("tongue", [(8.05, 0.02), (HOOK_M - 0.06, 0.03), (HOOK_M - 0.06, 0.13), (8.2, 0.2),
                     (8.05, 0.2)], -0.09, 0.09, paint_dark())
    for side in (-1.0, 1.0):
        box("cheek", (HOOK_M - 0.05, side * 0.05, HOOK_HEIGHT_M), (0.14, 0.025, 0.1), steel(), 0.01,
            1)
    ring = arc((HOOK_M, 0.0, HOOK_HEIGHT_M), 0.05, 0.0, 2.0 * math.pi, 12, "xy")
    tube("ring", ring, 0.017, chrome(), 8)
    nominal(PLATE_BACK_M, FACE_M, PLATE_HALF_M, 0.0, PLATE_TOP_M)


def wing() -> None:
    """The left folding fender, its hinge along z at y = 0: a rubber face
    in a steel frame, ribs behind, its foot turned out."""
    half, tall = WING_THICK_M / 2.0, WING_HEIGHT_M
    outline = [(0.02, 0.06), (0.62, 0.0), (WING_M, 0.1), (WING_M, tall - 0.12), (0.68, tall),
               (0.02, tall)]
    prism("plate", outline, -0.02, 0.02, steel(), "x")
    inner = [(0.06, 0.12), (0.6, 0.07), (WING_M - 0.05, 0.15), (WING_M - 0.05, tall - 0.15),
             (0.65, tall - 0.05), (0.06, tall - 0.05)]
    prism("face", inner, 0.02, half, rubber(), "x")
    for z in (0.22, 0.5, 0.78):
        box("rib", (-0.045, 0.38, z), (0.05, 0.7, 0.05), paint_dark(), 0.006, 1)
        cylinder("knuckle", (0.0, 0.0, z), 0.045, 0.1, paint(), "z", 12)
    box("stay", (-0.045, 0.72, tall / 2.0), (0.05, 0.05, tall - 0.3), paint_dark(), 0.006, 1)
    for z in (0.3, 0.5, 0.7):
        box("mark", (half + 0.001, WING_M - 0.12, z), (0.004, 0.06, 0.12), reflector(), 0.0)
    # From the hinge out (nominal() is for parts about the sled's middle).
    socket_box((-half, 0.0, 0.0), (half, WING_M, tall))


def mast() -> None:
    """Two posts with rungs, an arm leaning forward out of them, and the
    thin rod at its end the operator lines the tractor up by."""
    lean = MAST_TOP_M - 0.62
    for x in (MAST_M, MAST_M + 0.18):
        box("post", (x, 0.0, (PAN_THICK_M + lean) / 2.0), (0.07, 0.07, lean - PAN_THICK_M), paint(),
            0.008, 1)
    for i in range(6):
        box("rung", (MAST_M + 0.09, 0.0, 0.5 + 0.4 * i), (0.14, 0.05, 0.04), paint_dark(), 0.0)
    box("foot", (MAST_M + 0.09, 0.0, PAN_THICK_M + 0.012), (0.4, 0.26, 0.024), steel(), 0.0)
    top = [(MAST_M + 0.09, lean - 0.02), (MAST_M + 0.35, MAST_TOP_M - 0.1),
           (MAST_M + MAST_REACH_M, MAST_TOP_M - 0.05)]
    for (x0, z0), (x1, z1) in zip(top, top[1:]):
        length = math.hypot(x1 - x0, z1 - z0)
        arm = box("arm", ((x0 + x1) / 2.0, 0.0, (z0 + z1) / 2.0), (length + 0.07, 0.07, 0.08),
                  paint(), 0.008, 1)
        arm.rotation_euler = (0.0, -math.atan2(z1 - z0, x1 - x0), 0.0)
    box("cap", (MAST_M + 0.09, 0.0, lean), (0.25, 0.075, 0.05), paint(), 0.008, 1)
    cylinder("rod", (MAST_M + MAST_REACH_M, 0.0, MAST_TOP_M + 0.25), 0.014, 0.65, chrome(), "z", 8)
    nominal(MAST_M, MAST_M + MAST_REACH_M, 0.035, PAN_THICK_M, MAST_TOP_M)


def main() -> None:
    for name, build, camera, aim in (
            ("sled_pan", pan, (11.0, 6.0, 4.0), (5.2, 0.0, 0.0)),
            ("sled_knives", knives, (7.8, 3.6, -3.0), (4.5, 0.0, 0.0)),
            ("sled_front", front, (11.4, 2.6, 1.7), (8.1, 0.0, 0.6)),
            ("sled_wing", wing, (2.2, 1.4, 1.0), (0.0, 0.4, 0.45)),
            ("sled_mast", mast, (11.5, 5.0, 2.4), (7.9, 0.0, 1.8))):
        reset()
        sled_paint()
        build()
        join(name)
        export(name, camera, aim)


if __name__ == "__main__":
    main()
