import bpy,os,struct
from math import pi,cos,sin
from mathutils import Vector
bpy.ops.wm.read_factory_settings(use_empty=True)
root=os.path.dirname(os.path.dirname(__file__))
out=os.environ.get('RELAY_FORGE_OUT',os.path.join(root,'assets','forge'))
os.makedirs(out,exist_ok=True)
palette='181c26 343742 515462 777d87 b1bbc1 e0e1cc 713727 ae4f2f dc7540 ffaa66 95602a d99a42 ffd77a 175053 277878 50aba0 6c4434 965d39 c3854a ff4416 ff9626 ffe07a 38633a 81a848 7c8589 9ea3a5'.split()
palette.extend('79ae50 3c7143 b3db62 633c89 352646 ad6ace f14b56 613829 e5d6af f69a98 bf555e ffb7aa fff5d9 c4b9a2 986444 d99e65 241e32'.split())
mats=[]
for i,h in enumerate(palette):
 m=bpy.data.materials.new('Enamel %02d'%i)
 m.diffuse_color=[(v/255)**2.2 for v in bytes.fromhex(h)]+[1]
 mats.append(m)
atlas=bpy.data.images.load(os.path.join(root,'assets','forge','enamel.png'))
atlas.pack()
paint=bpy.data.materials.new('Workshop | 32 px')
paint.use_nodes=True
nodes=paint.node_tree.nodes
shader=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
tex=nodes.new('ShaderNodeTexImage')
tex.image=atlas
tex.interpolation='Closest'
tex.location=(-410,280)
paint.node_tree.links.new(tex.outputs[0],shader.inputs['Base Color'])
paint.node_tree.links.new(tex.outputs['Alpha'],shader.inputs['Alpha'])
mats.append(paint)
objects=[]
def start(name,x,y,z=0):
 global V,F,C,UV,part,offset
 V,F,C,UV=[],[],[],[]
 part=name
 offset=(x,y,z)
def face(p,c,uv=None):
 if part.startswith(("Pillar","Ashlar","Plinth","StoneStairs","Balustrade","Rosette")):
  c={2:-48,3:-49,4:-50,5:-51,24:-52,25:-53,11:brass}.get(c,c)
  if c<=-48:
   # Project stone from the dominant plane. No distortion at end caps.
   n=(Vector(p[1])-Vector(p[0])).cross(Vector(p[2])-Vector(p[0]))
   skip=max(range(3),key=lambda j:abs(n[j]))
   u,v=[j for j in range(3) if j!=skip]
   uv=[(.5+a[u]/32,.5-a[v]/32) for a in p]
 # Keep a constant texel density on long boards and narrow edges. Crop
 # the swatch instead of squeezing a square grain onto each thin face.
 if uv is None and len(p)==4 and c in (-1,-2,-3,-4,-5,-6,-10,-12,-15,-16,-18,-19,-22,-24,-28,-29,-30,-31,-48,-49):
  a,b=[min(1,(Vector(p[j])-Vector(p[0])).length/32) for j in (1,3)]
  u=.5-a/2;v=.5-b/2
  uv=[(u,v+b),(u+a,v+b),(u+a,v),(u,v)]
 UV.append(uv or [(0,1),(1,1),(1,0),(0,0)])
 k=len(V);V.extend((x/32,-z/32,y/32) for x,y,z in p)
 F.append(tuple(range(k,k+len(p))));C.append(c)
