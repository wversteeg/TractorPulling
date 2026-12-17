"""A Pro Stock's front weight box, built in Blender (bpy), after the
owner's photos: a long brushed stainless box with a chrome handle down
each side and a lifting eye on top, between dark end plates (a stack at
its back against the bonnet, one at its front); the ballast's plates
stack on its front (the game draws them). Written as .blend and a
preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/weight_block.py

Sizes in metres; x forward (its back, against the frame's end, at
x = 0), y left, z up from its bottom. Material slots by name, for the
game to paint: stainless, frame (the dark plates), chrome.
"""
from parts import box, chrome, cylinder, export, frame, reset, socket, stainless, tube

# The stainless box [m]: length, width and height; the end plates a little
# bigger all round: the back stack's plates and thickness, the front's.
BOX_LENGTH_M = 0.3
BOX_WIDTH_M = 0.92
BOX_HEIGHT_M = 0.42
PLATE_LARGER_M = 0.03
BACK_PLATES = 3
PLATE_THICK_M = 0.045
PLATE_GAP_M = 0.004
FRONT_PLATE_M = 0.05


def build() -> float:
    width = BOX_WIDTH_M + 2.0 * PLATE_LARGER_M
    height = BOX_HEIGHT_M + 2.0 * PLATE_LARGER_M
    x = 0.0
    for i in range(BACK_PLATES):
        box(f"back_plate_{i}", (x + PLATE_THICK_M / 2.0, 0.0, height / 2.0),
            (PLATE_THICK_M - PLATE_GAP_M, width, height), frame(), 0.008)
        x += PLATE_THICK_M
    middle = x + BOX_LENGTH_M / 2.0
    box("box", (middle, 0.0, height / 2.0), (BOX_LENGTH_M, BOX_WIDTH_M, BOX_HEIGHT_M),
        stainless(), 0.012)
    x += BOX_LENGTH_M
    box("front_plate", (x + FRONT_PLATE_M / 2.0, 0.0, height / 2.0),
        (FRONT_PLATE_M, width, height), frame(), 0.01)
    x += FRONT_PLATE_M
    # A handle down each side and an eye on top to lift it by.
    for side in (-1.0, 1.0):
        y = side * (BOX_WIDTH_M / 2.0)
        z = height * 0.62
        half = BOX_LENGTH_M * 0.3
        tube("handle", [(middle - half, y, z), (middle - half, y + side * 0.04, z),
                        (middle + half, y + side * 0.04, z), (middle + half, y, z)], 0.012,
             chrome())
    eye = cylinder("lifting_eye", (middle, 0.0, height - PLATE_LARGER_M + 0.04), 0.04, 0.015,
                   chrome(), "y", 16)
    eye.scale = (1.0, 1.0, 1.0)
    return x


def main() -> None:
    reset()
    length = build()
    socket("socket_back", (0.0, 0.0, 0.0))
    export("weight_block", (length + 1.4, -1.3, 0.9), (length / 2.0, 0.0, 0.24))


if __name__ == "__main__":
    main()
