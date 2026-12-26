"""Export the rig and its actions from the open source scene in background Blender."""
from pathlib import Path
import bpy


def export_glb(path):
    bpy.ops.export_scene.gltf(filepath=str(path), export_format='GLB',
                              export_yup=True,
                              export_animations=True, export_animation_mode='BROADCAST',
                              export_force_sampling=True, export_frame_range=False,
                              export_anim_slide_to_zero=True,
                              export_optimize_animation_size=False,
                              export_skins=True, export_cameras=False, export_lights=False)
    if not path.is_file():
        raise RuntimeError(f"Missing game export {path}")


if __name__ == "__main__":
    export_glb(Path(bpy.data.filepath).with_suffix(".glb"))
