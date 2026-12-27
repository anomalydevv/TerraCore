"""Relay night creatures. Units are metres, local +Z faces the player in game."""
import bpy
from math import sin, cos, tau
from pathlib import Path

root=Path(__file__).resolve().parents[1]/"assets"/"gear"
bpy.ops.wm.read_factory_settings(use_empty=True)
points,faces,colors=[],[],[]
def loft(c,rows,n=10):
    n=max(12,n+4)
    first=len(points)
    for y,x,z,w,d in rows:
        for k in range(n):
            a=tau*(k+.5)/n
            points.append((x+w*sin(a),-z-d*cos(a),y))
            colors.append(tuple(v/255 for v in bytes.fromhex(c)))
    for j in range(len(rows)-1):
        for i in range(n):
            a=first+j*n+i
            b=first+j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    faces.append(tuple(range(first+n-1,first-1,-1)))
    faces.append(tuple(range(len(points)-n,len(points))))
def oval(c,x,y,z,w,h,d,n=10):
    loft(c,[(y+h*t,x,z,w*r,d*r) for t,r in [(-1,.27),(-.68,.79),(-.08,1),(.61,.85),(1,.3)]],n)
def spike(c,a,b,r,n=6):
    x,y,z=a
    u,v,w=b
    loft(c,[(y-.003,x,z,r*.75,r*.75),(y,x,z,r,r),(v,u,w,.001,.001)],n)
def hoop(c,x,y,z,w,h,d,n=10):
    loft(c,[(y-h,x,z,w,d),(y+h,x,z,w,d)],n)
def save(name):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],faces)
    mesh.update()
    attr=mesh.color_attributes.new(name='Coat',type='FLOAT_COLOR',domain='POINT')
    # The opaque gear shader reserves half alpha for luminous inlays.
    lights={"ffb91c","fffbaa","ff7409","fff374","ee062f","ff9467","ffcc87"}
    for v,rgb in zip(attr.data,colors):
        key=bytes(round(i*255) for i in rgb).hex()
        v.color=(*rgb,.5 if key in lights else 1)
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
# Closed, bevelled trims and hand-shaped costume panels.
from mathutils import Vector, Quaternion

def rod(c, a, b, r, end=None, n=7):
    axis=(Vector(b)-Vector(a)).normalized()
    u=axis.orthogonal().normalized()
    v=axis.cross(u)
    n=max(12,n+4)
    first=len(points)
    for base,radius in [(a,r),(b,r if end is None else end)]:
        for k in range(n):
            ang=k*tau/n
            x,y,z=Vector(base)+radius*(u*cos(ang)+v*sin(ang))
            points.append((x,-z,y))
            colors.append(tuple(v/255 for v in bytes.fromhex(c)))
    for k in range(n):
        i=first+k
        j=first+(k+1)%n
        faces.append((i,j,j+n,i+n))
    faces.extend([tuple(range(first+n-1,first-1,-1)),tuple(range(first+n,first+2*n))])

def panel(c, outline, depth=.009):
    i=len(points)
    n=len(outline)
    for dz in (0,-depth):
        for x,y,z in outline:
            points.append((x,-z-dz,y))
            colors.append(tuple(v/255 for v in bytes.fromhex(c)))
    faces.extend([tuple(range(i,i+n)),tuple(reversed(range(i+n,i+2*n)))])
    for k in range(n):
        a=i+k
        b=i+(k+1)%n
        faces.append((a,b,b+n,a+n))

def trim(c, path, r=.004):
    for a,b in zip(path,path[1:]): rod(c,a,b,r,n=5)

def stud(c,x,y,z,r=.007):
    rod(c,(x,y,z-.006),(x,y,z+.005),r,r*.8,8)

coal="090914"
gold="fbb545"
brass="b46626"
leather="49231b"
ivory="fff2cc"
wine="970923"
scarlet="ed1930"
slate="19162c"

