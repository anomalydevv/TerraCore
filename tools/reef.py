"""Run with the project's Blender in background. Forward -Y, length one metre."""
from pathlib import Path
from math import pi, sin, cos
import bpy, bmesh

root=Path(__file__).resolve().parents[1]/"assets"/"gear"
bpy.ops.wm.read_factory_settings(use_empty=True)
verts,faces,colors=[],[],[]
# Colour channels encode flank, fin and pearl weights for the fish shader.
def skin(rows,paint):
    n=len(rows[0])
    first=len(verts)
    for i,row in enumerate(rows):
        for j,p in enumerate(row):
            a=len(verts)
            verts.append(p)
            colors.append(paint(i,j,p) if callable(paint) else paint)
            if i:
                b=a+1 if j+1<n else a+1-n
                faces.append((a-n,b-n,b,a))
    faces.extend([tuple(reversed(range(first,first+n))),tuple(range(len(verts)-n,len(verts)))])

def oval(x,y,z,w,d,h,col):
    rows=[]
    for i in range(7):
        u=(i/6-.5)*3.12
        rows.append([(x+w*cos(u)*cos(t*pi/6),y+d*sin(u),z+h*cos(u)*sin(t*pi/6)) for t in range(12)])
    skin(rows,col)

def paint(i,j,p):
    x,y,z=p
    k=sin(j*pi/12)
    if k<-.54: return (.08,.02,.82)
    if abs(k)<.14 and 3<i<21: return (.12,.22,.63)
    shade=.38 if i in (6,10,14,18) and k>.05 else 1
    shade*=1-.59*max(0,k)
    return (shade,.016,.035 if k>0 else .16)

profile=[(-.44,.016,.024,-.021),(-.38,.062,.073,.002),(-.25,.095,.133,.012),
         (-.09,.106,.161,.015),(.04,.097,.143,.016),(.17,.062,.088,.008),
         (.27,.03,.045,.004),(.32,.02,.04,.002)]
rows=[]
for i,(a,b) in enumerate(zip(profile,profile[1:])):
    for k in range(3):
        y,w,h,z=[x+(v-x)*k/3 for x,v in zip(a,b)]
        rows.append([(w*cos(j*pi/12),y,z+h*sin(j*pi/12)) for j in range(24)])
skin(rows,paint)
def fin(path):
    # Double-sided tapered blades with a pale leading edge.
    skin([[(x-.005,y,z),(x+.005,y,z),(u+.001,v,w),(u-.001,v,w)]
          for x,y,z,u,v,w in path],
          lambda i,j,p:(.08,.76 if i%2 else .55,.19 if j>1 else .04))
for s in (-1,1):
    fin([(0,.26,0,0,.36,0),(0,.27,s*.026,0,.409,s*.048),
         (0,.31,s*.049,0,.474,s*.098),(0,.407,s*.113,0,.55,s*.164)])
    fin([(s*.09,-.19,-.014,s*.15,-.044,-.081),(s*.095,-.15,-.04,s*.17,.001,-.11),
         (s*.082,-.118,-.053,s*.15,-.01,-.122)])
    for radius,x,col in [(.037,.078,(.08,.54,.49)),(.025,.09,(.005,.005,.007)),(.008,.103,(0,0,1))]:
        oval(s*x,-.302-(.009 if radius<.01 else 0),.04+(.01 if radius<.01 else 0),radius*.52,radius,radius,col)
fin([(0,-.18,.13,0,-.08,.266),(0,-.106,.15,0,-.02,.238),(0,-.04,.14,0,.047,.217),
     (0,.02,.141,0,.101,.188),(0,.11,.096,0,.178,.138)])
fin([(0,.005,-.105,0,.11,-.18),(0,.08,-.09,0,.16,-.139),(0,.15,-.062,0,.2,-.1)])
oval(0,-.431,-.024,.03,.015,.006,(.032,.008,.014))
mesh=bpy.data.meshes.new("Reef perch")
mesh.from_pydata(verts,[],faces)
attr=mesh.color_attributes.new(name="Pigments",type="FLOAT_COLOR",domain="POINT")
for p,c in zip(attr.data,colors): p.color=(*c,1)
bm=bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
for p in mesh.polygons: p.use_smooth=True
obj=bpy.data.objects.new("Reef perch",mesh)
bpy.context.collection.objects.link(obj)
bpy.context.view_layer.objects.active=obj
obj.select_set(True)
bpy.ops.export_scene.gltf(filepath=str(root/"perch.glb"),export_format="GLB",export_vertex_color="ACTIVE",export_materials="NONE")
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/"Perch.blend"))
