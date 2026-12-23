"""Pulling tractors' rims, built in Blender (bpy), after the owner's
photos: a rear rim polished deep (a rolled lip, the barrel running far
in, the centre disc set deep inside with its bolts and hub) and a
five-spoke front rim, all polished. Written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/rims.py

Sizes in metres, for a rim 1 m across and 1 m wide (the game fits each to
the tire): the axle along y, the outer face towards +y at y = 0.5.
Material slots by name, for the game to paint: aluminium, chrome, frame.
"""
import math

import bpy  # noqa: F401  first: bmesh comes with it
import bmesh

from parts import aluminium, chrome, cylinder, export, frame, lathe, mesh_object, reset, socket


def bolts(y: float, radius_m: float, count: int, size_m: float) -> None:
    for i in range(count):
        a = 2.0 * math.pi * i / count
        cylinder("bolt", (radius_m * math.cos(a), y, radius_m * math.sin(a)), size_m, size_m * 1.5,
                 chrome(), "y", 6)


def deep() -> None:
    """The rear rim: its rolled outer lip, the barrel inside it running in
    to the centre disc set 0.7 of the width in, and its hub."""
    # One closed body: from the hub out over the disc, up the barrel and
    # round the lip, back along the outside under the tire, and in again
    # over the disc's back, so it is solid seen from either side.
    lathe("rim", [(0.0, -0.17), (0.16, -0.17), (0.3, -0.2), (0.42, -0.2), (0.42, 0.3),
                  (0.43, 0.46), (0.44, 0.5), (0.47, 0.52), (0.5, 0.5), (0.5, 0.44), (0.46, 0.4),
                  (0.46, -0.4), (0.5, -0.44), (0.5, -0.5), (0.44, -0.5), (0.43, -0.24),
                  (0.3, -0.24), (0.0, -0.21)], aluminium())
    bolts(-0.15, 0.1, 10, 0.016)
    cylinder("hub", (0.0, -0.1, 0.0), 0.06, 0.14, chrome(), "y", 20)
    socket("socket_axle", (0.0, 0.0, 0.0))


def mag() -> None:
    """The front rim: a polished lip and barrel, five spokes to a domed
    centre a little in from the face, a chrome cap."""
    # Each a closed body, solid seen from either side.
    lathe("barrel", [(0.43, -0.5), (0.43, 0.45), (0.44, 0.5), (0.47, 0.52), (0.5, 0.5),
                     (0.5, -0.5), (0.43, -0.5)], aluminium())
    lathe("centre", [(0.0, 0.34), (0.1, 0.33), (0.15, 0.3), (0.15, 0.22), (0.0, 0.22)],
          aluminium())
    lathe("back", [(0.0, 0.0), (0.44, 0.0), (0.44, -0.04), (0.0, -0.04)], frame())
    for i in range(5):
        a = 2.0 * math.pi * i / 5
        bm = bmesh.new()
        spoke = []
        for r, w, y in ((0.13, 0.07, 0.31), (0.43, 0.13, 0.42)):
            c, s = math.cos(a), math.sin(a)
            for side in (-1.0, 1.0):
                spoke.append(bm.verts.new((r * c - side * w * s, y, r * s + side * w * c)))
        back = [bm.verts.new((v.co.x, v.co.y - 0.08, v.co.z)) for v in spoke]
        f = [spoke[0], spoke[1], spoke[3], spoke[2]]
        bm.faces.new(f)
        bm.faces.new([back[0], back[2], back[3], back[1]])
        for p, q in ((0, 1), (1, 3), (3, 2), (2, 0)):
            bm.faces.new([spoke[p], back[p], back[q], spoke[q]])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        mesh_object("spoke", bm, [aluminium()], smooth=False)
    cylinder("cap", (0.0, 0.36, 0.0), 0.05, 0.05, chrome(), "y", 16)
    socket("socket_axle", (0.0, 0.0, 0.0))


def main() -> None:
    for name, build in (("rim_deep", deep), ("rim_mag", mag)):
        reset()
        build()
        export(name, (0.6, 2.2, 0.5), (0.0, 0.0, 0.0))


if __name__ == "__main__":
    main()
