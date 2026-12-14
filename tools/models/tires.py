r"""Tractor tires, built in Blender (bpy): a rear tire for each tread the
game draws (farm, cut, puller, radial) and a ribbed front tire. Each is
written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/ (tire_<tread>.glb, tire_front.glb).

Run from the repository root: python tools/models/tires.py

The carcass is a profile turned about the axle: a crown, rounded
shoulders and sidewalls bulging out and then in to the bead, where the
game's rim covers it. The lugs are swept over the crown along that
profile, angled into a chevron, each half's lugs between the other's,
and reach over the shoulder onto the sidewall, as a pulling tire's do.
A cut pulling tire (puller, radial) is a slick with its tread cut in:
grooves in a V across the whole width, both halves one cut, each groove
a sawtooth round the tire (|\|\): a face square to the surface, the one
that drives, then its floor rising back to the surface over the whole
pitch.
Sizes in metres for a tire REF_RADIUS_M high and REF_WIDTH_M wide (the
game scales it to each tire); x forward, y along the axle, z up, the
axle at the origin. One material slot, rubber. The tire's lug count per
half (a cut tire's grooves) is kept in its custom property `lugs` (glTF extras).
"""
import math
import os

import bpy  # first: bmesh comes with it
import bmesh
from mathutils import Vector

from bonnets import material

REF_RADIUS_M = 0.8
REF_WIDTH_M = 0.75
# Around the tire, and over the crown and shoulder (a rear tire's; the
# front's ribbed crown needs more points but fewer around).
SEGMENTS = 72
PROFILE_STEPS = 10
FRONT_SEGMENTS = 48
FRONT_PROFILE_STEPS = 24
# The bead, where the rim takes over, and its sidewall's place there,
# shares of the radius and the width.
BEAD_RADIUS = 0.58
BEAD_WIDTH = 0.9
# How far the lugs reach down the shoulder onto the sidewall [m].
LUG_OVER_SHOULDER_M = 0.07
LUG_STATIONS = 6
# The lug's top narrower than its foot (a share of its thickness).
LUG_TOP = 0.75

# A cut tire's groove's floor: points from its square face's foot to the
# next groove's face (2: a straight floor in angle and depth).
CUT_RAMP_STEPS = 2

# lugs per half (a cut tire's grooves), their height (its grooves' depth), thickness (round the tire) and length (a
# share of the width), their angle from the axle's direction, where they
# start (a share of the width from the middle); the carcass's squareness
# (a superellipse's exponent: 2 round, higher squarer).
TREADS = {
    "farm": {"lugs": 20, "height_m": 0.08, "thick_m": 0.11, "length": 0.46,
             "turn_rad": 0.62, "from_middle": 0.05, "square": 3.0},
    "cut": {"lugs": 23, "height_m": 0.06, "thick_m": 0.085, "length": 0.56,
            "turn_rad": 0.5, "from_middle": 0.0, "square": 3.5},
    # Cut slicks: the V's halves meet in the middle; thick_m unused.
    "puller": {"lugs": 40, "height_m": 0.03, "thick_m": 0.0, "length": 0.54,
               "turn_rad": 0.42, "from_middle": 0.0, "square": 4.5, "cut": True},
    "radial": {"lugs": 56, "height_m": 0.018, "thick_m": 0.0, "length": 0.5,
               "turn_rad": 0.35, "from_middle": 0.0, "square": 4.0, "cut": True},
}
# A front tire: rounder, its tread ribs round the tire between grooves
# (their places, shares of the width from the middle; depth and width [m]).
FRONT_SQUARE = 2.6
FRONT_GROOVES = (0.0, 0.2, -0.2)
FRONT_GROOVE_DEPTH_M = 0.025
FRONT_GROOVE_WIDTH_M = 0.018


def rubber() -> bpy.types.Material:
    return material("rubber", (0.025, 0.025, 0.025), 0.9)