def portrait(v):
    # Furrowed sockets and recessed cheek planes. Local z is the face axis.
    z=.043 if v else .105
    y=.79 if v else .745
    skin="c5aec8" if v else "79a474"
    shadow="745579" if v else "345442"
    cheek="a184ae" if v else "537e52"
    def pt(x,h,d):return (x,y+h,z+d)
    loft(skin,[(y+h,0,z+d,w,t) for h,d,w,t in [
        (-.135,.046,.046,.052),(-.103,.034,.079,.076),(-.046,.009,.1,.093),
        (.006,0,.121,.108),(.076,-.008,.117,.102),(.115,-.018,.078,.073)]],12)
    for s in [-1,1]:
        def plane(c,coords,depth=.009):
            panel(c,[pt(s*x,h,d) for x,h,d in coords],depth)
        if v:
            plane(skin,[(.091,.022,.009),(.179,.078,-.041),(.133,-.03,-.009),(.092,-.056,.018)],.03)
            plane("713858",[(.112,.006,.011),(.163,.06,-.026),(.124,-.022,.002)])
            if s==1:
                stud(gold,*pt(.132,-.029,.006))
                rod(scarlet,pt(.132,-.033,.006),pt(.132,-.067,.006),.009,.002)
        else:
            oval(shadow,*pt(s*.113,-.019,0),.021,.034,.022,7)
        plane(cheek,[(.017,-.032,.106),(.097,-.011,.076),(.078,-.063,.083),(.043,-.081,.099)],.025)
        # Lower eyelid rises towards temples, upper lid cuts across the iris.
        plane(coal,[(.008,.012,.116),(.099,.033,.083),(.096,-.009,.085),(.046,-.03,.109),(.016,-.019,.116)],.029)
        if v:
            plane("ee062f",[(.018,.003,.118),(.087,.021,.094),(.065,-.004,.105),(.038,-.008,.116)])
            stud("ff9467",*pt(s*.05,.004,.114),.007)
        else:
            stud("ff7409",*pt(s*.054,-.001,.114),.023 if s==1 else .015)
            stud("fff374",*pt(s*.054,-.001,.122),.014 if s==1 else .008)
        plane(shadow if not v else coal,[(.004,.006,.121),(.015,.024,.119),(.094,.048,.082),(.107,.034,.08),(.052,.017,.108)],.023)
        if v:
            plane("332036",[(.085,-.054,.084),(.056,-.084,.106),(.071,-.06,.099)])
        else:
            plane("253e31",[(.043,-.029,.111),(.067,-.04,.105),(.073,-.056,.096),(.05,-.042,.105)])
    loft(cheek,[(y-.054,0,z+.106,.019,.011),(y-.042,0,z+.121,.018,.016),
                (y+.023,0,z+.094,.009,.012)],5)
    panel(coal,[pt(-.063,-.062,.106),pt(-.019,-.069,.115),pt(.029,-.066,.115),
                pt(.066,-.054,.103),pt(.045,-.097,.112),pt(.008,-.105,.116),pt(-.048,-.094,.11)],.025)
    for s in (-1,1):
        rod(ivory,pt(.035*s,-.067,.119),pt(.032*s,-(.107 if v else .082),.12),.009,.001 if v else .006)
        if not v:
            rod("dfc180",pt(.016*s,-.099,.12),pt(.017*s,-.081+s*.005,.121),.008,.006,5)
    if v:
        # Swept-back raven hair, widow's peak and a pair of silver temples.
        loft(coal,[(y-.115,0,z-.062,.101,.056),(y+.002,0,z-.046,.131,.093),
            (y+.082,0,z-.015,.137,.126),(y+.128,0,z-.028,.114,.122),(y+.16,0,z-.079,.062,.076)],12)
        for s in [-1,1]:
            panel(coal,[pt(0,.036,.116),pt(s*.11,.086,.074),pt(s*.109,.119,.049),pt(0,.135,.098)],.03)
            for j in range(3):
                x=.029+j*.036
                rod(["211c35","151328","26203b"][j],pt(s*x,.079+.008*j,.084-.012*j),
                    pt(s*(x+.027),.174-.012*j,-.115),.039,.003,7)
            rod(coal,pt(s*.106,.066,.04),pt(s*.093,-.075,.051),.029,.005)
            rod("82819a",pt(s*.119,.044,.05),pt(s*.14,.103,-.105),.014,.003)
            rod("494860",pt(s*.12,.036,.05),pt(s*.144,.081,-.101),.009,.002)
    else:
        # Battered brass pit helmet and a shielded, ribbed lantern.
        trim("293425",[pt(-.093,-.026,.085),pt(-.061,-.053,.108),pt(-.065,-.106,.092)],.004)
        for h in [-.053,-.069,-.085]:
            rod("cba365",pt(-.076,h,.106),pt(-.053,h-.005,.114),.003)
        loft("945024",[(y+.055,0,z,.141,.127),(y+.096,0,z-.008,.133,.121),
                        (y+.142,0,z-.018,.096,.091),(y+.161,0,z-.017,.045,.058)],14)
        hoop("41291d",0,y+.073,z,.144,.019,.132,14)
        hoop("c47a2d",0,y+.05,z+.007,.161,.009,.158,14)
        for s in [-1,1]:
            trim(brass,[pt(s*.117,.086,.049),pt(s*.08,.141,.04),pt(s*.035,.16,.02)],.009)
            stud(gold,*pt(s*.088,.073,.105))
        for c,r,d in [("452819",.061,.158),(gold,.051,.169),("5c311a",.043,.176),("ffb91c",.033,.18),("fffbaa",.024,.185)]:
            rod(c,pt(.014,.099,d-.023),pt(.014,.099,d),r,n=12)
        for j in range(3):
            x=-.063-.029*j
            oval("41703b",*pt(x,.148-.014*j,-.012),.039,.018,.061,8)
            rod("8db03f",pt(x,.147-.014*j,-.002),pt(x-.026,.184-.004*j,-.014),.009,.001)

