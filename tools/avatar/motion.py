"""Pose in Blender's rest axes, with a two-link solver for heel and toe contacts."""
from math import acos, atan2, cos, hypot, pi, sin, tau

import bpy
from mathutils import Euler, Quaternion, Vector
from avatar.model import SPREAD, ELBOW, WRIST, arm_point

SIDES = [(-1, ".R"), (1, ".L")]
HIP, KNEE, ANKLE = .380, .226, .084
THIGH, SHIN = HIP - KNEE, KNEE - ANKLE
# name, frames at 30 Hz (excluding loop closure), distance, stance fraction
CYCLES = [("Idle", 96, 0, 0), ("Walk", 16, .88, .50),
          ("Run", 12, 1.80, .215), ("Reach", 32, 0, 0)]


def make_rig():
    data = bpy.data.armatures.new("Biped")
    obj = bpy.data.objects.new("Avatar", data)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')

    def bone(name, parent, head, tail):
        joint = data.edit_bones.new(name)
        if parent:
            joint.parent = data.edit_bones[parent]
        joint.head, joint.tail = head, tail

    bone("Hips", None, (0, 0, HIP), (0, 0, .438))
    bone("Chest", "Hips", (0, 0, HIP), (0, 0, .684))
    bone("Head", "Chest", (0, 0, .72), (0, 0, 1.152))
    for side, suffix in SIDES:
        x = side * .105
        bone("Thigh" + suffix, "Hips", (x, 0, HIP), (x, 0, KNEE))
        bone("Shin" + suffix, "Thigh" + suffix, (x, 0, KNEE), (x, 0, ANKLE))
        bone("Foot" + suffix, "Shin" + suffix, (x, 0, ANKLE), (x, -.156, .054))
        bone("Arm" + suffix, "Chest", arm_point(side, 0), arm_point(side, ELBOW))
        bone("Forearm" + suffix, "Arm" + suffix, arm_point(side, ELBOW), arm_point(side, WRIST))
        bone("Hand" + suffix, "Forearm" + suffix, arm_point(side, WRIST), arm_point(side, .51))
    bpy.ops.object.mode_set(mode='OBJECT')
    data.display_type = 'STICK'
    obj.show_in_front = True
    return obj


def foot_path(phase, stride, stance, run):
    # The stance foot travels backwards at constant speed in character space.
    t = (phase + stance / 2) % 1.0
    if t <= stance:
        return stride * (stance / 2 - t), 0, 0
    u = (t - stance) / (1 - stance)
    sweep = -cos(pi * u) * stride * stance / 2
    if run:
        # Tuck the trailing foot early, then open the knee before landing.
        lift = .113 * sin(pi * u) * (1 + .65 * sin(tau * u))
        toe = .76 * sin(tau * u) * sin(pi * (u ** .7))
        return sweep - .043 * sin(tau * u), lift, toe
    return sweep, .087 * sin(pi * u) ** 2, .25 * sin(tau * u) * sin(pi * u)


def leg_pose(rotate, suffix, forward, height, pitch, hips):
    # Limit extension so the feet do not pop when the knee becomes straight.
    drop = hips - ANKLE - height
    length = max(abs(THIGH - SHIN) + .0001, min(THIGH + SHIN - .0001, hypot(forward, drop)))
    knee = acos((length ** 2 - THIGH ** 2 - SHIN ** 2) / (2 * THIGH * SHIN))
    thigh = -atan2(forward, drop) - atan2(SHIN * sin(knee), THIGH + SHIN * cos(knee))
    rotate("Thigh" + suffix, thigh)
    rotate("Shin" + suffix, knee)
    rotate("Foot" + suffix, pitch - thigh - knee)


def key_pose(rig, name, phase, stride, stance, frame):
    def rotate(joint, x=0, y=0, z=0):
        bone = rig.pose.bones[joint]
        rest = bone.bone.matrix_local.to_quaternion()
        rotation = Euler((x, y, z)).to_quaternion()
        # Arm motion is authored from vertical, independent of the skin's A-pose.
        if joint.startswith(("Arm.", "Forearm.", "Hand.")):
            side = 1 if joint.endswith(".L") else -1
            spread = Quaternion((0, 1, 0), -side * SPREAD)
            rotation = rotation @ spread.inverted()
            if not joint.startswith("Arm."):
                rotation = spread @ rotation
        bone.rotation_quaternion = rest.inverted() @ rotation @ rest
        bone.keyframe_insert("rotation_quaternion", frame=frame, group=joint)

    def offset(joint, delta):
        bone = rig.pose.bones[joint]
        bone.location = bone.bone.matrix_local.to_quaternion().inverted() @ Vector(delta)
        bone.keyframe_insert("location", frame=frame, group=joint)

    t = phase * tau
    run = name == 'Run'
    reaching = name == 'Reach'
    sway, breath = sin(t), cos(t)
    if stride:
        hips = (.293 + .097 * sway ** 2) if run else (.37 - .089 * sway ** 4)
        lean = (.255 if run else .089) + .033 * sin(2 * t - .5)
        roll = (.105 if run else .075) * breath
        twist = (.187 if run else .116) * sway
        bounce = cos(2 * t - .55)
        offset("Hips", ((.012 if run else .024) * breath, 0, hips - HIP))
    else:
        hips = .373 + .004 * breath
        lean, roll, twist = .022 * breath, .034 * sway, .027 * sway
        bounce = sin(t - .65)
        offset("Hips", (.006 * sway, 0, hips - HIP))
    rotate("Chest", lean, roll, twist)
    rotate("Head", -.82 * lean + .033 * bounce, -.56 * roll + .027 * sway,
           -.7 * twist + (.13 * sin(t + .25) if not stride else 0))
    for side, suffix in SIDES:
        if stride:
            foot = foot_path(phase + (.5 if side < 0 else 0), stride, stance, run)
            swing = -side * sin(t - .12)
            shoulder = (.91 if run else .55) * swing + (.23 if run else .047)
            elbow = (-1.03 if run else -.43) + .145 * swing
            outward = (.39 if run else .33) + .063 * sin(t + .52) * side
        elif reaching:
            foot = (0, 0, 0)
            shoulder = -1.324 + side * .179 * sway
            elbow = -.827 - side * .081 * sway
            outward = .22
        else:
            foot = (0, 0, 0)
            shoulder = .083 + .067 * side * cos(t - .62)
            elbow, outward = -.31 + .057 * sway, .345 + .035 * breath
        leg_pose(rotate, suffix, *foot, hips)
        rotate("Arm" + suffix, shoulder, -side * outward, side * (.318 if reaching else .021))
        rotate("Forearm" + suffix, elbow, side * .074, -side * (.35 if reaching else .08))
        rotate("Hand" + suffix, .082 * sin(t - .47) * side, side * .095,
               side * (-.31 if reaching else .122))


def make_clips(rig):
    rig.animation_data_create()
    for name, count, stride, stance in CYCLES:
        action = bpy.data.actions.new(name=name)
        action.use_fake_user = True
        rig.animation_data.action = action
        for i in range(count + 1):
            key_pose(rig, name, i / count, stride, stance, i + 1)
        for curve in action.fcurves:
            for key in curve.keyframe_points:
                key.interpolation = 'LINEAR'
    rig.animation_data.action = bpy.data.actions["Idle"]
    bpy.context.scene.frame_set(1)
