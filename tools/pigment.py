"""Blender source for a loose heap of ground pigment, exported in metres."""
import bpy, bmesh, random
from math import sin,cos,tau,sqrt,exp
from mathutils import Vector
from pathlib import Path
base=Path(__file__).resolve().parents[1]
out=base/'assets/forge'
bpy.ops.wm.read_factory_settings(use_empty=True)
rng=random.Random(247)
scene=bpy.context.scene
# A rounded peak, two slumped shoulders and a feathered apron of powder.
def surface(t,a):
    radius=.445*t*(1+.085*sin(3*a+.45)+.053*cos(5*a)+.031*sin(9*a+t))
    x,y=radius*cos(a),radius*sin(a)*.87
    q=sqrt((x+.067)**2+((y-.027)*1.13)**2+.002)
    h=.324*max(0,1.075-2.50*q)**1.34
    h+=.082*exp(-65*((x-.158)**2+(y+.056)**2))
    h+=.046*exp(-90*((x+.15)**2+(y+.144)**2))
    h+=.022*cos(6*a+3*t)*sin(t*3.14)+.009*sin(12*a-t*6)*t
    h+=.011*sin(x*31+sin(y*18))*cos(y*29)+.005*sin(68*y+32*x)
    return (x,y,-.178+max(.003,h+.022)*(1-t**5))
n,rings=64,20
v=[surface(0,0)]
faces=[]
for j in range(1,rings+1):
    for i in range(n):
        v.append(surface(j/rings,tau*i/n))
        k=1+(j-1)*n+i
        l=1+(j-1)*n+(i+1)%n
        faces.append((0,k,l) if j==1 else (k-n,k,l,l-n))
v.append((0,0,-.185))
for i in range(n):
    faces.append((len(v)-1,1+(rings-1)*n+(i+1)%n,1+(rings-1)*n+i))
mesh=bpy.data.meshes.new('Fine powder')
mesh.from_pydata(v,[],faces)
bm=bmesh.new()
bm.from_mesh(mesh)
for i in range(186):
    a=rng.random()*tau
    t=rng.uniform(.18,.96) if i<108 else rng.uniform(.98,1.18)
    p=Vector(surface(t,a))
    rad=rng.uniform(.002,.011)*(1 if i<120 else .65)
    p.z=p.z if t<1 else -.186+rad*.44
    grain=bmesh.ops.create_icosphere(bm,subdivisions=1,radius=rad)
    for g in grain['verts']:
        g.co.z*=.64
        g.co.x*=rng.uniform(.88,1.24)
        g.co+=p
bm.to_mesh(mesh)
bm.free()
mesh.update()
for poly in mesh.polygons: poly.use_smooth=True
ob=bpy.data.objects.new('Pigment | crushed madder',mesh)
scene.collection.objects.link(ob)
ob.select_set(True)
bpy.context.view_layer.objects.active=ob
bpy.ops.export_scene.gltf(filepath=str(out/'pigment.glb'),use_selection=True,export_format='GLB',export_normals=True,export_materials='NONE',export_animations=False)
# Studio material used by the editable Blender original.
m=bpy.data.materials.new('Madder | velvet dust')
m.use_nodes=True
nodes=m.node_tree.nodes
bsdf=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
bsdf.inputs['Base Color'].default_value=(.59,.013,.018,1)
bsdf.inputs['Roughness'].default_value=.89
noise=nodes.new('ShaderNodeTexNoise')
noise.inputs['Scale'].default_value=187
bump=nodes.new('ShaderNodeBump')
bump.inputs['Strength'].default_value=.52
bump.inputs['Distance'].default_value=.006
m.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
m.node_tree.links.new(bump.outputs['Normal'],bsdf.inputs['Normal'])
mesh.materials.append(m)
scene.world=bpy.data.worlds.new('Studio')
scene.world.color=(.22,.25,.34)
def aim(o,p):
    o.location=p
    o.rotation_euler=(-Vector(p)).to_track_quat('-Z','Y').to_euler()
for p,power,size in [((-1,-.65,1.6),58,1.15),((.6,1,1.1),39,.65)]:
    bpy.ops.object.light_add(type='AREA')
    lamp=bpy.context.object
    lamp.data.energy=power
    lamp.data.size=size
    aim(lamp,p)
bpy.ops.mesh.primitive_plane_add(size=12,location=(0,0,-.186))
floor=bpy.data.materials.new('Slate')
floor.diffuse_color=(.044,.053,.07,1)
bpy.context.object.data.materials.append(floor)
bpy.ops.object.camera_add()
scene.camera=bpy.context.object
aim(scene.camera,(.92,-1.58,.79))
scene.camera.data.lens=45
scene.render.engine='CYCLES'
scene.cycles.samples=12
scene.cycles.use_denoising=True
scene.render.resolution_x=800
scene.render.resolution_y=520
scene.render.resolution_percentage=100
scene.render.filepath=str(base/'build/pigment-studio.png')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Pigment.blend'))
bpy.ops.render.render(write_still=True)