def mantle():
    # Deep alternating pleats with a satin lining, scalloped at the hem.
    for s in [-1,1]:
        for j in range(6):
            a,b=j/6,(j+1)/6
            def hem(k):
                return (s*(.34*k/6),.108+(.062 if k%2 else 0)-.046*k/6,-.242+.074*k/6+.031*(k%2))
            panel(["600a24","990e25"][j%2],[hem(j),hem(j+1),(s*.21*b,.621,-.064),(s*.21*a,.621,-.064)],.029)
            trim("cf7334",[hem(j),hem(j+1)],.004)
        trim(brass,[hem(6),(s*.207,.622,-.057)],.005)
        edge=[(s*.061,.607,.084),(s*.167,.636,.052),(s*.226,.804,-.054),(s*.105,.737,-.116)]
        panel("540b21",edge,.026)
        trim(gold,edge[1:],.005)
        panel(scarlet,[(s*.107,.643,.056),(s*.159,.649,.056),(s*.204,.774,-.03)],.016)

def uniform(v):
    cloth=slate if v else "153837"
    loft(cloth,[(.309,0,-.011,.15,.103),(.421,0,0,.111,.084),(.558,0,.008,.158,.115),
                (.605,0,.007,.169,.106),(.661,0,0,.078,.08)])
    if v:
        mantle()
        panel(wine,[(-.098,.617,.113),(.098,.617,.113),(0,.396,.104)],.036)
        for s in [-1,1]:
            lapel=[(s*.062,.65,.097),(s*.137,.595,.099),(s*.091,.565,.126),
                   (s*.108,.551,.118),(s*.008,.419,.109)]
            panel("302944",lapel,.029)
            trim(brass,lapel[1:],.004)
            for j in range(3):
                stud(gold,s*(.052-j*.009),.534-.035*j,.132)
            for j in range(5):
                a=j*.24
                stud(gold,s*(.083+.018*j),.625-.038*sin(a*3),.112-.01*j,.005)
        for i in range(3):
            h=.614-i*.034
            w=.058-i*.008
            panel("eee3d3" if i!=1 else "afa8b1",[(-w,h,.15),(0,h-.051,.155),(w,h,.15),(0,h+.012,.15)],.033)
        for c,r,d in [(gold,.036,.162),("650517",.026,.17),(scarlet,.02,.179)]:
            rod(c,(0,.625,d-.018),(0,.625,d),r,n=6)
        stud("ffcc87",-.007,.633,.185,.005)
        hoop(coal,0,.41,0,.125,.017,.099)
    else:
        for i in range(9):
            a=i*tau/9
            spike(cloth,(.112*sin(a),.343,.079*cos(a)),(.164*sin(a),.235+.052*sin(i*14),.1*cos(a)),.048)
        for s in [-1,1]:
            strap=[(s*.117,.626,.083),(s*.095,.545,.121),(s*.078,.429,.096)]
            trim(leather,strap,.026)
            stud(gold,s*.102,.562,.142,.012)
            rod("b97032",(s*.069,.541,.144),(s*.12,.541,.133),.007)
            # Riveted twin oxygen cylinders and bent breathing hose.
            oval("407575",s*.067,.564,-.125,.063,.184,.068)
            for h in [.462,.639]:
                hoop(brass,s*.067,h,-.125,.059,.012,.066)
            trim("5e4123",[(s*.066,.709,-.128),(s*.077,.773,-.112),(s*.128,.737,-.039),(s*.134,.606,.052)],.018)
        hoop(leather,0,.41,0,.147,.033,.114)
        stud(brass,0,.408,.114,.036)
        stud("462b21",0,.408,.124,.023)
        for s in [-1,1]:
            stud(gold,s*.059,.409,.113)
        # Torn bib, rusty exposed grille, tool pouch.
        panel("0b1719",[(-.067,.582,.129),(.054,.557,.131),(.037,.462,.119),(-.045,.48,.124)],.022)
        for j in range(3):
            rod("b3a271",(-.055+j*.005,.556-j*.029,.135),(.034-j*.002,.544-j*.027,.135),.009,.004)
        hoop("79422a",-.114,.392,.082,.047,.056,.042,6)
        hoop("a66432",-.114,.424,.082,.051,.013,.047,6)
        stud(gold,-.114,.409,.123)
        for j in range(3):
            oval("ed9334",-.157-j*.018,.664+j*.018,.022,.049-j*.007,.015,.052,8)

