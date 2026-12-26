"""Blender background build for the four pasture animals. Local forward is -Y."""
import bpy, math, random
from math import sin,cos,pi
from mathutils import Vector,noise
from pathlib import Path
root=Path(__file__).resolve().parents[1]/'assets'/'gear'
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(71)
points=[]; faces=[]; colors=[]
cream=(.91,.84,.68)
ink=(.028,.021,.019)
nose=(.68,.31,.265)
pink=(.86,.48,.38)
hoof=(.14,.105,.08)
tan=(.39,.208,.095)
wool=(.86,.77,.56)
slate=(.094,.066,.05)
def tint(c,k):
    return tuple(min(1,max(.006,x*k)) for x in c)

def coat(v):
    x,y,z=v
    w=noise.noise(v*6.3)+.32*noise.noise(v*18)
    if kind==0:
        # Dark saddle, shoulder and rump broken up by a pale blaze.
        q=sin(10*y+2*x+1.35*w)+.6*cos(9*z+4*x)+.55*w
        if y<-.6: q=abs(x)*21-1.1+w
        return tint((.037,.031,.029) if q>-.08 else cream,.86+.18*z+.06*w)
    if kind==1:return tint(pink,.78+.27*z+.08*w)
    if kind==2:return tint(wool,.78+.28*z+.16*w)
    k=max(0,min(1,(.38-z)*6+w*.25))
    return tint(tuple(a*(1-k)+b*k for a,b in zip(tan,cream)),1+.22*w)
def surface(rings,c,fleece=False):
    n=len(rings[0]); base=len(points)
    for i,ring in enumerate(rings):
        for j,p in enumerate(ring):
            v=Vector(p)
            if fleece:
                v+=Vector((v.x,v.y*.42,v.z-.52)).normalized()*(.032*noise.noise(22*v)+.012*noise.noise(42*v))
            points.append(v)
            colors.append(c(v) if callable(c) else c)
            if i:
                a=base+(i-1)*n+j;b=base+(i-1)*n+(j+1)%n
                faces.append((a,b,b+n,a+n))
    faces.extend([tuple(range(base+n-1,base-1,-1)),tuple(range(len(points)-n,len(points)))])
def loft(profile,c,n=32,steps=4,fleece=False):
    # Cross sections from snout to tail, specified as depth, midline, width, height.
    rows=[]
    for i in range(len(profile)-1):
        a,b,d,e=[Vector(profile[min(len(profile)-1,max(0,i+k))]) for k in (-1,0,1,2)]
        for j in range(steps):
            u=j/steps
            rows.append(b+.5*u*(d-a+u*(2*a-5*b+4*d-e+u*(3*b-3*d+e-a))))
    rows.append(profile[-1])
    surface([[(w*cos(j*2*pi/n),y,z+h*sin(j*2*pi/n)) for j in range(n)] for y,z,w,h in rows],c,fleece)