def end():
 mesh=bpy.data.meshes.new(part)
 if part.startswith(('Heater','Pump','Boiler','SteamFrame','Depot','Egg')):
  # Share corners in the editable Blender mesh. UV seams are per face.
  points={v:i for i,v in enumerate(dict.fromkeys(V))}
  mesh.from_pydata(list(points),[],[tuple(points[V[i]] for i in poly) for poly in F])
 else:
  mesh.from_pydata(V,[],F)
 for m in mats:mesh.materials.append(m)
 uv=mesh.uv_layers.new(name='Enamel')
 for p,c,coords in zip(mesh.polygons,C,UV):
  tile=-c if c<0 else 0
  p.material_index=len(mats)-1 if tile else c
  for loop,(u,v) in zip(p.loop_indices,coords):
   uv.data[loop].uv=((32*(tile%8)+.3+31.4*u)/256,1-(32*(tile//8)+.3+31.4*v)/atlas.size[1])
 mesh.update()
 ob=bpy.data.objects.new(part,mesh)
 bpy.context.collection.objects.link(ob)
 ob.location=offset
 objects.append(ob)
def box(x,y,z,w,h,d,c,along_z=False):
 v=[(x+(i%2-.5)*w,y+((i//2)%2-.5)*h,z+(i//4-.5)*d) for i in range(8)]
 for k,f in enumerate([(1,0,2,3),(4,5,7,6),(0,1,5,4),(6,7,3,2),(0,4,6,2),(5,1,3,7)]):
  # Orient the lengthwise grain of drives, pipes and grips.
  if k>=4 and along_z: f=f[1:]+f[:1]
  material=c[k] if isinstance(c,list) else c
  if part.startswith(("Joinery","BuildCrafter","Coffer")) and material in (oak,walnut,ash,grip):
   # Direction of the grain follows the length of each board.
   if (Vector(v[f[0]])-Vector(v[f[1]])).length>(Vector(v[f[0]])-Vector(v[f[3]])).length:
    f=f[1:]+f[:1]
  if material is not None:face([v[i] for i in f],material)
# Cross sections are in 1/32 block units. The local Z axis is the drive
# axis. Turning a profile upright changes the axis to world Y.
steel,iron,copper,oak,walnut,patina,glass,rolled_copper,rolled_steel=range(-1,-10,-1)
brass,bright,black,cast,bronze,ochre,endgrain,deck,grip,enamel,satin,post,water,surface=range(-10,-24,-1)
S=(-1,1)

def outline(cut=0,n=8):
 if cut:
  a=1-cut
  return [(a,-1),(1,-a),(1,a),(a,1),(-a,1),(-1,a),(-1,-a),(-a,-1)]
 return [(cos((i+.5)*2*pi/n),sin((i+.5)*2*pi/n)) for i in range(n)]

def turned(x,y,z,rings,ends,cut=0,n=8,up=False,grain=None):
 # Every ring specifies distance, radius and the material leading to it.
 # End caps get planar UVs, so a bevel does not stretch the face texture.
 path=outline(cut,n)
 def layer(t,r):
  if up:return [(x+a*r,y+t,z-b*r) for a,b in path]
  return [(x+a*r,y+b*r,z+t) for a,b in path]
 uv=[(.5+.5*a,.5-.5*b) for a,b in path]
 previous=rings[0][0]
 low=layer(*rings[0][:2])
 if ends[0] is not None:face(low[::-1],ends[0],uv[::-1])
 for t,r,c in rings[1:]:
  high=layer(t,r)
  for i in range(len(path)):
   j=(i+1)%len(path)
   wrap=None
   if grain and previous>=grain[0] and t<=grain[1]:
    # Continuous cylindrical UVs keep the grain intact across the palm swell.
    u,v=i/len(path),(i+1)/len(path)
    bottom,top=[(grain[1]-p)/(grain[1]-grain[0]) for p in (previous,t)]
    wrap=[(u,bottom),(v,bottom),(v,top),(u,top)]
   face([low[i],low[j],high[j],high[i]],c,wrap)
  low=high
  previous=t
 if ends[1] is not None:face(low,ends[1],uv)

def disc(x,y,z,r,h,c,cut=0,n=8,up=False):
 turned(x,y,z,[(-h/2,r),(h/2,r,c)],(c,c),cut,n,up)

def drive(x,y,lo,hi):
 # Long machined flats and a small edge break preserve the square section.
 turned(x,y,0,[(lo,3.6),(lo+.42,4,steel),(lo+1.8,4,satin),
                (lo+2.25,4,iron),(hi-2.25,4,bright),(hi-1.8,4,iron),
                (hi-.42,4,satin),(hi,3.6,steel)],(endgrain,endgrain),cut=.14)

def bearing(z,side):
 # The visible square drive clears a stationary octagonal bronze bushing.
 disc(0,0,z,8.7,1.1,iron,cut=.39)
 disc(0,0,z+side*.63,7.35,.48,brass,cut=.39)
 disc(0,0,z+side*.88,6.15,.23,black,cut=.39)

start('Union',-2,0,.55)
box(0,0,0,10.5,10.5,10.5,bronze)
end()
start('Socket',-2,0,.55)
turned(0,0,0,[(4.35,5.8),(5.9,5.8,bronze),(6.6,4.6,copper),(12,4.6,copper),
              (12,5.5,iron),(13,5.5,iron),(13.3,6,brass),(15.55,6,copper),(16,5.5,bronze)],
       (None,bronze),n=12)
disc(0,0,16,4.05,.03,black,n=12)
end()
for i,(name,metal) in enumerate([('CopperSheet',rolled_copper),('SteelSheet',rolled_steel)]):
 start(name,-2,-1+i*.91,.04)
 box(0,0,0,29,2.6,23,metal)
 end()

start('Dynamo',-.75,0,.5)
# A cast motor with axial cooling fins and a terminal enclosure.
disc(0,0,0,12.75,22,patina,cut=.5)
for side in S:
 disc(0,0,side*11.8,13.9,3.2,iron,cut=.5)
 disc(0,0,side*13.55,12.55,.7,cast,cut=.5)
 disc(0,0,side*9.75,13.25,.9,brass,cut=.5)
 bearing(side*14.05,side)
 box(0,-13.95,side*9.7,29,4.1,6,cast)
 for h in (-6,-3,0,3,6):
  box(side*13,h,0,2.5,1.4,18.6,[patina,patina,iron,patina,enamel,enamel])
box(0,12.95,0,15,3.6,14,iron)
box(0,15,0,13.4,1.2,12.6,enamel)
for x in (-5,5):disc(x,15.7,0,.85,.52,brass,n=6,up=True)
end()
start('Spindle',-.75,0,.5)
drive(0,0,-16,16)
end()

start('Press',.55,0,.69)
# Recessed timber cheeks between clipped castings. The band at the top
# identifies the working end even when the machine is seen from behind.
box(0,0,0,28,22.4,27,[walnut,walnut,iron,iron,walnut,walnut])
for sign in S:
 turned(0,0,0,[(sign*12-1.95,15.15),(sign*12-1.3,15.95,iron),
                (sign*12+1.3,15.95,cast),(sign*12+1.95,15.15,satin)],
        (iron,deck),cut=.115,up=True)
 disc(0,sign*9.88,0,14.96,.65,ochre,cut=.125,up=True)
 bearing(sign*14.22,sign)
 for x in S:
  for y in S:
   disc(x*6.8,y*6.8,sign*13.85,.87,.92,steel,n=6)
# Four pillars protect the recessed edges, with forged heads on the rails.
for x in S:
 for z in S:
  disc(13*x,0,13*z,2.03,20.4,post,cut=.275,up=True)
  for h in (-12,12):
   disc(12.6*x,h,15.98*z,.83,.38,steel,n=6)
   box(x*15.98,h,z*12.6,.38,1.34,1.34,steel)
  disc(12.2*x,14.08,12.2*z,1.14,.48,iron,n=6,up=True)
  disc(12.2*x,14.37,12.2*z,.78,.28,steel,n=6,up=True)
# The moving square ram passes through a fixed brass guide.
disc(0,14.29,0,9.25,1.05,iron,cut=.21,up=True)
disc(0,14.99,0,7.96,.64,brass,cut=.185,up=True)
disc(0,15.37,0,6.68,.22,black,cut=.155,up=True)
end()
start('Ram',.55,0,.69)
# Keep the working face at -21, or -46.5 at bottom dead centre.
turned(0,0,0,[(-15.6,5.72),(23.5,5.72,oak),(24.4,6.02,ochre),
               (27.15,6.02,cast),(28,5.25,steel)],(None,deck),cut=.12,up=True)
turned(0,0,0,[(-21,10),(-20.28,11,satin),(-17.2,11,iron),
               (-16.7,10.5,cast),(-16.7,9.4,black),(-15.6,9.4,satin),
               (-14.85,8.15,cast)],(iron,deck),cut=.14,up=True)
end()
start('Kiln',1.88,0,.5)
box(0,0,-1,31.6,31.6,29.8,1)
for s in S:
 for j in range(5):
  for k in range(3):
   box(15.7*s,-12+j*6,-10+k*10,.55,5.5,9.5,[2,3,2,16][(k+3*j)%4])
 for j in (-13,11):
  box(0,j,0,32.1,2.4,32,6);box(0,j+.5,0,32.2,1,32.1,8)
  for t in S:box(13*t,j,16,1.6,1.6,.6,12)
 box(s*13,0,14.7,5,20,2,3)
 for j in (-7,6):box(s*12,j,15.8,3,3,1,11)
box(0,0,14,21,20,1,0)
for j in range(-3,4):box(j*3,-5,15.5,1,5,1,2)
for j in (-9,8):box(0,j,15,22,3,2,3)
box(0,5.8,15,18,1.5,2,10)
for j in range(-2,3):box(0,15.91,j*5,28,.2,4.7,2 if j%2 else 3)
box(0,16,0,18,.45,18,1)
for j in range(-3,4):box(j*2.3,16.3,0,1.3,.4,16,10)
end()
start('Embers',1.88,0,.5)
for j in range(-4,5):
 h=[3,6,4,9,7,5,10,4,3][j+4]
 for k,c in enumerate([19,20,21]):
  u=max(1,h-2*k)
  box(j*2,-6+u/2,14.65+k*.2,2,u,.25,c)
end()
start('Billet',.55,0,.5)
box(0,0,0,13,3,9,4)
box(0,1.5,0,11,1,7,5)
end()
start('Reservoir',1.82,0,.5)
# Keep the caps flush across tank groups. No repeated rim on shared sides.
for side in S:
 outer=[None,iron] if side>0 else [iron,None]
 inner=[iron,None] if side>0 else [None,iron]
 box(0,side*14.5,0,32,3,32,[copper,copper,*outer,copper,copper])
 box(0,side*12.5,0,32,1,32,[iron,iron,*inner,iron,iron])
end()

start('HandCrank',0,1.1,.53)
drive(0,0,-16,-1.9)
disc(0,0,-2.65,5.35,2.1,iron,cut=.36)
disc(0,0,-1.45,4.97,1,brass,cut=.38)
# Forged, tapered web between the pivot and the wooden grip.
def arm(x0,x1,w0,w1,lo,hi,material):
 edge=[(x0,-w0),(x1,-w1),(x1,w1),(x0,w0)]
 a=[(x,y,lo) for x,y in edge]
 b=[(x,y,hi) for x,y in edge]
 face(a[::-1],iron)
 face(b,material)
 for i in range(4):face([a[i-1],a[i],b[i],b[i-1]],material)
arm(0,10.55,3.25,2.2,-.98,2.23,cast)
arm(2.36,10,1.38,.9,2.22,2.58,satin)
disc(0,0,.84,4.03,3.72,cast,cut=.39)
disc(0,0,2.8,2.93,.8,iron,cut=.34)
disc(0,0,3.44,2.03,.68,brass,n=6)
# The silhouette flares slightly towards the palm stop.
turned(10.55,0,0,[(-1.4,2.24),(-.94,2.95,satin),(2.62,2.95,cast),
        (3.06,2.35,iron),(4,2.35,brass),(4.3,2.12,bronze),
        (4.94,2.77,oak),(6.12,2.77,grip),(7.1,2.35,oak),
        (12.25,2.56,grip),(13.53,3.05,grip),(14.89,3.05,oak),
        (15.62,2.4,oak)],(iron,oak),n=10,grain=(4.3,15.62))
disc(10.55,0,15.67,1.19,.24,brass,n=8)
end()
start('Pane',1.82,0,.5)
face([(-16,-12,15.94),(16,-12,15.94),(16,12,15.94),(-16,12,15.94)],glass)
end()
for k in range(1,4):
 pane=objects[-1].copy()
 pane.rotation_euler.z=k*pi/2
 bpy.context.collection.objects.link(pane)
start('TankCorner',1.82,0,.5)
# Only one calibrated rail per exterior face, never across the joined glass.
box(-14.78,0,14.78,2.5,24,2.5,post)
for y in S:
 disc(-14.46,12.76*y,14.46,1.69,5.65,bronze,cut=.22,up=True)
 disc(-14.46,10.42*y,14.46,1.74,.85,brass,cut=.22,up=True)
 box(-14.39,14.18*y,16.19,1.26,1.24,.22,brass)
 box(-16.19,14.18*y,14.39,.22,1.24,1.26,brass)
for j in range(-3,4):
 w=1.65 if j%2==0 else .93
 box(-13.5-w/2,j*2.5,16.09,w,.41,.14,brass)
end()
for k in range(1,4):
 guard=objects[-1].copy()
 guard.rotation_euler.z=k*pi/2
 bpy.context.collection.objects.link(guard)
start('Hatch',1.82,0,.5)
disc(0,16.19,0,6.49,.82,iron,cut=.37,up=True)
disc(0,16.91,0,5.42,.99,copper,cut=.37,up=True)
disc(0,17.4,0,4.2,.18,bronze,cut=.37,up=True)
box(0,18.01,0,7.6,1.4,1.65,brass)
end()
start('Liquid',1.82,0,.5)
# Nonuniform runtime scaling maps the full gradient to the current fill.
box(0,0,0,32,32,32,[water,water,None,surface,water,water])
end()
objects[-1].scale=(.936,.936,.46)
objects[-1].location.z-=.145
def rim(r,R,z,depth,n,material,edge):
 # Shared radial boundaries leave the ring hollow without hidden end faces.
 def section(i):
  a=2*pi*(i-.5)/n
  return [(d*cos(a),d*sin(a),z+side*depth/2) for d,side in ((r,-1),(R,-1),(R,1),(r,1))]
 for i in range(n):
  a,b=section(i),section(i+1)
  for j,c in enumerate((material,edge,material,iron)):
   k=(j+1)%4
   face([a[j],b[j],b[k],a[k]],c)

ring_mesh=rim
def spoke(a,r,R,w,W,d,c,z=0):
 # Tapered from root to tip. Keep timber grain radial on the visible faces.
 pts=[(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z+s*d/2)
      for s in S for x,y in [(r,-w),(R,-W),(R,W),(r,w)]]
 face([pts[i] for i in (0,3,2,1)],c)
 face([pts[i] for i in (7,4,5,6)],c)
 for i in range(4):
  j=(i+1)%4
  face([pts[i],pts[j],pts[j+4],pts[i+4]],c)

def hub(depth):
 disc(0,0,0,7.15,depth,iron,cut=.35)
 for side in S:
  disc(0,0,side*(depth/2+.23),6.37,.72,brass,cut=.32)
  disc(0,0,side*(depth/2+.65),5.44,.42,cast,cut=.26)

for n,r,name,x in [(8,16,'Cog',-1.34),(16,32,'LargeCog',.35)]:
 start(name,x,2.6,1.1)
 hub(10)
 for i in range(n):
  a=2*pi*i/n
  if i%2==0:spoke(a,5,r-6,2.3,1.7,4.15,oak)
  spoke(a,r-4.9,r+1.05,2.87,1.73,5.32,grip)
 rim(r-8.1,r-4.2,0,6.1,n*2,oak,bronze)
 for side in S:
  rim(r-8.5,r-7.2,side*3.12,.84,n*2,cast,iron)
  for i in range(0,n,2):
   a=2*pi*i/n
   disc((r-5.74)*cos(a),(r-5.74)*sin(a),side*3.13,.77,.48,brass,n=6)
 end()

for n,r,name,x in [(8,18.88,'Wheel',-1.75),(16,47.04,'LargeWheel',.62)]:
 start(name,x,4.45,1.55)
 hub(21.8)
 for i in range(n):
  a=2*pi*i/n
  if i%2==0:
   for side in S:spoke(a,5.8,r*.77,1.55,1.96,2.68,oak,side*8.78)
  spoke(a,r*.73,r,1.14,1.14,24.2,oak if i%2 else grip)
  spoke(a,r-1.28,r+.1,1.36,1.36,24.86,cast)
 for side in S:
  rim(r*.70,r*.82,side*10.46,2.34,n*2,walnut,bronze)
  rim(r*.77,r*.82,side*11.61,.62,n*2,cast,iron)
  for i in range(n):
   a=2*pi*i/n
   disc(r*.745*cos(a),r*.745*sin(a),side*11.69,.82,.52,brass,n=6)
 end()
# Fixed octagonal pump case. Ports share the block origin, so a workshop
# can route a line through any pair of faces without turning the casing.
pump_pos=(11.65,0,.5)
ocean,well,aqua,inlet,outlet,drop=range(-42,-48,-1)
start('Pump',*pump_pos)
turned(0,0,0,[(-9,10.6),(-8.2,11.8,ocean),(-7,11.8,iron),(-6.5,11.5,brass),
              (6.5,11.5,ocean),(7,11.8,brass),(8.2,11.8,iron),(9,10.6,ocean)],
       (well,well),cut=.45)
for side in S:
 # Accessible inspection windows on both sides of the axle.
 rim(8.65,10.7,9.42*side,1.1,16,enamel,ocean)
 rim(8.48,8.97,10*side,.48,16,brass,bronze)
 for i in range(8):
  a=pi*i/4+pi/8
  disc(9.76*cos(a),9.76*sin(a),side*10.19,.68,.62,brass,n=6)
 # Leave the narrow bevels clear. The droplet is hidden by a fitted port.
 box(11.56*side,0,0,.18,11.7,11.7,[ocean,ocean,ocean,ocean,drop,drop])
 box(0,11.56*side,0,11.7,.18,11.7,[ocean,ocean,drop,drop,ocean,ocean])
end()
start('GlassFrame',-2.34,1.18,.5)
for i in S:
 for j in S:
  box(15.37*i,15.37*j,0,1.26,1.26,32,steel)
  box(15.37*i,0,15.37*j,1.26,29.48,1.26,steel)
  box(0,15.37*i,15.37*j,29.48,1.26,1.26,steel)
for s in S:
 face([(-15*s,-15,15.9*s),(15*s,-15,15.9*s),(15*s,15,15.9*s),(-15*s,15,15.9*s)],glass)
 face([(15.9*s,-15,15*s),(15.9*s,-15,-15*s),(15.9*s,15,-15*s),(15.9*s,15,15*s)],glass)
 face([(-15,15.9*s,15*s),(15,15.9*s,15*s),(15,15.9*s,-15*s),(-15,15.9*s,-15*s)],glass)
end()

# Conveyor fittings. Coordinates are 32 units per block, Y up and Z forward.
canvas,dry,green,lime,rubber,ash,gold,terra=range(-24,-32,-1)
def profile(points,z,depth,material,edge):
 # An extruded outline, including the open jaws and arrow notches.
 a=[(x,y,z-depth/2) for x,y in points]
 b=[(x,y,z+depth/2) for x,y in points]
 uv=[((x+16)/32,(16-y)/32) for x,y in points]
 face(a[::-1],material,uv[::-1]);face(b,material,uv)
 for i in range(len(points)):
  j=(i+1)%len(points)
  face([a[i],a[j],b[j],b[i]],edge)

start('PumpRotor',*pump_pos)
for side in S:
 # Swept impeller vanes clear the inspection rim through the full turn.
 for i in range(5):
  a=2*pi*i/5
  blade=[(4.5,-1.25),(6.4,-.85),(7.86,.54),(7.58,2.46),(6.1,1.18),(4.5,.86)]
  profile([(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a)) for x,y in blade],
          side*9.56,.91,aqua,enamel)
 disc(0,0,side*9.95,5.95,1.39,bronze,n=12)
 disc(0,0,side*10.77,5.65,.67,brass,n=12)
 disc(0,0,side*11.14,4.77,.56,iron,cut=.19)
end()
for name,band,angle in (('PumpInlet',inlet,-pi/2),('PumpOutlet',outlet,pi/2)):
 start(name,*pump_pos)
 # The last bevel mates with the existing six-unit copper pipe socket.
 turned(0,0,0,[(8.8,6),(11.55,6,cast),(11.72,6.74,iron),(11.92,6.74,brass),
               (15.46,6.74,band),(15.64,6.74,iron),
               (15.84,6.74,copper),(15.9,5.92,bronze)],(None,black),cut=.42)
 rim(4.12,5.8,15.92,.16,12,brass,iron)
 end()
 objects[-1].rotation_euler[2]=angle
start('PumpFeet',*pump_pos)
for side in S:
 box(side*7.3,-12.45,0,3.8,6.1,11.6,ocean)
 box(side*7.3,-14.95,0,6.6,2.1,18,iron)
 box(side*7.3,-14.11,0,6.82,.48,18.2,cast)
 for z in S:disc(side*7.3,-13.52,z*7.3,.94,.72,brass,n=6,up=True)
end()
print('Water pump:',sum(len(p.vertices)-2 for ob in [bpy.data.objects['Pump'],*objects[-4:]]
                        for p in ob.data.polygons),'triangles')
start('Spanner',4.5,-2,.55)
profile([(-2,-12),(2,-12),(2,3),(5.4,5),(6.8,10),(4.6,15),(3.1,15),(3.1,9),
         (.5,7),(-3.1,9),(-3.1,15),(-4.6,15),(-6.8,10),(-5.4,5),(-2,3)],0,3.7,bright,cast)
box(0,-5,0,5,12,4.2,patina)
for y in (-10,1):box(0,y,0,5.4,1.5,4.5,brass)
disc(0,-12,0,3.3,4.4,iron,n=8)
disc(0,-12,0,1.9,4.6,brass,n=8)
for side in S:box(0,-4,2.13*side,1.25,7,.28,enamel)
end()

start('Kelp',6,0,.6)
# Curled ribbons with a raised central vein. The tip trails behind the stipe.
for k in range(7):
 angle=2.4*k
 h=22+((k*7)%11)
 reach=4+(k*7)%10
 prev=None
 for i in range(8):
  t=i/7
  w=(.24+sin(pi*t)**.74)*(1.55+(.38*k)%1.8)
  if i==7:w=.09
  a=angle+.58*sin(t*4+k)
  r=reach*t**.86+2*sin(6*t+k)*t
  x,z=r*cos(a),r*sin(a)
  y=-16+h*t
  cur=[(x-w*sin(a)*j+(.54 if not j else 0)*cos(a),y,z+w*cos(a)*j+(.54 if not j else 0)*sin(a)) for j in (-1,0,1)]
  if prev:
   for j in range(2):
    q=[prev[j],prev[j+1],cur[j+1],cur[j]]
    for pts in [q,q[::-1]]:face(pts,lime if (k+j)%4==0 else green)
  prev=cur
end()
start('DryKelp',6,-1,.5)
for i in range(4):
 box((i-1.5)*5,(-1)**i*1.2,i-1,5.2,19+i,2.5,dry)
box(0,-1,0,22,4,7,walnut)
box(0,-1,3.8,5,4,1,ochre)
end()

start('Loop',4.5,-1,.5)
rim(8,12,0,14,16,canvas,rubber)
for z in S:rim(8,12.2,z*6.5,1.4,16,ochre,grip)
box(0,11,0,6,3,14,brass)
end()
start('Roller',4.5,0,.5)
disc(0,0,0,8.94,22,canvas,n=20)
for z in S:
 disc(0,0,11*z,8.38,1.5,iron,n=16)
 disc(0,0,11.94*z,7.13,1,brass,n=12)
 disc(0,0,12.55*z,5.76,1,cast,cut=.3)
 for j in range(4):
  a=pi/2*j+pi/4
  disc(6.38*cos(a),6.38*sin(a),12.6*z,.58,.52,steel,n=6)
end()
start('Canvas',4.5,1,.5)
for side in S:
 box(0,side*7.8,0,32,2.24,21.9,canvas)
 for z in S:
  box(0,side*7.95,z*10.9,32,2.45,1.3,rubber)
  box(0,side*9.1,z*9.98,32,.38,.86,ochre)
for z in S:
 box(0,0,z*9.75,32,4,2.7,cast)
 for i in [-10,10]:disc(i,0,z*11.2,1.15,.55,brass,n=6)
end()
start('Cleats',4.5,1,.5)
for n in range(4):
 box(-12+8*n,9.1,0,1.22,.62,20.5,rubber)
 box(-12+8*n,9.37,0,.38,.24,20,cast)
 for z in S:box(-12+8*n,9.49,z*8.6,1.2,.26,1.6,brass)
end()

start('Gate',6,1.2,1)
for i in range(5):
 box((i-2)*6.2,0,0,6.06,62.5,3.3,ash if i%2 else oak)
for side in S:
 box(14.35*side,0,0,3.2,63.6,4.2,walnut)
 for y in (-29,0,29):box(0,y,side*1.9,26,4,1.15,grip)
 for y in (-21,21):
  box(-10,y,side*2.4,11.5,2.8,1.15,iron)
  disc(-6,y,side*3.1,.75,.6,brass,n=6)
 box(10,-1,side*2.4,3.34,7,1,iron)
 disc(10,-1,side*3.6,1.4,2,brass,n=8)
 box(8,-1,side*4.5,6,1.4,1.4,gold)
for y in (-21,21):disc(-15.3,y,0,1.5,5,iron,n=8,up=True)
end()
start('Coffer',3.4,-1.2,.5)
box(0,-14.5,0,29,3,26,walnut)
for side in S:
 box(0,-5,side*11.6,28,17,2.5,oak)
 box(side*13.2,-5,0,2.5,17,21,walnut)
 box(0,-6.3,side*12.95,27,.6,.25,walnut)
 for x in S:
  box(x*10.6,-6,side*13.2,2.8,18,1.3,iron)
  for y in (-12,1):disc(x*10.6,y,side*14,.78,.5,brass,n=6)
box(0,-12.9,0,24,.6,20,black)
box(0,0,13.2,5,5,1.2,bronze)
end()
start('CofferLid',3.4,-1.2,.5)
box(0,4,0,30,2.2,27,iron)
box(0,7.4,0,29.6,5,26.6,ash)
box(0,10.4,0,27.5,1.5,24,oak)
for x in S:
 box(x*10.6,11,0,2.85,1.3,25,iron)
 for z in S:box(x*10.6,7.5,z*13.3,2.85,6,1.4,iron)
box(0,3.5,14.3,4.75,8,1.65,brass)
disc(0,2,15.3,.96,.55,iron,n=8)
end()
start('Intake',3.4,-2.1,.5)
# Thin folded white iron housing, flush with the supporting face at -Z.
box(0,-3,-15,23,19,7,cast)
box(0,-3,-10,23,19,2,black)
for side in S:
 box(side*12,-3,-11,3,22,11,satin)
 box(side*12,-3,-5.3,2,21,1,5)
 box(side*10.5,-3,-6,1,19,2,steel)
box(0,8,-11,27,5,11,steel)
box(0,8,-5,26,3,1.2,5)
box(0,5.4,-6,22,1,2,iron)
box(0,10.7,-11,9,.6,9,iron)
box(0,11,-11,7,.4,7,black)
end()
start('Flaps',3.4,-2.1,.5)
for i in range(8):
 box((i-3.5)*2.5,-4,-7,2.39,18,1.3,rubber if i%2 else canvas)
end()
start('Outlet',3.4,.1,.5)
rim(4,6.8,15,3.7,12,brass,copper)
rim(4,5.65,17,.8,12,bright,iron)
end()
start('TankCap',1.82,0,.5)
box(0,14.5,0,32,3,32,copper)
box(0,12.5,0,32,1,32,iron)
end()

# Calcite terraces, paired needles and a luminous cave colony.
def taper(x,z,r,h,n):
 turned(x,-16,z,[(0,r),(.19*h,.82*r,3),(.23*h,.88*r,4),
                    (.55*h,.48*r,4),(.61*h,.52*r,5),(.93*h,.12*r,4),(h,.05*r,5)],(8,5),n=n,up=True)
start('Dripstone',5,1,.5)
taper(-2,1,10,31,8)
taper(8,-4,5,14,6)
taper(-7,-7,4,9,6)
end()
start('Calcite',5,-.3,.5)
for x,z,r,h in [(-5,-3,7,19),(4,4,6,12),(6,-6,4,9),(-8,6,4,8)]:
 turned(x,-16,z,[(0,r),(.68*h,.85*r,4),(.76*h,.9*r,5),(h,.16*r,13)],(3,5),n=6,up=True)
end()
start('Glowcap',5,-1.7,.5)
for x,z,h in [(-5,0,10),(4,-4,6),(2,5,4)]:
 box(x,-16+h/2,z,2,h,2,14)
 turned(x,-16+h,z,[(0,4.6),(1,5,12),(3,3.5,11),(4,1,12)],(12,12),n=7,up=True)
end()

# Architectural kit. Y is vertical in the exporter.
start('Cactus',6,0,.5)
def cactus(x,z,lo,hi,r):
 turned(x,0,z,[(lo,r),(hi-2,r,22),(hi,r*.58,23)],(22,23),n=9,up=True)
 for i in range(9):
  a=i*2*pi/9
  box(x+cos(a)*r,(hi+lo)/2-1,z+sin(a)*r,.9,hi-lo-2,.9,23)
  for j in range(lo+4,hi-2,6):
   box(x+cos(a)*(r+.7),j+(i%2),z+sin(a)*(r+.7),1,.65,1,12)
cactus(0,0,-16,15,5.6)
for d in S:
 box(d*7,-6,0,8,5,5,22)
 cactus(d*10,0,-8,7+d*3,3)
box(0,15,0,4,2,4,19)
end()
def carpenter_table():
 for z in [-9,0,9]:box(0,10,z,31,3,8.8,oak)
 for x in S:
  for z in S:box(x*11,-4,z*9,4,24,4,walnut)
  box(x*11,-9,0,3,3,20,oak)
 for z in S:box(0,7.6,z*10,25,2.1,2,walnut)
start('BuildCrafter',7,0,.5)
carpenter_table()
for s in S:
 box(14*s,10,0,2.1,3.6,27.3,iron)
 for z in S:disc(14*s,11.96,z*10,.64,.42,brass,n=8,up=True)
 box(11*s,-13,9,4.3,2.4,4.3,cast)
box(0,-8,0,25,2,15,oak)
for i in range(3):box(1,-6.2+i*1.5,0,18+i*2,1.45,8,ash if i%2 else oak)
# Upright hand saw in the rear kerf, with cut teeth and an open D grip.
box(-3,13.7,-7,17,3.25,.62,satin)
for i in range(12):
 x=-11+i*1.4
 face([(x,12.4,-6.68),(x+.55,11.5,-6.68),(x+1.36,12.4,-6.68)],4)
box(-3,15.28,-7,17.5,.55,.95,iron)
for x in [5,10]:box(x,14.3,-7,1.5,5,1.65,walnut)
for h in [12,16.5]:box(7.5,h,-7,6.3,1.2,1.6,oak)
for h in [13,15.2]:disc(5,h,-6,.45,.45,bright,n=8)
# Cross-peen hammer, brass ferrule, nails and a square.
box(-5,12.64,4,13,1.56,1.85,walnut)
box(.6,12.64,4,1.7,1.8,2,brass)
box(2.8,13.1,4,3.4,3.1,6.6,cast)
disc(2.8,13.15,7.74,1.85,1.35,satin,n=10)
box(2.8,13.1,.15,2,2.3,2.7,steel)
for i,(x,z) in enumerate(((7,4),(9,6),(11,3))):
 disc(x,12.65,z,.27,2.5+i*.4,iron,n=6,up=True)
 disc(x,13.95+i*.2,z,.78,.44,steel,n=8,up=True)
box(-10,11.82,8,1,.52,6,brass)
box(-6.5,11.82,10.5,8,.52,1,brass)
end()
for k in range(10):
 start('Pillar%02d'%k,4+k%5,3+k//5,.5)
 n=[8,12,4,6,16,8,4,12,6,8][k]
 radius=[10,9,13,11,9,10,14,9,11,10][k]
 tone=[4,3,4,3,4,3,4,4,3,4][k]
 trim=[3,5,3,11,4,4,3,11,4,5][k]
 for side in S:
  box(0,side*14.7,0,30,2.6,30,tone)
  turned(0,side*12,0,[(-1.5,13),(1.5,13,trim)],(trim,trim),n=n,up=True)
 turned(0,0,0,[(-11,12),(-9,radius,tone),(8,radius-(k%3),tone),(11,12,tone)],(tone,tone),n=n,up=True)
 if k in [1,4,7,9]:
  for j in range(n):
   a=j*2*pi/n
   box(cos(a)*radius,0,sin(a)*radius,1.9,20,1.9,5 if k==4 else tone)
 for h in [[],[0],[-6,0,6],[-8,8],[],[-5,5],[0],[-9,9],[-7,-2,3,8],[-10,0,10]][k]:
  turned(0,h,0,[(-.85,radius+1.6),(.85,radius+1.6,trim)],(trim,trim),n=n,up=True)
 end()
for k in range(10):
 start('Joinery%02d'%k,4+k%5,5+k//5,.5)
 if k==0:
  box(0,0,0,19,32,19,oak)
  for h in S:box(0,h*12,0,21,3,21,iron)
 if k==1:
  for x in S:box(x*12,0,0,5,32,6,walnut)
  for h in [0,11]:box(0,h,0,32,4,5,oak)
 if k==2:carpenter_table()
 if k==3:
  box(0,-2,0,25,4,23,oak)
  for x in S:
   for z in S:box(x*10,-9,z*9,3,14,3,walnut)
   box(x*10,7,-10,3,17,3,walnut)
  for h in [7,13]:box(0,h,-10,23,4,3,oak)
 if k==4:
  for x in S:box(x*14,0,0,3,32,22,walnut)
  for h in [-14,0,14]:box(0,h,0,26,3,22,oak)
 if k==5:
  box(0,0,0,28,28,28,oak)
  for i in S:
   for j in S:
    box(i*13,j*13,0,4,4,31,walnut)
    box(i*13,0,j*13,4,31,4,walnut)
    box(0,i*13,j*13,31,4,4,walnut)
  for i in range(-4,5):box(i*2.6,i*2.6,14.4,4,5,2,walnut)
 if k==6:
  for i in range(4):
   box(0,-12+i*4,-12+i*8,32,8+i*8,8,oak)
   box(0,-9+i*8,-12+i*8,32,2.06,8.14,walnut)
 if k==7:
  for x in S:box(x*14,0,0,4,32,5,walnut)
  for h in range(-14,16,5):box(0,h,0,25,3,4,oak)
 if k==8:
  for z in [-6,0,6]:box(0,-2,z,32,4,5.7,oak)
  for x in S:box(x*11,-10,0,5,12,17,walnut)
 if k==9:
  box(0,-14,0,30,4,29,walnut)
  for h in [-9,-3,3]:
   for d in S:
    box(d*13,h,0,3,5,29,oak)
    box(0,h,d*13,25,5,3,oak)
  for d in S:box(0,6,d*13,31,2,4,walnut)
 end()
start('Ashlar',4,7,.5)
box(0,0,0,30,31,30,2)
for i in range(4):
 for side in S:
  y=-12+8*i
  for j in range(2):
   box(-8+j*16,y,side*15,15.6,7.55,1.9,24+(i+j)%2)
   box(side*15,y,-8+j*16,1.9,7.55,15.6,24+(i+j+1)%2)
end()
start('StoneStairs',5,7,.5)
for j in range(4):
 box(0,-12+j*4,-12+j*8,32,8+j*8,8,24)
 box(0,-9+j*8,-12+j*8,32,2.04,8.08,4)
end()
start('Balustrade',6,7,.5)
for side in S:
 box(0,side*14,0,32,4,13,4)
 for x in [-8,8]:
  turned(x,0,0,[(-12,5),(-9,3,24),(-4,4.5,4),(6,2,25),(10,4,4),(12,5,24)],(4,4),n=8,up=True)
end()
start('Plinth',7,7,.5)
for y,d,h,c in [(-14,32,4,3),(-10,29,4,4),(-6,26,4,25),(1,24,10,24),(8,26,4,4),(13,31,6,25)]:
 box(0,y,0,d,h,d,c)
end()
start('Rosette',8,7,.5)
box(0,0,0,32,32,26,24)
for d in S:
 for j in S:
  box(0,j*14,d*14,32,3,3,4)
  box(j*14,0,d*14,3,26,3,4)
 for j in range(8):
  a=j*pi/4
  disc(7*cos(a),7*sin(a),d*14,2.55,2,4,n=6)
 disc(0,0,d*14,4,3,5,n=8)
end()
start('Firefly',8,0,.5)
box(0,0,0,8,7,14,1)
box(0,0,9,7,6,6,12)
box(0,1,-8,6,5,5,2)
for d in S:
 box(d*4,2,-3,2,3,7,8)
 box(d*3,3,-11,1,1,5,1)
end()
start('Wing',9,0,.5)
turned(8,0,0,[(-.45,5),(.45,5,5)],(5,5),n=6,up=True)
end()
# Steam fittings. All animated components are authored around their real
# pivot. The upper drive centre is 48/32 above the bottom of the engine.
verdigris,charred,wick=-33,-34,-35
boiler_skin,crown=-40,-41
start('BoilerWall',10,0,.5)
# The cap closes both ends. Coplanar copper faces would flicker through its iron rim.
box(0,0,14.64,32,32,1.76,[None,boiler_skin,None,None,bronze,bronze])
for side in S:
 box(15.19*side,0,15.6,1.62,32,.8,[bronze,bronze,None,None,bronze,bronze])
 for y in (-9,0,9):
  disc(12.9*side,y,15.57,.91,.46,bronze,n=6)
  disc(12.9*side,y,15.82,.61,.28,brass,n=6)
end()
start('BoilerCap',10,0,.5)
box(0,14.36,0,32,1.9,32,iron)
box(0,15.42,0,28,.36,28,crown)
# Low service hatch with a square plug, flush with the engine bed.
disc(0,15.64,0,7.5,.22,bronze,cut=.42,up=True)
disc(0,15.79,0,6.34,.18,brass,cut=.42,up=True)
disc(0,15.9,0,5.6,.13,iron,cut=.42,up=True)
box(0,15.95,0,4.5,.1,4.5,cast)
for side in S:
 box(0,14.06,side*15.4,32,3.88,1.36,iron)
 box(side*15.4,14.06,0,1.36,3.88,29.44,iron)
 box(0,12.15,side*16.09,32,.64,.21,brass)
 box(side*16.09,12.15,0,.21,.64,32,brass)
end()
start('SteamFrame',10,0,2)
box(0,-46,0,29,4,28,iron)
box(0,-43.8,0,27,1,26,brass)
# A compact slide valve, two bearing towers, inlet and exhaust stack.
for side in S:
 box(side*11,-23,-3,4.6,41,5,cast)
 box(side*11,-23,.1,2.6,37,1.5,verdigris)
 box(side*11,-41,0,6,4,21,iron)
 for j in S:disc(side*11,-38.7,j*8,1.35,1,brass,n=6,up=True)
box(0,-2,-3,25,8,8,iron)
for side in S:
 disc(0,0,side*4,7.8,3,patina,cut=.38)
 disc(0,0,side*5.4,6.7,1,brass,cut=.38)
# An open slide guide leaves the connecting rod visible at bottom dead centre.
for side in S:
 box(side*4.15,-37,7,1.7,13,4,cast)
 box(side*4.15,-37,9.1,.8,11,.36,bright)
 box(side*4.15,-42.2,7,3,2.4,6,iron)
 disc(side*4.15,-42.3,10,.86,.52,brass,n=6)
box(0,-31.9,7,10.5,2.5,5,iron)
box(0,-30.58,7,5.1,.36,4.4,black)
for x,h in ((-11,-19),(11,15)):
 turned(x,0,-9,[(-43,3),(-40,4,iron),(-38,3.1,brass),(h-5,3,copper),
 (h-3,3.8,bronze),(h-2,4.3,brass),(h,4.3,cast)],(iron,black),n=10,up=True)
 for y in range(-34,h-5,12):disc(x,y,-9,3.5,1.45,brass,n=10,up=True)
box(-6,-23,-9,12,5,6,bronze)
box(0,-25,-8,8,12,7,verdigris)
for y in (-29,-21):box(0,y,-8,9,1,8,brass)
end()
start('Flywheel',10,0,2)
rim(10.7,14,8,3.8,24,verdigris,iron)
rim(12.8,13.7,10.02,.3,24,brass,brass)
for k in range(6):
 a=k*pi/3
 spoke(a,3.75,11.1,1.6,1.05,2.9,verdigris,8)
 disc(11.8*cos(a),11.8*sin(a),10.1,.72,.52,brass,n=6)
disc(0,0,8,5.5,4.4,bronze,n=12)
disc(0,0,10.4,4.8,.7,brass,n=12)
drive(0,0,-16,16)
disc(7,0,12,1.45,5.8,bright)
end()
start('Conrod',10+7/32,0,2)
box(0,-10.5,13.25,2.65,21,2,steel)
box(0,-10.5,14.31,1.2,15,.35,iron)
for y in (-21,0):
 disc(0,y,13.25,2.45,2.55,brass,n=10)
 disc(0,y,14.67,1.4,.65,iron,n=6)
end()
start('Crosshead',10,0,2-19.8/32)
box(0,-9,7,3.4,18,3.4,bright)
box(0,0,9.5,6,3.2,6,cast)
disc(0,0,11,2.5,2.4,bronze,n=10)
end()
start('TorchGrip',10.72,-1.25,.5)
turned(0,0,0,[(-16,1.8),(-15.6,2.35,bronze),(-14.5,2.35,brass),
 (-14,2,bronze),(-9,1.8,charred),(-3,2.25,charred),(-2.5,2.7,iron),
 (-1.5,2.7,brass),(-1,2.6,bronze),(2,3.5,cast),(3,3.6,iron),
 (3.55,3.9,brass),(4.25,3.9,bronze),(4.6,3.3,iron),(6.3,2.5,wick)],
 (walnut,19),n=8,up=True,grain=(-14,-3))
for i in range(4):
 disc(0,-6.1+i*.92,0,2.38,.74,grip,n=8,up=True)
for i in range(6):
 a=i*pi/3
 box(3*cos(a),3,3*sin(a),1,5,1,iron)
end()
start('TorchFlame',10.72,-1.25,.5+5.4/32)
# Unequal tongues lean into the updraft. The hot core is visible through the gaps.
def tongue(x,z,r,h,bend,hot):
 path=outline(n=6)
 last=None
 for v,width,drift,c in ((0,.74,0,19),(.22,1,.15,20),(.55,.68,-.22,hot),
                          (.78,.34,.32,20),(1,.015,1,19)):
  layer=[(x+a*width*r+drift*bend,h*v,z-b*width*r+v*v*.55) for a,b in path]
  if last:
   for j in range(6):
    k=(j+1)%6
    face([last[j],last[k],layer[k],layer[j]],c)
  last=layer
tongue(0,0,2.38,10.2,1.64,21)
for k in range(5):
 a=k*2*pi/5
 tongue(2.15*cos(a),2.15*sin(a),1.09,4.5+(k*7)%4,1.22*cos(a),21 if k%2 else 20)
end()
# Bench heater: cast iron feet, separate bearing shoulders and a stepped
# hot shoe. Keep the static, hot and rotating surfaces in three draw calls.
heater_pos=(11.65,-1.25,.5)
start('HeaterBody',*heater_pos)
box(0,-1,0,26.2,23.6,25,[-36,-36,None,None,-37,-37])
turned(0,0,0,[(-16,14.35),(-15.05,15.25,cast),(-12.8,15.25,iron),
              (-12.15,14.55,brass)],(iron,cast),cut=.14,up=True)
turned(0,0,0,[(10.3,14.2),(11.05,15.25,iron),(12.15,15.25,satin)],
       (cast,black),cut=.14,up=True)
for side in S:
 # Raised brass bushing over a chamfered octagonal bearing. Reverse the
 # profile on the back face to keep outward winding on both sides.
 rim=[(12.42,9.75),(13.48,9.75,iron),(14.16,9.08,satin),(14.16,7.85,cast),
      (14.76,7.25,brass),(14.76,6.15,copper)]
 if side<0:
  rim=[(-rim[-1][0],rim[-1][1])]+[(-a[0],a[1],b[2]) for a,b in zip(rim,rim[1:])][::-1]
 turned(0,0,0,rim,(black,None) if side<0 else (None,black),cut=.46)
 # The ribs stand proud of the recessed heat vents.
 for k in (-1,0,1,2):
  box(side*13.73,k*3.65-2.6,0,1.8,1.25,15,
      [cast,cast,iron,patina,cast if side<0 else None,cast if side>0 else None])
 for z in S:
  box(side*13.25,-.81,z*10.55,2.32,22.85,2.4,[patina,patina,None,None,enamel,enamel])
  for y in S:
   box(z*10.4,y*8.05-.84,side*12.92,1.85,1.85,1.02,
       [brass if side<0 else None,brass if side>0 else None,bronze,bright,ochre,ochre])
end()
start('HeaterPlate',*heater_pos)
turned(0,0,0,[(12.15,14.65),(13.88,14.65,-39),(14.65,13.88,copper),
              (14.65,12.18,bronze),(15.42,11.36,20)],(None,-38),cut=.19,up=True)
# Raised contact ridges on the hot plate, visible in silhouette.
for r in (5.5,9.0):
 turned(0,0,0,[(15.41,r),(16,r,bronze),(16,r-1.18,20),(15.41,r-1.18,copper)],
        (None,None),cut=.615,up=True)
for side in S:
 box(side*13.18,-.82,0,.13,11.3,13.25,[None,None,None,None,-39 if side<0 else None,-39 if side>0 else None])
end()
start('HeaterAxle',*heater_pos)
turned(0,0,0,[(-16,3.64),(-15.58,4,steel),(15.58,4,satin),(16,3.64,steel)],
       (endgrain,endgrain),cut=.16)
end()
heater_tris=sum(len(poly.vertices)-2 for ob in objects[-3:] for poly in ob.data.polygons)
assert 0<heater_tris<=720, heater_tris
print('Mechanical heater:',heater_tris,'triangles,',sum(len(ob.data.vertices) for ob in objects[-3:]),'vertices')
start('CactusStem',9,0,.4)
turned(0,0,0,[(-16,5.6),(16,5.6,22)],(22,22),n=9,up=True)
for i in range(9):
 a=i*2*pi/9
 box(cos(a)*5.6,0,sin(a)*5.6,.9,32,.9,23)
 for h in (-11,-3,5,13):box(cos(a)*6.25,h+i%2,sin(a)*6.25,1,.65,1,12)
end()
start('PineShoot',10,0,.4)
box(0,-6,0,2.7,20,2.7,walnut)
for i in range(4):
 y=-10+i*5
 turned(0,0,0,[(y,9-i*1.6),(y+3,6-i,green),(y+10,.48,lime)],(green,lime),n=7,up=True)
end()
# A short enamel gearbox with a visible spindle and a split brass throat.
start('SawCase',11,0,.4)
box(0,-5,0,28,21,22,patina)
for d in S:
 box(0,-5,d*11.5,27,19,2,iron)
 disc(0,0,d*13,7,2,brass,n=12)
 disc(0,0,d*14,5,1.5,cast,n=12)
 box(0,6,d*7,30,2.5,10,brass)
 box(0,7.6,d*7,27,1,7,oak)
 for x in S:
  box(x*11,-5,d*13,2,19,2,copper)
  for h in (-12,2):disc(x*11,h,d*14.2,1.1,1,steel,n=6)
end()
start('SawBlade',11,0,.4)
disc(0,0,0,12.4,1.2,satin,n=32)
for i in range(18):
 a=i*2*pi/18
 profile([(r*cos(a+b),r*sin(a+b)) for r,b in [(11.8,0),(15.2,.26),(12,.22)]],0,1.25,steel,5)
for d in S:
 disc(0,0,d*.72,6.7,.3,cast,n=16)
 disc(0,0,d*.96,4.7,.5,copper,n=12)
 disc(0,0,d*1.36,2.7,.6,brass,n=6)
 for i in range(6):
  a=i*pi/3
  disc(9*cos(a),9*sin(a),d*.67,1,.25,black,n=6)
end()
# Low press table. Surface at +6.4/32 matches DEPOT_HEIGHT in blocks.h.
start('Depot',14,0,.5)
def plate(rings,cap,cut=.16):
 turned(0,0,0,rings,(cast,cap),cut=cut,up=True)
plate([(-16,13),(-15,14,iron),(-13,14,cast),(-12,13,steel)],iron)
plate([(-12,11),(-11,12,bronze),(-10,12,brass),(-9,11,bronze),(-1,11,patina),(0,12,enamel)],iron)
for s in S:
 for t in S:
  x,z=s*10,t*10
  turned(x,0,z,[(-12,2.3),(-10,2.3,cast),(-9,1.8,brass),(-2,1.8,copper),(-1,2.3,bright),(0,2.3,cast)],(iron,iron),cut=.24,up=True)
 # Recessed vent covers and inset brass maker plates.
 box(0,-5.3,s*11.2,12,6.4,.6,iron)
 box(0,-5.3,s*11.6,10,5,.35,cast)
 for i in (-1,0,1):box(0,-5.3+1.4*i,s*11.95,8,.65,.5,bronze)
 box(s*11.2,-5.3,0,.7,5.8,11,bronze)
 box(s*11.65,-5.3,0,.4,4.3,9,black)
 for i in (-1,0,1):box(s*12,-5.3,i*2,.4,2.8,.9,brass)
plate([(-1,13),(0,15,steel),(1,15,black),(1.6,15.8,bronze),(3.8,15.8,brass),(4.6,15,bright)],bronze)
plate([(4.6,14.1),(5.2,14.1,cast),(5.8,13.5,iron)],iron)
plate([(5.8,11.2),(6.4,10.6,steel)],satin,.22)
for s in S:
 for t in S:
  x,z=12*s,12*t
  disc(x,4.85,z,1.48,.55,black,n=8,up=True)
  disc(x,5.32,z,1.05,.55,steel,n=6,up=True)
 for i in (-1,0,1):
  box(i*2.4,5.91,s*12.6,1.35,.23,1.25,brass)
  box(s*12.6,5.91,i*2.4,1.25,.23,1.35,brass)
end()

# Faceted eggs with a continuous shell, asymmetric spots and species silhouettes.
for k,(name,base,spot,accent) in enumerate([
 ('Zombie',26,27,28),('Vampire',29,30,31),('Cow',38,33,34),
 ('Pig',35,36,37),('Sheep',38,39,34),('Rabbit',40,41,37)]):
 start('Egg'+name,12.25+k*.71,-1.25,.42)
 rings=[(-12,4),(-10,7.5),(-6,9.5),(-1,10),(4,9),(8,7),(11,4.5),(12,2.4)]
 path=outline(n=12)
 for j,(y,r) in enumerate(rings):
  row=[(u*r,y,v*r) for u,v in path]
  if not j:face(row,spot,[(.5,.5)]*len(row))
  else:
   for i in range(12):
    m=(i+1)%12
    patch=(i+2*j+3*k)%9 in (0,1) or (j in (2,5) and (i+k)%5==0)
    color=spot if patch and (i not in (1,2,3) or j in (1,6,7)) else base
    face([prev[i],row[i],row[m],prev[m]],color)
  prev=row
 face(row[::-1],base,[(.5,.5)]*len(row))
 for d in S:
  if k==1:
   profile([(d*4,7),(d*10,13),(d*9,4)][::-d],0,3,30,29)
   box(d*2,-4.5,9.7,1.6,3,1.4,38)
  if k==2:
   box(d*7,8,0,3,5,3,34)
   box(d*8.3,10,0,3,2,3,38)
  if k in (2,3,4):box(d*8,6,0,4.5,3.4,4,spot if k!=4 else 33)
  if k==5:
   box(d*3.9,12,0,4.8,11,4,base)
   box(d*3.9,13,2.1,2.6,7,.6,accent)
  if k==4:box(d*3,7,4,6,5,6,38)
 if k==4:box(0,-1,8.3,12,10,3.6,33)
 for d in S:
  box(d*3.7,1,9.4,2.6,3,2.2,32 if k==1 else 42)
  box(d*3.7-.5,1.8,10.6,.95,.95,.4,38)
 if k in (2,3):
  box(0,-3.8,9.8,9,4.8,3,35 if k==2 else 37)
  for d in S:box(d*2,-3.8,11.5,1.35,2,.6,33 if k==2 else 36)
 elif k==0:
  box(0,-4,9.5,7,1.8,1.4,27)
  box(-1.8,-4,10.25,1.5,1.5,.4,34)
 elif k in (4,5):box(0,-2.7,10.2,3,2,1.4,37)
 end()
start('Launcher',-7,1,.5)
box(0,1,-2,12,11,19,cast)
box(0,-8,-6,6,11,6,bronze)
for z in (-10,0,8,14):disc(0,2,z,7,3,copper if z in (-10,8) else steel)
disc(0,2,6,6,16,32)
disc(0,2,15.6,5,.6,black)
box(0,9,-5,3,4,3,brass)
for side in S:
 box(6*side,2,4,1.4,4,10,38)
 for z in (1,4,7):box(6.8*side,2,z,.5,2,1,black)
end()
start('Bloom',-8,1,.5)
for i in range(7):
 a=i*2*pi/7
 box(6*cos(a),6+6*sin(a),0,5,5,3,38)
disc(0,6,1,4,3,38)
end()
start('Stalk',-8,1,.5)
box(0,-5,0,2,20,2,23)
for side in S:box(side*3,-6+side*2,0,6,3,2,26)
end()
start('Basin',16,0,.5)
turned(0,0,0,[(-16,10),(-14,12,cast),(-12,12,iron),(-11,10,satin),
 (-7,10,black),(-6,12,steel),(5,14,cast),(6,15,iron),(8,15,steel),
 (8,12.7,satin),(5,12.7,black),(-5,10.6,iron),(-7,8.8,cast)],(iron,iron),cut=.07,up=True)
disc(0,-9,0,10.4,1.2,cast,cut=.07,up=True)
for side in S:
 box(14.9*side,3,0,1.9,2,11,steel)
 for z in S:box(13*side,3,5*z,4,2,2,iron)
end()

start('MixerCase',16,0,2.5)
# Split press rails leave the gear teeth exposed at both sides.
for side in S:
 for z in S:
  box(0,side*12,10*z,30,4,8,oak)
  box(0,side*15,10*z,31,2,11,cast)
  box(0,side*9,10*z,31,1,10,copper)
  for x in S:
   disc(13*x,side*12,15.5*z,1.15,1.2,steel,n=6)
   if side>0:disc(13*x,0,12*z,1.5,19,steel,cut=.22,up=True)
 if side<0:
  bearing(14.2*side,side)
  for x in S:box(x*4,0,12*side,2.4,18,3.6,iron)
disc(0,-15,0,6,3,steel,n=12,up=True)
disc(0,-17,0,4.8,1.5,cast,n=12,up=True)
end()

start('Whisk',16,0,1.5)
turned(0,0,0,[(4,3),(6,4.4,steel),(8,4.4,brass),(9,3,cast),(13,3,iron)],(iron,steel),n=12,up=True)
# Four bowed steel loops, with a rectangular ribbon section.
for i in range(4):
 a=i*pi/4
 prior=None
 for j in range(21):
  t=j*pi/20
  r=2*cos(t)+7.6*sin(2*t)
  h=6-17*sin(t)
  dr=-2*sin(t)+15.2*cos(2*t)
  dh=-17*cos(t)
  k=.56/(dr*dr+dh*dh)**.5
  ring=[]
  for u,v in [(-1,-1),(1,-1),(1,1),(-1,1)]:
   d=r+u*dh*k
   ring.append((d*cos(a)-v*.68*sin(a),h-u*dr*k,d*sin(a)+v*.68*cos(a)))
  if prior:
   for b in range(4):face([prior[b-1],prior[b],ring[b],ring[b-1]],5 if b%2 else 4)
  prior=ring
end()

start('BasinLiquid',16,0,.5)
# The square edge stays still while the ripples rotate inside it.
turned(0,0,0,[(4.8,12.66),(5,12.66,4),(4.7,7,4),(3.9,3,5)],(None,4),cut=.07,up=True)
end()
start('BasinSwirl',16,0,.5)
for side in S:
 for j in range(10):
  def point(k,offset):
   t=k*.22
   r=6+.52*k+offset
   return (side*r*cos(t),5.07,-side*r*sin(t))
  face([point(j,0),point(j,.7),point(j+1,.7),point(j+1,0)],5)
end()

start('FilterCard',17.5,0,.5)
box(0,0,0,24,24,3,1)
box(0,0,1.6,21,21,1,5)
for y in (-6,0,6):
 box(-6,y,2.3,3,3,1,15)
 box(2,y,2.3,10,2,1,2)
end()
start('FlowArrow',18.5,0,.5)
for i in range(4):
 box(0,0,i*.86,8-i*2,1,1,5)
box(0,0,-2.2,2,1,4,5)
end()
# Tempered shears. Both blades pivot on the same pin at the local origin.
for side in S:
 start('ShearA' if side==-1 else 'ShearB',20,0,.5)
 def scissor(poly,z,h,c):
  path=[(x*side,y) for x,y in poly]
  profile(path if side>0 else path[::-1],side*z,h,c,iron)
 scissor([(-1,-2),(1,-1),(6,17),(2,13),(-1,3)],.52,.96,satin)
 scissor([(1,0),(6,17),(4,13)],1.02,.16,5)
 scissor([(-7,-9),(-3,-10),(1,1),(-1,2)],.52,1.9,cast)
 for i in range(16):
  def pt(j,r,z):return (-5.3*side+cos(j*pi/8)*r,-11+sin(j*pi/8)*r*1.18,z)
  for r,R,z,Z in [(3.2,4.9,1.3,1.3),(4.9,4.9,1.3,-1.3),(4.9,3.2,-1.3,-1.3),(3.2,3.2,-1.3,1.3)]:
   face([pt(i,r,z),pt(i,R,Z),pt(i+1,R,Z),pt(i+1,r,z)],grip if z!=Z else rolled_copper)
 disc(0,0,side*1.5,2.2,1.4,bronze,n=12)
 box(0,0,side*2.26,2.6,.56,.21,iron)
 end()
for j,name in enumerate(['WireSpool','Lead','Alternator']):
 start(name,21+j,0,.5)
 if j==1:
  for i in range(4):ring_mesh(6+i,7.2+i,0,7,20,rubber,canvas)
  box(10,2,0,3,17,4,rubber)
  box(10,12,0,2,4,2,bright)
 else:
  for side in S:
   disc(0,0,side*10,13,2.4,cast if j else oak,cut=.23)
   disc(0,0,side*11.6,10,1.4,steel if j else walnut,cut=.25)
   disc(0,0,side*12.6,5,1.6,iron,cut=.22)
  for i in range(11):
   disc(0,0,1.61*(i-5),11.6,1.5,rolled_copper if i%3 else copper,n=24)
  if j:
   for side in S:
    box(side*12,0,0,3,22,28,cast)
    box(side*11,-13,0,8,5,30,steel)
   box(0,12,0,16,3,12,black)
   disc(0,15,0,3,3,brass,up=True)
 end()
start('Breaker',24,0,.5)
box(0,0,0,23,30,9,cast)
box(0,0,5,20,25,3,steel)
box(0,0,7,12,20,2,black)
for side in S:
 disc(0,side*15,0,4,3,brass,up=True)
 for x in S:disc(x*8,side*10,7,1,1,iron,n=6)
end()
start('Toggle',24,0,.5)
box(0,0,12,4,4,14,iron)
box(0,0,18,13,7,5,terra)
end()
start('Lantern',25,0,.5)
for side in S:
 box(0,side*13,0,30,5,30,cast)
 box(0,side*10,0,29,1.5,29,bronze)
 for z in S:box(12*side,0,12*z,3,22,3,iron)
disc(0,15,0,3,3,brass,up=True)
end()
start('FrostGlass',25,0,.5)
box(0,0,0,24,21,24,5)
end()
start('MixerWheel',16,0,2.5)
ring_mesh(9,13,0,5.5,24,rolled_copper,iron)
disc(0,0,0,5,9,cast,cut=.23)
for i in range(8):
 a=i*pi/4
 spoke(a,4,10,1.6,1.25,4,steel)
 spoke(a,12,17,2.7,2.15,6,oak)
 for side in S:disc(11*cos(a),11*sin(a),side*3,1,.85,steel,n=6)
end()
start('BeltCollar',26,0,.5)
for side in S:
 box(12*side,-16,-10,3,9,10,steel)
 box(12*side,-20,-10,4,2,10,iron)
box(0,-20,-8,21,1,3,rubber)
end()
start('Fern',27,0,.5)
for i in range(9):
 a=i*2.4
 for j in range(4):
  r=2+3*j
  box(r*cos(a),-15+4*j+i%3,r*sin(a),5,5,5,27 if j<2 else 26)
end()
start('Coral',28,0,.5)
for i in range(7):
 a=i*2.4
 h=8+i*2
 x,z=9*cos(a),9*sin(a)
 disc(x,h*.5-16,z,3.8,h,36 if i%2 else 8,n=7,up=True)
 disc(x,h-16,z,4.2,2,37,n=7,up=True)
 disc(x,h-14.8,z,2.5,.5,6,n=7,up=True)
end()
start('Toucan',29,0,.5)
box(0,0,0,11,12,16,0)
box(0,7,6,12,11,12,1)
box(0,5,11,9,9,3,5)
box(0,8,17,8,6,13,9)
box(0,7,24,7,5,3,6)
box(0,-2,-11,8,4,11,1)
for side in S:
 box(side*6,9,9,1.6,4,4,15)
 box(side*7,9,9,1,2,2,0)
 box(side*3,-7,0,3,3,5,10)
end()
start('FlightWing',29,0,.5)
box(10,0,0,18,3,10,1)
for j in range(4):box(19+j*2,0,4-j*3,11,2,3,2 if j==0 else 0)
end()
start('ReefRay',30,0,.5)
box(0,0,0,12,4,20,13)
box(0,-2,0,10,1,15,5)
box(0,0,-18,1.5,1,18,0)
for side in S:
 box(side*4,2,7,2,1,3,0)
 box(side*4,0,11,2,2,5,14)
end()
start('RayFin',30,0,.5)
for j in range(6):
 box(2+j*3,0,j*.46,3.2,2,18-2.55*j,13 if j<4 else 14)
 if j<4:box(2+j*3,1,4-j%2*4,1.5,.5,1.5,15)
end()
for name,x,nano in [('ZincCell',31,False),('NanoTube',32,True)]:
 start(name,x,0,.5)
 for side in S:
  box(0,side*12,0,27,5,22,cast)
  box(0,side*9,0,26,1.5,22,rolled_copper)
  disc(0,side*15,0,3,3,brass,up=True)
  box(side*12,0,0,2,19,19,steel)
 for j in (-1,0,1):
  disc(7*j,0,0,3.5,18,14 if nano else bronze,n=12,up=True)
  for y in (-6,0,6):disc(7*j,y,0,3.9,1,steel,up=True)
 end()
start('WindCage',33,0,.5)
ring_mesh(12,15,0,20,24,steel,cast)
for side in S:
 for y in S:box(side*12,y*12,0,6,6,22,cast)
 for i in range(-2,3):box(i*4.4,0,side*11,1,24-2*abs(i),1,iron)
end()
start('WindRotor',33,0,.5)
disc(0,0,0,4,19,steel)
for i in range(6):spoke(i*pi/3,3,11,1.2,3.3,3,rolled_copper)
end()
# Complete the assembled preview with linked copies. The game draws only
# exposed plates and omits internal faces when multiple boilers join.
for name,angle in (('BoilerWall',pi/2),('BoilerWall',pi),('BoilerWall',-pi/2),('BoilerCap',pi)):
 ob=bpy.data.objects[name].copy()
 ob.rotation_euler[0 if name=='BoilerCap' else 2]=angle
 bpy.context.collection.objects.link(ob)
bpy.data.objects['Conrod'].rotation_euler[1]=.33984
for name in ('Press','Cog','LargeCog','Wheel','LargeWheel','Pump'):
 drive=bpy.data.objects['Spindle'].copy()
 drive.location=bpy.data.objects[name].location
 if name=='Pump':drive.name='PumpSpindle'
 bpy.context.collection.objects.link(drive)
# Keep linked display copies in the same editable group as their source.
for label,prefixes in [('01 | Buhar motoru ve kazan',('SteamFrame','Boiler','Conrod','Flywheel','Crosshead')),
                       ('02 | Su pompası',('Pump',)),('03 | Depot',('Depot',)),('04 | Yumurtalar',('Egg',))]:
 group=bpy.data.collections.new(label)
 bpy.context.scene.collection.children.link(group)
 for ob in list(bpy.context.collection.objects):
  if ob.name.startswith(prefixes):
   group.objects.link(ob)
   bpy.context.collection.objects.unlink(ob)
for ob in objects:
 ob.select_set(False)
for area in bpy.context.screen.areas:
 if area.type=='VIEW_3D':
  area.spaces.active.shading.color_type='TEXTURE'
  area.spaces.active.region_3d.view_rotation=Vector((.38,-1,.38)).to_track_quat('Z','Y')
  area.spaces.active.region_3d.view_location=(10.76,0,1.38)
  area.spaces.active.region_3d.view_distance=5.15
  area.spaces.active.overlay.show_overlays=False
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out,'Foundry.blend'))
with open(os.path.join(out,'foundry.bin'),'wb') as f:
 f.write(b'FDR2')
 for ob in objects:
  m=ob.data;m.calc_loop_triangles()
  f.write(struct.pack('<16sI',ob.name.encode(),len(m.loop_triangles)*3))
  for tri in m.loop_triangles:
   x,z,y=tri.normal
   if ob.name in ('Kiln','Embers','Billet'):
    shade=.81+.18*y-.09*x-.08*z
   elif ob.name in ('Pane','Liquid'):
    shade=1 if abs(x)<.5 else .88
   else:
    # Soft skylight plus a warm side key. Highlight bevels, keep undersides dark.
    shade=.805+.225*y+.087*x-.079*z
    if .15<abs(y)<.98 and y>0:shade+=.085
    shade=max(.52,min(1,shade))
   color=bytes(min(255,round(v*shade)) for v in bytes.fromhex(palette[tri.material_index] if tri.material_index<len(palette) else 'ffffff'))
   for i,loop in zip(tri.vertices,tri.loops):
    x,z,y=m.vertices[i].co
    u,v=m.uv_layers.active.data[loop].uv
    f.write(struct.pack('<3f',x,y,-z)+color+b'\xff'+struct.pack('<2f',u,1-v))
