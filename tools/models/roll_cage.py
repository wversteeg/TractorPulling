"""A Pro Stock's roll cage, built in Blender (bpy), after the owner's
photos: a pod round the seat of four arched hoops across, from behind
the seat to just ahead of the wheel, each shaped like a keyhole (straight
legs out to the fenders' decks, drawn in at the driver's shoulders and
rounding over the helmet in a tall dome; the back hoop a little lower,
the front three level, so the spine runs straight out over the wheel), joined by rails round its sides
at several heights like a ladder, a spine over the top, an X behind the
driver's back and a frame along the floor. Thick tube, as the real ones.
Written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/.

Run from the repository root: python tools/models/roll_cage.py

Sizes in metres; x forward (the back hoop's feet at x = 0), y left, z up
from the floor. Material slot by name, for the game to paint: cage
(black, chrome or the body's paint, per model).
"""
import math

from parts import cage, export, reset, socket, tube

# The hoops along the pod [m], each with its height: the front three
# level, the back one a little lower. The tube's radius (a 50 mm tube, drawn as thick as it looks
# from the grandstand); the brace's a little thinner.
HOOPS = ((0.0, 1.34), (0.24, 1.42), (0.48, 1.42), (0.72, 1.42))
TUBE_M = 0.028
BRACE_M = 0.022
# A hoop's shape across [m]: the legs' half width up to the shoulder, the
# dome's half width from the neck up, where the dome starts.
LEG_HALF_M = 0.4
SHOULDER_M = 0.5
DOME_HALF_M = 0.27
NECK_M = 0.78
DOME_FROM_M = 1.0
# The rails round the sides, at these heights [m]; the floor frame's.
RAILS_AT = (0.5, 0.78, 1.0, 1.18)
FLOOR_AT = 0.06


def half_outline(top_m: float) -> list:
    """A hoop's left half, (y, z) from its foot up to its top: the leg,
    drawn in smoothly from the shoulder to the neck, then the dome."""
    points = [(LEG_HALF_M, 0.0), (LEG_HALF_M, SHOULDER_M)]
    steps = 6
    for i in range(1, steps + 1):
        t = i / steps
        blend = (1.0 - math.cos(math.pi * t)) / 2.0
        points.append((LEG_HALF_M + (DOME_HALF_M - LEG_HALF_M) * blend,
                       SHOULDER_M + (NECK_M - SHOULDER_M) * t))
    rise_m = top_m - DOME_FROM_M
    for i in range(0, 13):
        a = math.pi / 2.0 * i / 12
        points.append((DOME_HALF_M * math.cos(a), DOME_FROM_M + rise_m * math.sin(a)))
    return points


def width_at(top_m: float, z_m: float) -> float:
    """The hoop's half width at a height, along its outline."""
    outline = half_outline(top_m)
    for (y0, z0), (y1, z1) in zip(outline, outline[1:]):
        if z0 <= z_m <= z1 and z1 > z0:
            return y0 + (y1 - y0) * (z_m - z0) / (z1 - z0)
    return 0.0


def hoop(x: float, top_m: float) -> list:
    half = half_outline(top_m)
    left = [(x, y, z) for y, z in half]
    right = [(x, -y, z) for y, z in reversed(half)]
    return left + right[1:]


def build() -> None:
    for x, top in HOOPS:
        tube("hoop", hoop(x, top), TUBE_M, cage())
    for (x0, top0), (x1, top1) in zip(HOOPS, HOOPS[1:]):
        tube("spine", [(x0, 0.0, top0), (x1, 0.0, top1)], TUBE_M, cage())
        for side in (-1.0, 1.0):
            for z in RAILS_AT:
                tube("rail", [(x0, side * width_at(top0, z), z),
                              (x1, side * width_at(top1, z), z)], TUBE_M, cage())
            tube("floor_rail", [(x0, side * LEG_HALF_M, FLOOR_AT),
                                (x1, side * LEG_HALF_M, FLOOR_AT)], TUBE_M, cage())
    # Behind the driver's back: an X across the back hoop, shoulder to neck.
    x, top = HOOPS[0]
    low, high = RAILS_AT[0], RAILS_AT[2]
    for side in (-1.0, 1.0):
        tube("back_brace", [(x, side * width_at(top, low), low),
                            (x, -side * width_at(top, high), high)], BRACE_M, cage())


def main() -> None:
    reset()
    build()
    socket("socket_floor", (0.0, 0.0, 0.0))
    length = HOOPS[-1][0]
    export("roll_cage", (length + 2.0, -2.2, 1.8), (length / 2.0, 0.0, 0.7))


if __name__ == "__main__":
    main()
