from pathlib import Path
import bpy, math, random, sys
armor_only="--armor-only" in sys.argv
from math import sin,cos,pi
from mathutils import Vector
root=Path(__file__).resolve().parents[1]/'assets'/'gear'
bpy.ops.wm.read_factory_settings(use_empty=True)
def paint(name,c):
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.diffuse_color=(*c,1)
    m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=m.diffuse_color
    return m
def apply(m,scale):
    o=bpy.context.object
    o.scale=scale
    o.data.materials.append(m)
    return o
def egg(p,r,m):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2,location=p)
    return apply(m,r)
def box(p,r,m):
    bpy.ops.mesh.primitive_cube_add(size=2,location=p)
    o=apply(m,r)
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    mod=o.modifiers.new('Edges','BEVEL');mod.width=min(r)*.27;mod.segments=2
    bpy.ops.object.convert(target='MESH')
    return o
def export(name):
    objects=[o for o in bpy.context.scene.objects if o.type=='MESH' and not o.hide_get()]
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join()
    o=bpy.context.object
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    o.name=str(name)
    bpy.ops.export_scene.gltf(filepath=str(root/(str(name)+'.glb')),use_selection=True,export_format='GLB',export_animations=False)
    o.hide_set(True)
brown=paint('Walnut',(.21,.08,.025));tan=paint('Birch',(.64,.37,.17))
dark=paint('Obsidian',(.025,.019,.018));white=paint('Ivory',(.95,.91,.79));pink=paint('Rose',(.93,.42,.35))

def shell(rows,m,n=16,bevel=.002):
    verts=[]
    for z,a,b,y in rows:
        for k in range(n):
            t=(k+.5)*2*pi/n
            verts.append((a*cos(t),y+b*sin(t),z))
    faces=[]
    for r in range(len(rows)-1):
        for k in range(n):
            i=r*n+k
            j=r*n+(k+1)%n
            faces.append((i,j,j+n,i+n))
    faces.extend([tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))])
    mesh=bpy.data.meshes.new('Forged')
    mesh.from_pydata(verts,[],faces)
    o=bpy.data.objects.new('Forged',mesh)
    bpy.context.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active=o
    mesh.materials.append(m)
    mod=o.modifiers.new('Rolled edges','BEVEL')
    mod.width=bevel
    mod.segments=2
    bpy.ops.object.convert(target='MESH')