def hand(v,skin,side):
    # Local frame at the wrist: +x toward the pinky, +z out of the back of the hand.
    start=len(points)
    nail="25182f" if v else "c2b184"
    joint="ac91aa" if v else "507844"
    loft(skin,[(.007,0,0,.026,.023),(-.012,0,0,.029,.023),
               (-.027,-.002,0,.041,.025),(-.054,.001,0,.047,.02),
               (-.068,0,.001,.04,.014)],12)
    # Thumb pad, proximal joint and slightly opposed distal joint.
    oval(skin,-.025,-.037,-.009,.021,.022,.015,8)
    loft(skin,[(-.026,-.019,-.004,.014,.014),(-.032,-.042,-.008,.016,.016),
               (-.048,-.058,-.015,.013,.014),(-.059,-.061,-.023,.011,.011),
               (-.071,-.059,-.032,.009,.009),(-.075,-.057,-.035,.005,.005)],8)
    loft(nail,[(-.059,-.068,-.023,.004,.006),(-.069,-.067,-.03,.005,.006),
               (-.079,-.062,-.039,.001,.001)],6)

    # Different knuckle heights and progressively tighter curl toward the little finger.
    for x,y,length,r,splay,curl in [
        (-.032,-.059,.059,.0115,-.009,.017),
        (-.010,-.062,.065,.0115,-.002,.024),
        ( .012,-.06, .059,.0105, .005,.026),
        ( .032,-.053,.048,.009,  .011,.027)]:
        if not v:
            r*=1.09
            splay*=1.35
            curl*=.82
        oval(joint,x,y+.005,.009,r*.91,r*.89,r*.67,7)
        # Each digit is one continuous mesh through both bends.
        def finger(t,depth,width):
            return (y-length*t,x+splay*t,.005-curl*depth,r*width,r*width)
        loft(skin,[finger(-.16,0,.96),finger(.08,0,1),finger(.4,.04,.85),
                   finger(.48,.09,.94),finger(.74,.37,.77),finger(.8,.45,.8),
                   finger(.97,.87,.63),finger(1,1,.36)],8)
        tip=.012 if v else .004
        loft(nail,[(y-length*.76,x+splay*.76,.005-curl*.41+r*.64,r*.48,.003),
                   (y-length*.94,x+splay*.94,.005-curl*.77+r*.62,r*.65,.004),
                   (y-length-tip,x+splay,.004-curl-tip*.75,.001,.001)],6)
    # Rotate the palm inward and blend the wrist into the forearm.
    roll=.52 if v else .32
    bend=.34 if v else .56
    for k in range(start,len(points)):
        x,neg_z,y=points[k]
        z=-neg_z
        angle=roll*min(1,max(0,-y/.033))
        u=x*cos(angle)+z*sin(angle)
        w=z*cos(angle)-x*sin(angle)
        points[k]=(side*u,-(.086+w*cos(bend)-y*sin(bend)),-.269+y*cos(bend)+w*sin(bend))