def half_profile(crown_m: float, square: float, steps: int, grooves=()) -> list:
    """The carcass's right half (y >= 0) as (y, r) points from the crown's
    middle over the shoulder and down the sidewall to the bead."""
    half_w = REF_WIDTH_M / 2.0
    bead_r = REF_RADIUS_M * BEAD_RADIUS
    mid_r = bead_r + 0.5 * (crown_m - bead_r)
    points = []
    for k in range(steps + 1):
        a = math.pi / 2.0 * (1.0 - k / steps)
        y = half_w * math.cos(a) ** (2.0 / square)
        r = mid_r + (crown_m - mid_r) * math.sin(a) ** (2.0 / square)
        for g in grooves:
            r -= FRONT_GROOVE_DEPTH_M * math.exp(-((y - abs(g) * REF_WIDTH_M) / FRONT_GROOVE_WIDTH_M) ** 2)
        points.append((y, r))
    for k in range(1, 9):
        u = k / 8.0
        points.append((half_w - half_w * (1.0 - BEAD_WIDTH) * u * u, mid_r - (mid_r - bead_r) * u))
    return points


def carcass(right: list, segments: int) -> bpy.types.Object:
    left = [(-y, r) for (y, r) in reversed(right[1:])]
    loop = left + right  # bead to bead over the top; the last edge closes it
    bm = bmesh.new()
    rings = []
    for i in range(segments):
        phi = 2.0 * math.pi * i / segments
        rings.append([bm.verts.new((r * math.sin(phi), y, r * math.cos(phi))) for (y, r) in loop])
    for i in range(segments):
        a, b = rings[i], rings[(i + 1) % segments]
        for j in range(len(loop)):
            k = (j + 1) % len(loop)
            bm.faces.new((a[j], a[k], b[k], b[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return to_object("carcass", bm)


def cut_carcass(right: list, tread: dict) -> bpy.types.Object:
    """A slick with V grooves cut in: each row of the profile (bead to bead)
    gets, per groove, the top and the foot of its square face at the same
    angle, then its floor rising to the next groove's face; the face's
    angle trails from the middle outward, as the lugs' do. Off the tread
    band (past the shoulder) the depth is nil and the points merge."""
    left = [(-y, r) for (y, r) in reversed(right[1:])]
    loop = left + right
    n = tread["lugs"]
    pitch = 2.0 * math.pi / n
    s_to, s, band = REF_WIDTH_M * tread["length"], 0.0, [0.0]
    for (y0, r0), (y1, r1) in zip(right, right[1:]):
        s += math.hypot(y1 - y0, r1 - r0)
        band.append(s)
        if r1 < REF_RADIUS_M - LUG_OVER_SHOULDER_M:
            s_to = min(s_to, s)
    trail = math.tan(tread["turn_rad"]) / REF_RADIUS_M
    bm = bmesh.new()
    rows = []
    for j, (y, r) in enumerate(loop):
        a, b = loop[max(j - 1, 0)], loop[min(j + 1, len(loop) - 1)]
        ty, tr = b[0] - a[0], b[1] - a[1]
        length = math.hypot(ty, tr)
        ny, nr = -tr / length, ty / length
        if nr < 0.0:
            ny, nr = -ny, -nr
        s_m = band[abs(j - len(left))]
        depth = tread["height_m"] if s_m <= s_to + 1e-9 else 0.0
        # Past the band the shoulder keeps the last grooved row's phase.
        offset = -trail * min(s_m, s_to)
        row = []
        for i in range(n):
            phi0 = offset + pitch * i
            for k in range(CUT_RAMP_STEPS):
                # k 0 the face's top, then its foot and the floor rising.
                d = 0.0 if k == 0 else depth * (1.0 - (k - 1) / (CUT_RAMP_STEPS - 1))
                phi = phi0 + pitch * max(0, k - 1) / (CUT_RAMP_STEPS - 1)
                yy, rr = y - d * ny, r - d * nr
                row.append(bm.verts.new((rr * math.sin(phi), yy, rr * math.cos(phi))))
        rows.append(row)
    m = len(rows[0])
    for ra, rb in zip(rows, rows[1:] + rows[:1]):
        for i in range(m):
            bm.faces.new((ra[i], ra[(i + 1) % m], rb[(i + 1) % m], rb[i]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return to_object("carcass", bm, smooth=False)


def along(right: list, s_m: float):
    """The point s_m along the profile from the crown's middle: (y, r) and
    the outward normal (ny, nr)."""
    for (y0, r0), (y1, r1) in zip(right, right[1:]):
        step = math.hypot(y1 - y0, r1 - r0)
        if s_m <= step or (y1, r1) == right[-1]:
            f = min(1.0, s_m / step) if step > 0 else 0.0
            ty, tr = (y1 - y0) / step, (r1 - r0) / step
            return (y0 + f * (y1 - y0), r0 + f * (r1 - r0)), (-tr, ty)
        s_m -= step
    raise ValueError("past the profile")


def lugs(right: list, tread: dict, crown_m: float) -> bpy.types.Object:
    bm = bmesh.new()
    n = tread["lugs"]
    s_from = REF_WIDTH_M * tread["from_middle"]
    # From the middle to just past the shoulder: no further than the
    # profile falls LUG_OVER_SHOULDER_M below the crown.
    s_to, s = s_from + REF_WIDTH_M * tread["length"], 0.0
    for (y0, r0), (y1, r1) in zip(right, right[1:]):
        s += math.hypot(y1 - y0, r1 - r0)
        if r1 < crown_m - LUG_OVER_SHOULDER_M:
            s_to = min(s_to, s)
            break
    trail = math.tan(tread["turn_rad"]) / crown_m
    thick, height = tread["thick_m"], tread["height_m"]
    for i in range(n):
        for half in (-1.0, 1.0):
            phi0 = 2.0 * math.pi * (i + (0.5 if half > 0 else 0.0)) / n
            sections = []
            for k in range(LUG_STATIONS + 1):
                s_m = s_from + (s_to - s_from) * k / LUG_STATIONS
                (y, r), (ny, nr) = along(right, s_m)
                # Each half's outer end trails the middle: a chevron
                # whose point leads at the top of the tire.
                phi = phi0 - trail * (s_m - s_from)
                normal = Vector((nr * math.sin(phi), half * ny, nr * math.cos(phi)))
                round_dir = Vector((math.cos(phi), 0.0, -math.sin(phi)))
                foot = Vector((r * math.sin(phi), half * y, r * math.cos(phi))) - normal * 0.004
                top = foot + normal * (height + 0.004)
                sections.append([bm.verts.new(p) for p in (
                    foot - round_dir * thick / 2, foot + round_dir * thick / 2,
                    top + round_dir * thick * LUG_TOP / 2, top - round_dir * thick * LUG_TOP / 2)])
            for a, b in zip(sections, sections[1:]):
                for j in range(4):
                    bm.faces.new((a[j], a[(j + 1) % 4], b[(j + 1) % 4], b[j]))
            bm.faces.new(list(reversed(sections[0])))
            bm.faces.new(sections[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = to_object("lugs", bm, smooth=False)
    return obj


def to_object(name: str, bm: bmesh.types.BMesh, smooth: bool = True) -> bpy.types.Object:
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = smooth
    mesh.materials.append(rubber())
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def rear(tread: dict) -> bpy.types.Object:
    if tread.get("cut"):
        tire = cut_carcass(half_profile(REF_RADIUS_M, tread["square"], PROFILE_STEPS), tread)
        tire["lugs"] = tread["lugs"]
        return tire
    crown = REF_RADIUS_M - tread["height_m"]
    right = half_profile(crown, tread["square"], PROFILE_STEPS)
    tire = carcass(right, SEGMENTS)
    lugs(right, tread, crown).parent = tire
    tire["lugs"] = tread["lugs"]
    return tire


def front() -> bpy.types.Object:
    return carcass(half_profile(REF_RADIUS_M, FRONT_SQUARE, FRONT_PROFILE_STEPS, FRONT_GROOVES),
                   FRONT_SEGMENTS)


def preview(path: str) -> None:
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (2.2, -2.4, 1.3)
    cam.rotation_euler = (Vector((0.0, 0.0, 0.1)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(40), 0, math.radians(30))
    bpy.context.collection.objects.link(sun)
    scene = bpy.context.scene
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.render.resolution_x = 480
    scene.render.resolution_y = 400
    scene.render.filepath = path
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.6, 0.65, 0.7, 1.0)
    scene.world = world
    bpy.ops.render.render(write_still=True)


def main() -> None:
    art, game = "art/models", "app/godot/assets/models"
    builds = {f"tire_{name}": (lambda t=tread: rear(t)) for name, tread in TREADS.items()}
    builds["tire_front"] = front
    for name, build in builds.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        build()
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/{name}.blend"))
        bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/{name}.glb"),
                                  export_apply=True, export_extras=True)
        preview(os.path.abspath(f"{art}/{name}.png"))


if __name__ == "__main__":
    main()
