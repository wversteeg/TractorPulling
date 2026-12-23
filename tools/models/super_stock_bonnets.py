"""Super Stock bonnets, built in Blender (bpy), after the owner's photos of
European ones, no make's badges: a round one (tall, its blunt nose and
front dark, a band of lamps round it, scoops behind), an angular one
(lamps set high into the corners over a ribbed grille, a mesh panel in
each side) and one from the nineties (flat and square, a lamp strip over a
barred grille, a dark stripe down its sides). Wider than the Pro Stock's,
for the big engine and its three turbos, and closed all round. Each is
written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/.

Run from the repository root: python tools/models/super_stock_bonnets.py

A bonnet is stacked from outlines seen from above (shell): each runs from
the back of the left side round the nose to the back of the right side,
so lamps and dark panels wrap round the corners; over the top edge the
outlines shrink to the middle and close the roof. Sizes in metres; x
forward, y left, z up from the bonnet's back bottom edge.
"""
import math
from dataclasses import dataclass, field

import bpy  # first: bmesh comes with it
import bmesh

from parts import box, export, gloss, grille, lamp, mesh_object, paint, reset, socket

LENGTH_M = 2.1
HEIGHT_M = 1.0
WIDTH_M = 1.1
# The bottom drawn in to the frame's sides under it: its width there, and
# the height it is as wide as the bonnet from.
FOOT_WIDTH_M = 0.88
FOOT_HEIGHT_M = 0.14
# Points along a side and round half the nose; rings up the sides, over
# the top edge and across the roof.
SIDE_POINTS = 24
NOSE_POINTS = 26
SIDE_RINGS = 22
EDGE_RINGS = 7
ROOF_RINGS = 10
OVERLAP = 0.001
# Edges sharper than this are drawn sharp, the rest smooth.
SHARP_RAD = math.radians(32)

PAINT, GRILLE, LAMP, GLOSS = 0, 1, 2, 3


@dataclass
class Panel:
    """A part of the shell in another slot, set in by `inset_m`: from x0 to
    x1 along both sides or, on the nose, from y0 to y1 of the half width
    out from the middle; from z0 to z1."""
    slot: int
    z0: float
    z1: float
    side: tuple = ()     # (x0, x1) [m from the back]
    nose: tuple = ()     # (y0, y1) [share of the half width]
    inset_m: float = 0.0


@dataclass
class Shape:
    """How round the nose is seen from above (its corners' depth, and a
    superellipse's squareness), the top edge's rounding, how much lower
    the roof is at the nose, how much narrower the back is, how far the
    nose reaches at each height, and the panels, a later one over an
    earlier; how wide its foot is."""
    nose_m: float
    nose_square: float
    edge_m: float
    fall_m: float
    back_narrower: float
    reach: object
    panels: list = field(default_factory=list)
    foot_width_m: float = FOOT_WIDTH_M


def nose_param(share: float, square: float) -> float:
    """Where along the half nose (1 at the side to 2 in the middle) the
    outline is at `share` of the half width."""
    return 1.0 + math.acos(min(1.0, max(0.0, share)) ** (square / 2.0)) / (math.pi / 2.0)


def spread(points: list, breaks: list) -> list:
    """The points with the breaks among them, those too close to a break
    dropped, so that panels end on a line of the mesh."""
    gap = 0.3 * min(b - a for a, b in zip(points, points[1:]))
    ends = (points[0], points[-1])
    kept = [p for p in points if p in ends or all(abs(p - b) > gap for b in breaks)]
    return sorted({round(p, 5) for p in kept + breaks})


def span(panel: Panel, shape: Shape) -> tuple:
    """A panel's ends along the half outline (0 back of the side, 1 where
    the nose starts, 2 its middle), a hair past the corner and the middle
    where it reaches them, so that it joins the next one and its mirror."""
    if panel.side:
        straight = LENGTH_M - shape.nose_m
        ends = [x / straight for x in panel.side]
        return ends[0], ends[1] if ends[1] < 1.0 else 1.0 + OVERLAP
    ends = [nose_param(share, shape.nose_square) for share in reversed(panel.nose)]
    return (ends[0] if ends[0] > 1.0 else 1.0 - OVERLAP,
            ends[1] if ends[1] < 2.0 else 2.0 + OVERLAP)


def with_steps(edges: list, step: float) -> list:
    """Each edge with a second line just beside it, on both sides, for the
    walls of panels set in."""
    return [e + d for e in edges for d in (-step, step)]