def oval(p,r,c,tilt=0,lean=0,n=14):
    from mathutils import Euler
    rot=Euler((tilt,lean,0)).to_matrix()
    rows=[]
    for i in range(n//2+1):
        u=(i/(n//2)-.5)*(pi-.015)
        rows.append([Vector(p)+rot@Vector((r[0]*cos(u)*cos(2*pi*j/n),r[1]*cos(u)*sin(2*pi*j/n),r[2]*sin(u))) for j in range(n)])
    surface(rows,c)
def tube(path,c,n=10):
    rows=[]
    for i,(x,y,z,r) in enumerate(path):
        t=(Vector(path[min(i+1,len(path)-1)][:3])-Vector(path[max(0,i-1)][:3])).normalized()
        a=t.cross(Vector((1,0,0)) if abs(t.x)<.85 else Vector((0,1,0))).normalized()
        b=t.cross(a)
        rows.append([Vector((x,y,z))+r*(a*cos(j*2*pi/n)+b*sin(j*2*pi/n)) for j in range(n)])
    surface(rows,c)
def save(name):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],faces)
    mesh.update()
    attr=mesh.color_attributes.new(name='Coat',type='FLOAT_COLOR',domain='POINT')
    for v,rgb in zip(attr.data,colors):v.color=(*rgb,1)
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    for f in mesh.polygons:f.use_smooth=True
    bpy.ops.export_scene.gltf(filepath=str(root/(name+'.glb')),use_selection=True,export_format='GLB',export_animations=False,export_vertex_color='ACTIVE',export_materials='NONE')
    points.clear();colors.clear();faces.clear()
    return obj

for kind in range(4):
    cow,pig,sheep,hare=[kind==i for i in range(4)]
    if cow:
        loft([(-.79,.67,.05,.06),(-.66,.65,.13,.133),(-.48,.58,.167,.205),(-.337,.534,.211,.247),(-.1,.511,.245,.247),(.12,.506,.242,.251),(.35,.549,.227,.233),(.47,.56,.186,.205),(.53,.55,.101,.13),(.55,.55,.012,.02)],coat,48,6)
        loft([(-.956,.525,.079,.048),(-.87,.555,.105,.083),(-.78,.657,.149,.132),(-.705,.691,.144,.127),(-.61,.682,.101,.093),(-.57,.655,.04,.04)],coat)
        oval((0,-.939,.529),(.118,.072,.069),nose)
        oval((0,.21,.294),(.124,.141,.082),nose)
        tube([(0,.46,.708,.022),(0,.563,.62,.019),(.018,.589,.4,.014),(.05,.58,.233,.012)],cream)
        oval((.051,.58,.217),(.028,.026,.084),ink)
        for s in [-1,1]:
            for y in [.156,.26]:oval((s*.052,y,.218),(.016,.016,.038),nose)
            tube([(s*.096,-.699,.766,.034),(s*.143,-.691,.799,.027),(s*.183,-.699,.839,.016),(s*.192,-.721,.879,.002)],cream)
    if pig:
        loft([(-.913,.435,.086,.059),(-.806,.451,.103,.098),(-.677,.52,.165,.169),(-.55,.527,.204,.192),(-.348,.481,.266,.266),(-.05,.479,.299,.29),(.235,.49,.294,.279),(.427,.49,.244,.26),(.553,.468,.152,.181),(.596,.469,.015,.025)],coat,40)
        oval((0,-.913,.444),(.109,.046,.077),nose)
        tube([(0,.515,.593,.016)]+[(.055*sin(i*.42),.603+i*.004,.58+.052*cos(i*.42),.014-i*.00036) for i in range(20)],nose)
    if sheep:
        loft([(-.59,.586,.077,.095),(-.485,.541,.194,.213),(-.29,.519,.264,.276),(.04,.521,.289,.287),(.338,.524,.259,.271),(.477,.523,.179,.212),(.541,.53,.02,.04)],coat,58,8,True)
        loft([(-.869,.536,.05,.042),(-.773,.592,.1,.09),(-.668,.666,.144,.141),(-.565,.665,.145,.155),(-.427,.564,.132,.138)],slate)
        oval((0,-.857,.539),(.071,.042,.045),ink)
        oval((0,-.58,.766),(.146,.138,.082),coat,n=24)
        oval((0,.5,.433),(.07,.085,.156),coat,.22)
    if hare:
        loft([(-.59,.545,.083,.09),(-.45,.49,.151,.159),(-.282,.39,.211,.231),(-.05,.394,.244,.249),(.231,.422,.286,.298),(.416,.396,.231,.239),(.53,.388,.03,.04)],coat,36)
        loft([(-.79,.514,.047,.04),(-.718,.54,.141,.105),(-.593,.61,.196,.179),(-.477,.64,.162,.164),(-.414,.628,.072,.095)],coat)
        oval((0,.544,.443),(.111,.118,.119),cream)
        oval((0,-.792,.523),(.036,.024,.022),nose)
    for s in [-1,1]:
        x,y,z,r=[(.122,-.837,.675,.024),(.149,-.713,.548,.021),(.127,-.722,.666,.023),(.162,-.677,.637,.034)][kind]
        oval((s*x,y,z),(r,r,r*.92),ink)
        oval((s*(x+r*.54),y-r*.71,z+r*.39),(r*.19,)*3,cream,n=8)
        if not hare:
            a,b,h=[(.052,-1.001,.548),(.047,-.955,.448),(.034,-.892,.545)][kind]
            oval((s*a,b,h),(.014,.009,.019),ink,0,s*.42)
            tube([(0,b+.01,h-.048,.004),(s*a,b+.012,h-.052,.004),(s*a*1.55,b+.046,h-.047,.002)],ink)
        if cow or sheep:
            y,z=(-.689,.725) if cow else (-.582,.709)
            oval((s*.198,y,z),(.119,.042,.052),ink,0,s*(.26 if sheep else -.27))
            oval((s*.201,y-.029,z),(.088,.017,.029),hoof,0,s*(.26 if sheep else -.27))
        if pig:
            tube([(s*.106,-.592,.647,.057),(s*.164,-.613,.728,.069),(s*.206,-.658,.779,.036),(s*.231,-.717,.765,.004)],pink)
            oval((s*.157,-.663,.718),(.038,.02,.065),nose,0,s*.65)
        if hare:
            oval((s*.104,-.452,.909),(.067,.051,.244),tan,-.35,s*.19,22)
            oval((s*.104,-.486,.92),(.043,.029,.198),nose,-.35,s*.19,20)
            oval((s*.065,-.741,.498),(.073,.059,.055),cream)
            for j in range(3):
                tube([(s*.092,-.769,.49+j*.013,.0025),(s*.235,-.78,.47+j*.039,.001)],cream,5)
    body=save('animal'+str(kind))
    body.location.x=kind*1.8
    height=[.426,.346,.383,.316][kind]
    for rear in (False,True):
        h=height
        if hare:
            if rear:
                oval((0,0,.016),(.133,.177,.257),coat,-.34,n=20)
                tube([(0,-.087,-.084,.079),(0,.105,-.225,.048),(0,.09,-.271,.036)],tan)
            else:
                tube([(0,0,.119,.077),(0,.039,-.061,.053),(0,-.032,-.282,.036)],tan)
            oval((0,-.046,-h+.044),(.058,.174 if rear else .097,.044),cream)
        else:
            upper=[.092,.098,.076][kind]*(1.16 if rear else 1)
            c=slate if sheep else pink if pig else cream
            joint=.046 if rear else -.018
            tube([(0,0,.158,upper*.73),(0,0,.045,upper),(0,-.019,-.041,upper*.83),
                  (0,joint,-h*.52,.049),(0,joint,-h*.58,.047),(0,.009,-h+.095,.032),
                  (0,.004,-h+.066,.041),(0,-.015,-h+.039,.037)],c,14)
            for s in [-1,1]:
                oval((s*.024,-.027,-h+.039),(.027,.068,.039),hoof,.07)
        obj=save(('hind' if rear else 'leg')+str(kind))
        for s in [-1,1]:
            if s==1:
                obj=obj.copy()
                bpy.context.collection.objects.link(obj)
            obj.location=(kind*1.8+s*[.139,.157,.145,.145][kind],(.31 if not hare else .231) if rear else -.335,h)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Pasture.blend'))