def arm(v,side):
    cloth=slate if v else "214442"
    skin="c6acbf" if v else "628c60"
    loft(cloth,[(.027,0,0,.042,.045),(-.047,0,0,.069,.068),(-.174,0,.016,.042,.048)])
    loft("242036" if v else "704326",[(.034,0,0,.045,.051),(-.003,0,0,.076,.082),(-.051,0,0,.079,.082)])
    hoop(gold if v else brass,0,-.051,0,.08,.006,.083)
    stud(gold,0,-.022,.08,.009)
    loft(cloth if v else skin,[(-.151,0,.021,.049,.054),(-.214,0,.042,.044,.047),(-.281,0,.092,.03,.03)])
    hoop(wine if v else leather,0,-.169,.023,.051,.018,.056)
    for j in range(2):
        hoop(gold if v else "987b48",0,-.226-j*.02,.055+.014*j,.045,.006,.052)
    hand(v,skin,side)

def leg(v):
    loft("21192d" if v else "1a3132",[(0,0,0,.067,.072),(-.136,0,.01,.056,.066),(-.274,0,-.008,.039,.049)])
    hide="1a1122" if v else leather
    loft(hide,[(-.314,0,0,.054,.064),(-.26,0,-.006,.047,.056),(-.158,0,.009,.063,.07)])
    hoop(brass if v else "936036",0,-.162,.009,.065,.01,.072)
    stud(gold if v else "876346",0,-.166,.078,.018 if v else .032)
    hoop("3e2932" if v else "744126",0,-.265,0,.056,.014,.062)
    stud(gold,0,-.265,.059,.01)
    loft(hide,[(-.349,0,.033,.063,.112),(-.312,0,.036,.062,.106),(-.282,0,.001,.05,.058)])
    hoop(coal,0,-.35,.033,.064,.01,.114)
    if not v: oval("896240",0,-.32,.102,.061,.025,.046,8)

for vampire in (False,True):
    name="vesper" if vampire else "bog"
    uniform(vampire)
    portrait(vampire)
    for side in (-1,1):
        for i in range(4):
            oval("322438" if vampire else "455646",side*(.08+.016*i),.645-.009*i,-.035,.039,.024,.062)
        for i in range(3):
            stud("efbc79" if vampire else "b7ad83",side*.064,.59-.042*i,.101,.006)
    if vampire:
        oval("962036",0,.628,.113,.019,.024,.009)
        trim("ffcc87",[(-.068,.659,.092),(0,.601,.124),(.068,.659,.092)],.003)
    else:
        for i in range(5):rod("cab684",(-.08+i*.016,.52+i*.009,.103),(-.073+i*.016,.496+i*.009,.104),.002)
    offset=.43 if vampire else -.43
    save(name+"Body").location.x=offset
    for side in (-1,1):
        arm(vampire,side)
        obj=save(name+("Arm" if side>0 else "RightArm"))
        obj.location=(offset+side*.184,0,.61)
    leg(vampire)
    boot=save(name+"Leg")
    boot.location=(offset+.082,0,.361)
    other=boot.copy()
    bpy.context.collection.objects.link(other)
    other.location.x=offset-.082
# Preview rig stays in Blender. The runtime meshes were exported above.
scene=bpy.context.scene
# Bake Blender curves for the runtime shoulder and torso pivots.
scene.frame_start=1
scene.frame_end=31
tracks=[]
for prefix in ("bog","vesper"):
    for suffix in ("Arm","RightArm","Body"):
        obj=bpy.data.objects[prefix+suffix]
        angles=([0,-9,-14,17,11,0] if suffix=="Body" else
            ([-24,-72,-148,-86,-48,-24] if suffix=="Arm" else [-38,-24,-52,-114,-92,-38]))
        for frame,deg in zip((1,9,18,23,26,31),angles):
            obj.rotation_euler.x=deg*tau/360*(.78 if prefix=="vesper" else 1)
            obj.keyframe_insert(data_path="rotation_euler",index=0,frame=frame)
        samples=[]
        for frame in range(1,32):
            scene.frame_set(frame)
            samples.append("%.6ff"%obj.rotation_euler.x)
        tracks.append("{"+",".join(samples)+"}")
