"""A Pro Stock's front weight block, built in Blender (bpy), after the
owner's photos: a heavy box with bevelled edges in the body's paint, an
inset stainless front plate with a handle bar and a pointed lip across
it, and dark weight plates hung on both sides. Written as .blend and a
preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/weight_block.py

Sizes in metres; x forward (its back, against the frame's end, at
x = 0), y left, z up from its bottom. Material slots by name, for the
game to paint: paint_main, chrome.
"""
import math
import os

import bpy  # first: bmesh and mathutils come with it
from mathutils import Vector

from bonnets import box, material, paint, socket

# The block [m]: depth (along), width and height, and its edges' bevel.
DEPTH_M = 0.4
WIDTH_M = 0.9
HEIGHT_M = 0.45
BEVEL_M = 0.035
# The stainless plate inset in its front: this far in from each edge [m].
PLATE_INSET_M = 0.06
# The handle across the plate: its height up the block (a share), its
# length and how far it stands out [m]; the lip in its middle.
HANDLE_AT = 0.58
HANDLE_LENGTH_M = 0.5
HANDLE_OUT_M = 0.05
LIP_M = 0.09


def build() -> None:
    box("block", (DEPTH_M / 2.0, 0.0, HEIGHT_M / 2.0), (DEPTH_M, WIDTH_M, HEIGHT_M), paint(), BEVEL_M)
    chrome = material("chrome", (0.9, 0.9, 0.92), 0.12, metallic=1.0)
    box("front_plate", (DEPTH_M + 0.004, 0.0, HEIGHT_M / 2.0),
        (0.012, WIDTH_M - 2.0 * PLATE_INSET_M, HEIGHT_M - 2.0 * PLATE_INSET_M), chrome, 0.006)
    z = HEIGHT_M * HANDLE_AT
    box("handle", (DEPTH_M + HANDLE_OUT_M, 0.0, z), (0.03, HANDLE_LENGTH_M, 0.035), chrome, 0.01)
    for side in (-1.0, 1.0):
        box("handle_post", (DEPTH_M + HANDLE_OUT_M / 2.0, side * HANDLE_LENGTH_M * 0.45, z),
            (HANDLE_OUT_M, 0.03, 0.03), chrome, 0.006)
        # The lip: a point in the handle's middle, rising to a peak.
        lip = box("lip", (DEPTH_M + HANDLE_OUT_M, side * LIP_M * 0.32, z + LIP_M * 0.25),
                  (0.03, LIP_M * 0.75, 0.03), chrome, 0.006)
        lip.rotation_euler = (side * math.radians(-35.0), 0.0, 0.0)


def preview(path: str) -> None:
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (1.9, -1.3, 0.9)
    aim = Vector((DEPTH_M / 2.0, 0.0, HEIGHT_M / 2.0))
    cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(40), 0, math.radians(30))
    bpy.context.collection.objects.link(sun)
    scene = bpy.context.scene
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.render.resolution_x = 640
    scene.render.resolution_y = 400
    scene.render.filepath = path
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.6, 0.65, 0.7, 1.0)
    scene.world = world
    bpy.ops.render.render(write_still=True)


def main() -> None:
    art, game = "art/models", "app/godot/assets/models"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    socket("socket_back", (0.0, 0.0, 0.0))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/weight_block.blend"))
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/weight_block.glb"), export_apply=True)
    preview(os.path.abspath(f"{art}/weight_block.png"))


if __name__ == "__main__":
    main()
