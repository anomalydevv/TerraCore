"""Run inside background Blender against the saved source file."""
import bpy
import numpy as np

rig = bpy.data.objects["Avatar"]
body = bpy.data.objects["Body"]
head = bpy.data.objects["Head"]
scene = bpy.context.scene


def vertices(obj):
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    points = evaluated.data.vertices
    data = np.empty(len(points)*3, dtype=np.float32)
    points.foreach_get("co", data)
    return data.reshape((-1, 3))


for mesh in (body, head):
    assert mesh.parent == rig
    assert all(len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < .0001
               for v in mesh.data.vertices)
    assert tuple(mesh.data.materials[0].diffuse_color) == (1, 1, 1, 1)

for name in ("Idle", "Walk", "Run", "Reach"):
    clip = bpy.data.actions[name]
    rig.animation_data.action = clip
    start, end = map(int, clip.frame_range)
    lowest = []
    for frame in range(start, end + 1):
        scene.frame_set(frame)
        pose = np.concatenate([vertices(body), vertices(head)])
        assert np.all(np.isfinite(pose))
        if frame == start:
            reference = pose
            if name == "Idle":
                assert 1.15 < max(pose[:, 2]) < 1.20
        lowest.append(min(pose[:, 2]))
    assert np.allclose(reference, pose, atol=1e-5), f"{name} loop seam"
    assert min(lowest) >= -.001 and min(lowest) < .001
    if name == "Run":
        assert max(lowest) > .03
    else:
        assert max(lowest) < .001
    print(name, "OK", end - start, "frames")
