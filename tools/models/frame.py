"""A Pro Stock's frame, built in Blender (bpy), after the owner's photos:
low side skirts in the body's paint from just ahead of the rear tires to
the nose, a dark belly pan between them and a dark apron across the
front under the bonnet's nose. Written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/frame.py

Sizes in metres; x forward (its back at x = 0), y left, z up from its
bottom. Material slots by name, for the game to paint: paint_main, frame.
"""
from parts import box, export, frame, paint, reset, socket

# The frame [m]: length, width and height; the skirts' thickness, the
# belly pan's, and how far its front corners are cut back underneath.
LENGTH_M = 2.5
WIDTH_M = 0.98
HEIGHT_M = 0.58
SKIRT_M = 0.035
PAN_M = 0.03
APRON_M = 0.04


def build() -> None:
    for side in (-1.0, 1.0):
        box("skirt", (LENGTH_M / 2.0, side * (WIDTH_M - SKIRT_M) / 2.0, HEIGHT_M / 2.0),
            (LENGTH_M, SKIRT_M, HEIGHT_M), paint(), 0.012)
        # A rail along the skirt's top, where the bonnet sits on it.
        box("top_rail", (LENGTH_M / 2.0, side * (WIDTH_M / 2.0 - 0.05), HEIGHT_M - 0.03),
            (LENGTH_M, 0.1, 0.06), frame(), 0.01)
    box("belly_pan", (LENGTH_M / 2.0, 0.0, PAN_M / 2.0), (LENGTH_M, WIDTH_M - 2.0 * SKIRT_M, PAN_M),
        frame(), 0.005)
    box("apron", (LENGTH_M - APRON_M / 2.0, 0.0, HEIGHT_M / 2.0),
        (APRON_M, WIDTH_M - 2.0 * SKIRT_M, HEIGHT_M), frame(), 0.01)


def main() -> None:
    reset()
    build()
    socket("socket_back", (0.0, 0.0, 0.0))
    export("frame", (LENGTH_M + 1.8, -2.4, 1.2), (LENGTH_M / 2.0, 0.0, 0.3))


if __name__ == "__main__":
    main()
