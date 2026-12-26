"""Build the wearable set and the hand tools in background Blender."""
import bpy, math
from pathlib import Path
from mathutils import Vector
from math import sin,cos,pi
bpy.ops.wm.read_factory_settings(use_empty=True)
root=Path(__file__).resolve().parents[1]/'assets'/'gear'
root.mkdir(exist_ok=True)
def material(name,rgb):
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.diffuse_color=(*rgb,1)
    m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=m.diffuse_color
    return m
wood=material('Heartwood',(.54,.245,.075))
light=material('Sapwood',(.85,.54,.22))
bark=material('Bark',(.29,.115,.042))
rock=material('Basalt',(.25,.31,.37))
edge=material('Knapped edge',(.62,.69,.71))
cord=material('Flax',(.78,.57,.28))
greens=[material('Pine',(.055,.215,.089)),material('Moss',(.185,.425,.112)),material('Fern',(.31,.53,.15))]
parts=[]
def add(m):
    o=bpy.context.object
    o.data.materials.append(m)
    parts.append(o)
    return o
def rod(a,b,r,m,r2=None,n=10):
    v=Vector(b)-Vector(a)
    bpy.ops.mesh.primitive_cone_add(vertices=n,radius1=r,radius2=r if r2 is None else r2,depth=v.length,location=(Vector(a)+Vector(b))/2)
    o=add(m)
    o.rotation_euler=v.to_track_quat('Z','Y').to_euler()
    return o
def ball(pos,scale,m):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2,location=pos)
    o=add(m);o.scale=scale
    return o
def prism(outline,y,m):
    n=len(outline)
    verts=[(x,d,z) for d in [-y,y] for x,z in outline]
    faces=[tuple(range(n)),tuple(reversed(range(n,2*n)))]
    faces += [(i,i+n,(i+1)%n+n,(i+1)%n) for i in range(n)]
    mesh=bpy.data.meshes.new('Carved')
    mesh.from_pydata(verts,[],faces)
    o=bpy.data.objects.new('Carved',mesh)
    bpy.context.collection.objects.link(o)
    bpy.context.view_layer.objects.active=o
    add(m)
    import bmesh
    bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:]);bm.to_mesh(mesh);bm.free()
    mod=o.modifiers.new('Honed','BEVEL');mod.width=.004;mod.segments=2
def finish(i):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:
        o.select_set(True)
        if o.modifiers:
            bpy.context.view_layer.objects.active=o
            bpy.ops.object.convert(target='MESH')
    bpy.context.view_layer.objects.active=parts[0]
    bpy.ops.object.join()
    obj=bpy.context.object
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    obj.name=['Branch','Ash shovel','Ash pick','Ash sword','Stone shovel','Stone pick','Stone sword','Crown','Mantle','Greaves','Boots'][i-9]
    bpy.ops.export_scene.gltf(filepath=str(root/f'{i}.glb'),use_selection=True,export_format='GLB',export_yup=True,export_animations=False)
    obj.location=((i-9)%4*.85,0,(i-9)//4*.9)
    parts.clear()
for i in range(9,16):
    typ=(i-10)%3
    mat,blade=(wood,light) if i<13 else (rock,edge)
    end=.37 if i==9 else [.29,.37,.105][typ]
    rod((0,0,-.137),(.004,0,.097),.016,bark,.014)
    rod((.004,0,.095),(0,.008,end),.014,wood,.017)
    if i==9:
        rod((.002,0,.18),(.056,.015,.236),.014,bark,.007)
        for j in range(6):
            a=j*1.047
            rod((.014*cos(a),.014*sin(a),-.12),(.004+.013*cos(a),.013*sin(a),.08),.0016,wood)
        ball((.001,0,.184),(.019,.018,.024),bark)
    elif typ==0:
        prism([(-.035,.26),(.035,.26),(.098,.32),(.087,.465),(0,.505),(-.087,.465),(-.098,.32)],.018,mat)
        prism([(-.088,.44),(0,.477),(.088,.44),(.085,.465),(0,.51),(-.085,.465)],.021,blade)
        rod((0,-.023,.274),(0,-.021,.441),.012,blade,.004)
    elif typ==1:
        for sign in [-1,1]:
            prism([(sign*x,z) for x,z in [(0,.31),(.088,.308),(.18,.266),(.221,.224),(.183,.306),(.104,.363),(0,.374)]],.024,mat)
            rod((sign*.17,0,.295),(sign*.23,0,.214),.025,blade,.002,6)
    else:
        rod((-.115,0,.091),(.115,0,.091),.021,bark)
        prism([(-.034,.097),(.034,.097),(.045,.41),(0,.535),(-.045,.41)],.016,mat)
        for k in [-1,1]:
            prism([(k*x,z) for x,z in [(.029,.113),(.036,.41),(0,.535),(.048,.411),(.039,.113)]],.017,blade)
        ball((0,0,-.135),(.026,.026,.032),mat)
    if i!=9:
        for j in range(8):
            z=-.071+.015*j
            rod((0,0,z),(0,0,z+.010),.019,cord if j%3==0 else bark)
        for j in range(3):
            z=end-.08+j*.012
            rod((0,.005,z),(0,.005,z+.009),.023,cord)
    finish(i)
for i,(rx,ry,h) in enumerate([(.185,.18,.09),(.15,.145,.129),(.064,.062,.075),(.07,.101,.054)],16):
    ball((0,0,0),(rx,ry,h),greens[0])
    for row in range(2):
        for j in range(14):
            a=(j+row*.5)*pi/7
            o=ball((rx*.91*cos(a),ry*.91*sin(a),h*(.32-.72*row)),(rx*.17,ry*.28,h*.62),greens[(j+row)%3])
            o.rotation_euler=(.12,-.38,a)
    for j in range(18):
        a=j*pi/9;b=(j+1)*pi/9
        rod((rx*1.08*cos(a),ry*1.08*sin(a),0),(rx*1.08*cos(b),ry*1.08*sin(b),0),.006,cord)
    finish(i)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Workshop.blend'))