def shell(shape: Shape) -> bpy.types.Object:
    spans = [span(p, shape) for p in shape.panels]
    half = [i / SIDE_POINTS for i in range(SIDE_POINTS)]
    half += [1.0 + i / NOSE_POINTS for i in range(NOSE_POINTS + 1)]
    breaks = [t for s in spans for t in with_steps([e for e in s if 0.0 < e < 2.0], 0.004)]
    half = [t for t in spread(half, breaks) if 0.0 <= t <= 2.0]
    around = half + [4.0 - t for t in reversed(half[:-1])]
    top = HEIGHT_M - shape.edge_m
    heights = [top * i / SIDE_RINGS for i in range(SIDE_RINGS + 1)]
    heights += [FOOT_HEIGHT_M]
    z_breaks = with_steps([z for p in shape.panels for z in (p.z0, p.z1) if 0.0 < z < top], 0.004)
    heights = [z for z in spread(sorted(set(heights)), z_breaks) if 0.0 <= z <= top]
    # Each ring: its height, how far it is drawn in, and what share of the
    # way to the middle it has shrunk (over the roof).
    rings = [(z, 0.0, 0.0) for z in heights]
    for i in range(1, EDGE_RINGS + 1):
        a = math.pi / 2.0 * i / EDGE_RINGS
        rings.append((top + shape.edge_m * math.sin(a), shape.edge_m * (1.0 - math.cos(a)), 0.0))
    rings += [(HEIGHT_M, shape.edge_m, i / ROOF_RINGS) for i in range(1, ROOF_RINGS + 1)]

    def panel_at(t: float, z: float) -> Panel:
        t = min(t, 4.0 - t)
        found = None
        for panel, (from_t, to_t) in zip(shape.panels, spans):
            if from_t < t < to_t and panel.z0 < z < panel.z1:
                found = panel
        return found

    def place(t: float, z: float, drawn_in: float, shrunk: float) -> tuple:
        side = 1.0 if t <= 2.0 else -1.0
        u = min(t, 4.0 - t)
        panel = panel_at(t, z) if drawn_in == 0.0 else None
        drawn_in += panel.inset_m if panel else 0.0
        foot = min(1.0, z / FOOT_HEIGHT_M)
        half_w = (shape.foot_width_m + (WIDTH_M - shape.foot_width_m) * foot) / 2.0 - drawn_in
        reach = LENGTH_M + shape.reach(z / HEIGHT_M) - drawn_in
        if u <= 1.0:
            x, y = (reach - shape.nose_m) * u, half_w
        else:
            a = (u - 1.0) * math.pi / 2.0
            x = reach - shape.nose_m + shape.nose_m * max(0.0, math.sin(a)) ** (
                2.0 / shape.nose_square)
            y = half_w * max(0.0, math.cos(a)) ** (2.0 / shape.nose_square)
        # Over the roof towards the middle line, a little crowned.
        x *= 1.0 - 0.04 * shrunk
        y *= 1.0 - 0.999 * shrunk
        z += 0.018 * (1.0 - (1.0 - shrunk) ** 2) if shrunk else 0.0
        along = min(1.0, x / LENGTH_M)
        y *= 1.0 - shape.back_narrower * (1.0 - along)
        return (x, side * y, z * (1.0 - shape.fall_m / HEIGHT_M * along * along))

    bm = bmesh.new()
    verts = [[bm.verts.new(place(t, *ring)) for t in around] for ring in rings]
    for i in range(len(rings) - 1):
        for j in range(len(around) - 1):
            face = bm.faces.new((verts[i][j + 1], verts[i][j], verts[i + 1][j],
                                 verts[i + 1][j + 1]))
            panel = panel_at((around[j] + around[j + 1]) / 2.0,
                             (rings[i][0] + rings[i + 1][0]) / 2.0)
            face.material_index = panel.slot if panel and rings[i + 1][1] == 0.0 else PAINT
    # Closed at the back and underneath, dark.
    back = [row[0] for row in verts] + [row[-1] for row in reversed(verts)]
    for loop in (back, list(reversed(verts[0]))):
        bm.faces.new(loop).material_index = GRILLE
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = mesh_object("bonnet", bm, [paint(), grille(), lamp(), gloss()])
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=SHARP_RAD)
    obj.select_set(False)
    return obj


def side_at(shape: Shape, x: float) -> float:
    return WIDTH_M / 2.0 * (1.0 - shape.back_narrower * (1.0 - x / LENGTH_M))


def scoops(shape: Shape, first_x: float, count: int, step_m: float, z: float, size: tuple,
           lean_deg: float) -> None:
    """A row of dark openings in both sides."""
    for side in (-1.0, 1.0):
        for i in range(count):
            x = first_x - i * step_m
            vent = box("scoop", (x, side * (side_at(shape, x) - 0.004), z), size, grille(), 0.012)
            vent.rotation_euler = (0.0, math.radians(lean_deg), 0.0)


