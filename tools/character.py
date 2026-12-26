"""Build the editable mannequin and runtime GLB with Blender 4.3 in background mode."""
from pathlib import Path
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from avatar.model import make_body
from avatar.motion import make_clips, make_rig, CYCLES
from avatar.export import export_glb


def main():
    if not bpy.app.background:
        raise RuntimeError("Run in a separate background Blender process")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.name = 'Avatar'
    scene.render.fps = 30
    scene.frame_end = CYCLES[0][1]
    scene.render.film_transparent = True
    bpy.context.preferences.filepaths.save_version = 0
    mat = bpy.data.materials.new("Soft White")
    mat.use_nodes = True
    mat.diffuse_color = (1, 1, 1, 1)
    nodes = mat.node_tree.nodes
    shader = next(node for node in nodes if node.type == 'BSDF_PRINCIPLED')
    shader.inputs["Roughness"].default_value = .64
    shader.inputs[0].default_value = mat.diffuse_color

    rig = make_rig()
    make_body(rig, mat)
    make_clips(rig)
    rig.select_set(False)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.region_3d.view_location = (0, 0, .59)
            space.region_3d.view_distance = 2.15
            space.region_3d.view_rotation = Vector((-.45, 1, -.215)).to_track_quat('-Z', 'Y')
            space.overlay.show_overlays = False
            space.shading.color_type = 'MATERIAL'
            space.shading.show_cavity = True
    output = HERE.parent / 'assets'
    output.mkdir(exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / 'Avatar.blend'))
    export_glb(output / 'Avatar.glb')


if __name__ == '__main__':
    main()
