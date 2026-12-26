"""A smooth, featureless white mannequin with an uninterrupted shoulder and hip surface."""
from collections import defaultdict
from math import cos, sin

import bpy
import bmesh
import numpy as np

# The relaxed A-pose leaves space for painting the inner arm and shoulder.
SPREAD = .57
SHOULDER_X, SHOULDER_Z = .185, .615
ELBOW, WRIST = .212, .410


def arm_point(side, distance):
    return (side * (SHOULDER_X + distance * sin(SPREAD)), 0,
            SHOULDER_Z - distance * cos(SPREAD))


def arm_coords(x, z):
    dx, dz = abs(x) - SHOULDER_X, SHOULDER_Z - z
    return dx * cos(SPREAD) - dz * sin(SPREAD), dx * sin(SPREAD) + dz * cos(SPREAD)


def merge(a, b, radius):
    k = np.maximum(radius - np.abs(a - b), 0)
    return np.minimum(a, b) - k*k / (4*radius)


def oval(x, y, z, w, d, h, power=2):
    r = (abs(x/w)**power + abs(y/d)**power + abs(z/h)**power)**(1/power)
    return (r - 1) * min(w, d, h)


def body_field(x, y, z):
    x = abs(x)
    # A slightly pear-shaped torso and a short tapered neck.
    belly = oval(x, y + .01, z - .435, .207, .181, .188)
    chest = oval(x, y, z - .579, .176, .14, .139)
    neck = oval(x, y, z - .688, .097, .09, .108)
    trunk = merge(merge(belly, chest, .085), neck, .05)

    lateral, length = arm_coords(x, z)
    radius = .07 + .011 * np.exp(-((length - .05) / .12)**2)
    end = np.clip(length, 0, WRIST)
    arm = np.sqrt(lateral**2 + y**2 + (length - end)**2) - radius
    hand = oval(lateral, y + .008, length - .475, .077, .087, .096, 2.25)
    thumb = oval(lateral + .052, y + .078, length - .457, .041, .044, .061)
    arm = merge(arm, merge(hand, thumb, .024), .025)

    radius = .077 + .015 * np.clip((z - .14)/.19, 0, 1)
    leg = np.sqrt((x - .105)**2 + y**2 + (z - np.clip(z, .088, .35))**2) - radius
    foot = oval(x - .105, y + .039, z - .072, .091, .132, .072, 2.35)
    leg = merge(leg, foot, .021)
    return merge(merge(trunk, leg, .048), arm, .045)


def head_field(x, y, z):
    return oval(x, y + .012, z - .947, .246, .223, .232, 2.21)


def surface_nets(field, bounds, step):
    """One vertex per cut cell, at the mean of its surface intersections.
    Each sign-changing edge joins its four neighbouring cells into a quad.
    """
    origin = np.array([low for low, high in bounds])
    axes = [np.arange(low, high, step, dtype=np.float32) for low, high in bounds]
    values = field(*np.ix_(*axes))
    inside = values < 0
    cell_shape = tuple(n - 1 for n in values.shape)
    total = np.zeros((*cell_shape, 3), dtype=np.float32)
    hits = np.zeros(cell_shape, dtype=np.int8)
    faces = []
    basis = np.eye(3, dtype=np.int32)
    for axis in range(3):
        start = tuple(slice(0, -1) if j == axis else slice(None) for j in range(3))
        stop = tuple(slice(1, None) if j == axis else slice(None) for j in range(3))
        edges = np.argwhere(inside[start] != inside[stop])
        a = values[tuple(edges.T)]
        b = values[tuple((edges + basis[axis]).T)]
        cut = edges + (a / (a - b))[:, None] * basis[axis]
        u, v = basis[(axis + 1) % 3], basis[(axis + 2) % 3]
        quads = []
        for cell in (edges - u - v, edges - v, edges, edges - u):
            key = tuple(cell.T)
            total[key] += cut
            hits[key] += 1
            quads.append(np.ravel_multi_index(key, cell_shape))
        quads = np.stack(quads, axis=1)
        quads[a > 0] = quads[a > 0, ::-1]
        faces.append(quads)

    active = hits > 0
    points = origin + step * total[active] / hits[active, None]
    indices = active.ravel().cumsum() - 1
    return points.tolist(), indices[np.concatenate(faces)].tolist()


def ramp(x, a, b):
    t = max(0, min(1, (x - a) / (b - a)))
    return t*t*(3 - 2*t)


def body_weights(point):
    x, y, z = point
    suffix = '.R' if x < 0 else '.L'
    lateral, length = arm_coords(x, z)
    shoulder = ramp(abs(x) + .25*(SHOULDER_Z - z), .132, .249)
    # Separate the arm from the adjacent flank below the armpit.
    shoulder *= ramp(lateral, -.105, -.078)
    # Thumb vertices extend inside the lateral armpit cutoff. Past the
    # flank the entire palm must follow the wrist, never the hips.
    if abs(x)>.30 and length>.28:
        shoulder=1.0
    elbow = ramp(length, ELBOW - .082, ELBOW + .082)
    wrist = ramp(length, WRIST - .055, WRIST + .055)
    leg = (1 - shoulder) * (1 - ramp(z, .252, .39))
    knee = 1 - ramp(z, .165, .29)
    ankle = 1 - ramp(z, .074, .155)
    trunk = max(0, 1 - shoulder - leg)
    spine = ramp(z, .339, .566)
    return {
        "Arm" + suffix: shoulder * (1 - elbow),
        "Forearm" + suffix: shoulder * (elbow - wrist),
        "Hand" + suffix: shoulder * wrist,
        "Thigh" + suffix: leg * (1 - knee),
        "Shin" + suffix: leg * (knee - ankle),
        "Foot" + suffix: leg * ankle,
        "Hips": trunk * (1 - spine),
        "Chest": trunk * spine,
    }


def bind_surface(name, rig, material, field, bounds, step, weights):
    points, quads = surface_nets(field, bounds, step)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], quads)
    mesh.update()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    for _ in range(4):
        bmesh.ops.smooth_vert(bm, verts=bm.verts[:], factor=.6, use_axis_x=True,
                              use_axis_y=True, use_axis_z=True)
    assert all(e.is_manifold for e in bm.edges)
    bm.to_mesh(mesh)
    bm.free()
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent = rig
    groups = defaultdict(list)
    for v in mesh.vertices:
        # Match the four GPU influences in the editable file and the GLB.
        strongest = sorted(weights(v.co).items(), key=lambda pair: -pair[1])[:4]
        active = [(joint, w) for joint, w in strongest if w > .0005]
        total = sum(weight for _, weight in active)
        for joint, w in active:
            groups[joint, round(w / total, 5)].append(v.index)
    for (joint, weight), vertices in groups.items():
        group = obj.vertex_groups.get(joint) or obj.vertex_groups.new(name=joint)
        group.add(vertices, weight, 'REPLACE')
    obj.modifiers.new("Skin", 'ARMATURE').object = rig


def make_body(rig, material):
    bind_surface("Body", rig, material, body_field,
                 [(-.62, .62), (-.25, .25), (-.05, .86)], .011, body_weights)
    bind_surface("Head", rig, material, head_field,
                 [(-.28, .28), (-.26, .26), (.68, 1.22)], .014, lambda p: {"Head": 1})