def round_one() -> None:
    # The nose's top leans back, its chin under it.
    shape = Shape(0.42, 3.0, 0.13, 0.1, 0.16,
                  lambda h: -0.17 * h ** 2.2 - 0.05 * (1.0 - min(1.0, h / 0.3)) ** 2)
    shape.panels = [
        Panel(GLOSS, 0.0, HEIGHT_M, side=(1.5, 9.0)), Panel(GLOSS, 0.0, HEIGHT_M, nose=(0.0, 1.0)),
        Panel(GRILLE, 0.14, 0.24, nose=(0.0, 0.7), inset_m=0.02),
        Panel(GRILLE, 0.28, 0.38, nose=(0.0, 0.74), inset_m=0.02),
        Panel(LAMP, 0.46, 0.57, nose=(0.3, 0.97), inset_m=0.008),
        Panel(GRILLE, 0.46, 0.57, nose=(0.0, 0.26), inset_m=0.012),
        Panel(GRILLE, 0.64, 0.665, nose=(0.0, 0.93), inset_m=0.008),
        Panel(GRILLE, 0.72, 0.745, nose=(0.0, 0.93), inset_m=0.008)]
    shell(shape)
    scoops(shape, 1.36, 3, 0.13, 0.66, (0.075, 0.03, 0.24), -14.0)


def angular() -> None:
    shape = Shape(0.2, 5.0, 0.06, 0.07, 0.14,
                  lambda h: 0.03 * h - 0.14 * max(0.0, (h - 0.7) / 0.3) ** 1.5
                  - 0.07 * (1.0 - min(1.0, h / 0.45)))
    ribs = [Panel(GLOSS, 0.12, 0.88, nose=(y, y + 0.035), inset_m=0.004)
            for y in (0.12, 0.27, 0.42, 0.57)]
    shape.panels = [
        Panel(GRILLE, 0.1, 0.9, nose=(0.0, 0.72), inset_m=0.025), *ribs,
        Panel(GLOSS, 0.7, 0.9, nose=(0.3, 1.0)), Panel(GLOSS, 0.7, 0.9, side=(1.72, 9.0)),
        Panel(LAMP, 0.73, 0.87, nose=(0.4, 0.985), inset_m=0.012),
        Panel(LAMP, 0.2, 0.26, nose=(0.78, 0.96), inset_m=0.01),
        # The mesh panel, and a crease under it along the side.
        Panel(GRILLE, 0.5, 0.84, side=(1.12, 1.6), inset_m=0.018),
        Panel(PAINT, 0.36, 0.39, side=(0.15, 1.8), inset_m=0.014)]
    shell(shape)
    for side in (-1.0, 1.0):
        for i in range(3):
            x = 1.24 + 0.12 * i
            box("bar", (x, side * (side_at(shape, x) - 0.012), 0.67), (0.02, 0.014, 0.33),
                gloss(), 0.004)


def nineties() -> None:
    # The face leans back towards its foot, the hood's front over it.
    shape = Shape(0.07, 7.0, 0.035, 0.08, 0.1, lambda h: -0.13 * (1.0 - h))
    bars = [Panel(GLOSS, z, z + 0.022, nose=(0.0, 0.84), inset_m=0.002)
            for z in (0.23, 0.33, 0.43, 0.53)]
    shape.panels = [
        Panel(GRILLE, 0.14, 0.64, nose=(0.0, 0.84), inset_m=0.03), *bars,
        Panel(GLOSS, 0.68, 0.82, nose=(0.0, 0.95)),
        Panel(LAMP, 0.7, 0.8, nose=(0.42, 0.93), inset_m=0.012),
        Panel(GRILLE, 0.85, 0.94, nose=(0.0, 0.88), inset_m=0.01),
        Panel(GLOSS, 0.6, 0.76, side=(0.35, 1.98))]
    shell(shape)
    scoops(shape, 1.8, 5, 0.09, 0.42, (0.035, 0.03, 0.2), 0.0)


def main() -> None:
    for name, build in {"round": round_one, "angular": angular, "nineties": nineties}.items():
        reset()
        build()
        socket("socket_back", (0.0, 0.0, 0.0))
        socket("socket_nose", (LENGTH_M, 0.0, 0.0))
        export(f"bonnet_{name}", (LENGTH_M + 2.0, -2.5, 1.5), (LENGTH_M * 0.5, 0.0, 0.45))


if __name__ == "__main__":
    main()