scene.frame_set(1)
(root.parents[1]/"game/src/ecology/strike.inc").write_text(",\n".join(tracks))
scene.render.engine="CYCLES"
scene.cycles.samples=12
scene.cycles.use_denoising=True
scene.render.resolution_x=1280
scene.render.resolution_y=800
scene.render.resolution_percentage=100
scene.world=bpy.data.worlds.new("Dusk")
scene.world.color=(.018,.024,.058)
material=bpy.data.materials.new("Nightwatch | enamel and lanterns")
material.use_nodes=True
tree=material.node_tree
bsdf=tree.nodes.get("Principled BSDF")
attr=tree.nodes.new("ShaderNodeVertexColor")
attr.layer_name="Coat"
attr.location=(-720,300)
inv=tree.nodes.new("ShaderNodeMath")
inv.operation='SUBTRACT'
inv.inputs[0].default_value=1
inv.location=(-500,0)
scale=tree.nodes.new("ShaderNodeMath")
scale.operation='MULTIPLY'
scale.inputs[1].default_value=6
scale.location=(-300,0)
tree.links.new(attr.outputs["Alpha"],inv.inputs[1])
tree.links.new(inv.outputs[0],scale.inputs[0])
tree.links.new(scale.outputs[0],bsdf.inputs["Emission Strength"])
tree.links.new(attr.outputs["Color"],bsdf.inputs["Emission Color"])
tree.links.new(attr.outputs["Color"],bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value=.57
for mesh in bpy.data.meshes:
    mesh.materials.append(material)
for obj in list(scene.objects):
    if "Arm" in obj.name:
        obj.rotation_euler.x=-.21 if "vesper" in obj.name else (-.78 if obj.location.x<-.43 else -.35)
        obj.rotation_euler.y=-.16 if obj.location.x>(.43 if "vesper" in obj.name else -.43) else .16
    if obj.name.startswith("vesper"): obj.location.z+=.054

studio=bpy.data.collections.new("Portrait lights and floor")
scene.collection.children.link(studio)
def fixture(name, data, pos, target=(0,0,.49)):
    ob=bpy.data.objects.new(name,data)
    studio.objects.link(ob)
    ob.location=pos
    ob.rotation_euler=(Vector(target)-Vector(pos)).to_track_quat('-Z','Y').to_euler()
    ob.hide_set(True)
    return ob
cam=bpy.data.cameras.new("Portrait")
cam.type="ORTHO"
cam.ortho_scale=1.99
scene.camera=fixture("Portrait",cam,(.45,-4,1.21))
for name,pos,color,power,size in [
    ("Lantern",(-1.8,-2,2.6),(1,.75,.5),90,1.7),
    ("Moonlight",(1.7,-1.6,1.5),(.55,.67,1),46,1.6),
    ("Rim",(.5,1.3,1.8),(.43,.72,1),155,1.1)]:
    light=bpy.data.lights.new(name,"AREA")
    light.energy=power
    light.color=color
    light.size=size
    fixture(name,light,pos)
floor=bpy.data.meshes.new("Studio floor")
floor.from_pydata([(-20,-20,0),(20,-20,0),(20,20,0),(-20,20,0)],[],[(0,1,2,3)])
mat=bpy.data.materials.new("Midnight")
mat.diffuse_color=(.017,.025,.052,1)
floor.materials.append(mat)
fixture("Floor",floor,(0,0,0)).rotation_euler=(0,0,0)
bpy.ops.object.select_all(action="DESELECT")
for area in bpy.context.screen.areas:
    if area.type=="VIEW_3D":
        space=area.spaces.active
        space.shading.color_type="VERTEX"
        space.region_3d.view_location=(0,0,.48)
        space.region_3d.view_distance=1.89
        space.region_3d.view_rotation=Quaternion((1,0,0),1.41)
        space.region_3d.view_perspective="ORTHO"
        space.shading.show_cavity=True
        space.overlay.show_overlays=False
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(root/"Nightwatch.blend"))