for tier,c in enumerate([(.56,.62,.69),(.49,.37,.68),(.09,.83,.91)]):
    metal=paint('Alloy',c);rim=paint('Rim',tuple(min(1,x*1.3+.15) for x in c))
    for j in range(0 if armor_only else 3):
        bpy.ops.import_scene.gltf(filepath=str(root/(str(13+j)+'.glb')))
        for ob in bpy.context.selected_objects:
            if ob.type=='MESH':
                for slot in ob.material_slots:
                    if 'Basalt' in slot.name:slot.material=metal
                    elif 'Knapped' in slot.name:slot.material=rim
        for h in [-.095,.065]:
            bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=.021,depth=.017,location=(0,0,h))
            apply(metal,(1,1,1))
        export(32+tier*7+j)

    shade=paint('Tempered',tuple(x*.45 for x in c))
    shell([(-.05,.184,.18,0),(.018,.18,.177,0),(.076,.135,.131,0),(.109,.061,.06,0)],metal)
    shell([(-.055,.19,.19,0),(-.032,.189,.187,0)],rim)
    box((0,-.184,-.078),(.014,.022,.046),metal)
    for sign in [-1,1]:
        box((sign*.143,-.078,-.088),(.024,.062,.061),shade).rotation_euler.z=sign*.42
        egg((sign*.112,-.151,-.044),(.008,)*3,dark)
    # Rolled brow, ridged crown and cheek guards with inset rivets.
    for k in range(-3,4):
        a=k*.33
        egg((.18*sin(a),-.18*cos(a),-.044),(.006,.006,.006),shade)
    for sign in (-1,1):
        box((sign*.147,-.085,-.078),(.025,.053,.052),metal).rotation_euler.z=sign*.36
        egg((sign*.168,-.09,-.081),(.01,.014,.012),rim)
    egg((0,0,.073),(.014,.135,.043),shade)
    export(35+tier*7)
    shell([(-.137,.133,.114,0),(-.04,.161,.174,-.009),(.044,.169,.181,-.009),(.107,.158,.126,0),(.139,.094,.087,0)],metal)
    for k in range(4):
        z=-.179+.038*k
        shell([(z,.184-.007*k,.192-.008*k,-.009),(z+.041,.177-.007*k,.185-.008*k,-.009)],shade if k==0 else metal)
    shell([(.122,.122,.111,0),(.144,.105,.097,0)],rim)
    for sign in [-1,1]:
        egg((sign*.155,0,.098),(.062,.115,.052),shade)
        box((sign*.052,-.175,.038),(.058,.008,.009),rim).rotation_euler.y=-sign*.42
    shell([(-.152,.188,.198,-.009),(-.121,.19,.197,-.009)],brown)
    box((0,-.204,-.137),(.031,.007,.021),rim)
    box((0,-.213,-.137),(.019,.004,.011),shade)
    for sign in (-1,1):
        for k in range(3):
            egg((sign*.168,0,.09-k*.029),(.062-k*.004,.121-k*.008,.036),metal if k!=1 else shade)
        for k in range(4):
            egg((sign*.105,-.161,-.146+k*.038),(.006,)*3,rim)
    box((0,-.194,.024),(.017,.008,.017),shade).rotation_euler.y=pi/4
    export(36+tier*7)
    shell([(-.101,.052,.051,0),(.05,.071,.068,0),(.102,.066,.068,0)],metal,12)
    for z,r in [(-.098,.056),(.069,.074)]:
        shell([(z,r,r,0),(z+.018,r,r,0)],shade,12)
    box((0,-.064,.002),(.009,.008,.091),rim).rotation_euler.x=.09
    egg((0,-.048,.065),(.066,.045,.065),metal)
    for z in (-.061,.021):
        shell([(z,.074,.073,0),(z+.013,.075,.074,0)],brown,16)
    export(37+tier*7)
    shell([(-.057,.074,.121,-.014),(-.033,.074,.121,-.014)],dark)
    shell([(-.034,.072,.119,-.014),(.005,.071,.112,-.014),(.034,.061,.065,.032),(.081,.062,.06,.034)],metal)
    for k in range(3):
        box((0,-.091+k*.025,.012+k*.009),(.058,.009,.007),rim if not k else shade)
    egg((0,-.077,-.001),(.073,.074,.041),metal)
    shell([(.049,.073,.075,.02),(.071,.076,.078,.02)],shade)
    export(38+tier*7)
if armor_only:
    print("Armor set complete")
    sys.exit(0)
for i,c in enumerate([(.74,.34,.14),(.63,.69,.71),(.5,.39,.74),(.18,.84,.96),(.98,.6,.08)]):
    m=paint('Refined',c)
    shell([(-.038,.18,.092,0),(.038,.148,.071,0)],m,4,.006)
    stamp=paint('Mint mark',tuple(x*.57 for x in c))
    for sign in [-1,1]:
        box((sign*.013,0,.038),(.005,.023,.001),stamp).rotation_euler.z=sign*.48
    export(27+i)
for i,c in enumerate([(.84,.18,.14),(.39,.15,.06)]):
    egg((0,0,0),(.115,.075,.039),paint('Meat',c))
    egg((.05,0,.03),(.025,.024,.012),white)
    export(53+i)
# Animal assets are generated separately by pasture.py.
bpy.context.preferences.filepaths.save_version=0
for i,o in enumerate(list(bpy.context.scene.objects)):
    o.hide_set(False)
    o.location=((i%7)*1.6,(i//7)*1.8,0)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Frontier.blend'))
