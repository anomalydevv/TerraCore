"""Generate the workshop's original 32 px pixel materials. Tile 0 is white."""
from pathlib import Path
from random import Random
from PIL import Image

atlas=Image.new('RGBA',(256,224),'white')

def rgb(hexcode):
    return tuple(bytes.fromhex(hexcode))

def value(base,shift):
    return tuple(max(0,min(255,round(c+shift))) for c in base)

def paint(tile,base,amount=4,grain=0):
    rand=Random(1217+tile)
    tone=rgb(base)
    # Clusters stay visible at the scale of an inventory icon.
    patches=[[rand.randint(-amount,amount) for i in range(8)] for j in range(8)]
    fibers=[rand.randint(-grain,grain) for i in range(32)]
    for x in range(32):
        for y in range(32):
            noise=patches[y//4][x//4]+fibers[x]+rand.randint(-2,2)
            if tile in (4,5,18):
                # Vertical-cut timbers, with a slight shift in grain midway down.
                grain_x=(x+int((y+x//8*3)%29<6))%32
                noise+=.55*fibers[grain_x]+rand.randrange(-4,4)
                if tile==5:
                    board=x//8
                    noise+=(-6,11,-1,5)[board]
                    noise+=(-43,17,4,1,0,0,-3,-15)[x%8]
                    noise-=max(0,4-min(y,31-y))*8+max(0,3-min(x,31-x))*5
                if tile==4:
                    noise+=(-27,-13,7,7,3,0,0,0)[min(x,31-x,7)]
                if tile==18:
                    noise-=max(0,4-min(y,31-y))*5
            if tile in (1,2,3,6,8,9,10,11,13,14,15,16,17,19,20,21):
                # Rolled and cast metal have different directional highlights.
                if tile in (8,9):
                    noise+=12 if (x+y)//4 in (4,5,10) else 0
                    noise+=(-42,32,8,0)[min(3,x,y,31-x,31-y)]
                if tile in (3,10,13,14,15,19,20):
                    noise+=(28,13,0,0,-2,-5,-13,-25)[y//4]
                    if y==0:noise+=14
                if tile in (11,21):
                    noise+=(-33,0,14,28,27,12,3,0,0,0,-5,-5,-4,-6,-22,-34)[x//2]
                if tile==16:
                    # End of a turned square bar, with a recessed centre mark.
                    n=min(x,y,31-x,31-y)
                    noise+=(-42,29,11,-20,0)[min(n,4)]
                    if (x-15.5)**2+(y-15.5)**2<11: noise-=75
                if tile==17:
                    noise-=max(0,4-min(x,31-x,y,31-y))*7
                if rand.randrange(115)==0: noise+=rand.choice([-17,19])
            col=(*value(tone,noise),255)
            if tile==7:
                # A broad, soft reflection and a short highlight on clear glass.
                k=x+(y*3)//4
                a=38+max(0,6-min(y,31-y))*6
                col=(83,172,190,a)
                if 12<=k<=18 or 21<=k<=22: col=(192,239,237,60 if k<19 else 48)
                if k in (12,13) and y<10: col=(222,255,247,110)
                if y==0: col=(205,249,242,124)
            if tile==22:
                # The UVs run from the moving waterline to the floor.
                stops=[(0,(168,246,230)),(1,(83,218,210)),(3,(31,169,185)),
                       (11,(17,133,164)),(26,(13,87,129)),(31,(14,67,101))]
                for (p,a),(q,b) in zip(stops,stops[1:]):
                    if p<=y<=q:
                        col=(*value([u+(v-u)*(y-p)/(q-p) for u,v in zip(a,b)],noise*.6),255)
                        break
            atlas.putpixel((32*(tile%8)+x,32*(tile//8)+y),col)

# Steel, blued iron, copper, oak, walnut, enamel, glass and pressed sheets.
paint(1,'98acb2',4,3)
paint(2,'384858',5,2)
paint(3,'c96e40',5,3)
paint(4,'b7763f',4,9)
paint(5,'9e5b34',6,7)
paint(6,'26766e',5,3)
paint(7,'619ba3')
paint(8,'d77e4d',4,2)
paint(9,'a2b8c0',3,3)
# Brass, polished spindle, recess, edge stock, bearings, grip, glass and liquid.
paint(10,'e6a94e',4,2)
paint(11,'8ca3ae',3,2)
paint(12,'1c2733',3)
paint(13,'526574',4,1)
paint(14,'9a4f2d',5,2)
paint(15,'af7840',4,2)
paint(16,'b4c5c5',4,1)
paint(17,'51616a',4,1)
paint(18,'c77d3d',4,8)
paint(19,'30857a',4,2)
paint(20,'738996',4,2)
paint(21,'5c7481',4,2)
paint(22,'178baa',4)
paint(23,'5ed2c7',4)
# Canvas, dried ribbons, living fronds, edge stitch and warm ash.
paint(24,'344040',6,3)
paint(25,'74703b',6,8)
paint(26,'50883a',7,9)
paint(27,'9ab747',6,5)
paint(28,'283134',5,2)
paint(29,'cd8d4a',5,10)
paint(30,'f9ce63',4,3)
paint(31,'ad5733',6,5)
for x in range(32):
    for y in range(32):
        for tile in (24,25,26,27):
            p=(tile%8*32+x,tile//8*32+y)
            c=atlas.getpixel(p)
            fiber=((x+y//2)%4-1)*3 if tile==24 else (21 if x in (15,16) else 9-abs(x-16))
            atlas.putpixel(p,value(c[:3],fiber)+(255,))
# Heat-darkened copper, oil-blue flywheel, charred oak and linen wick.
paint(32,'c77345',7,4)
paint(33,'247d76',5,3)
paint(34,'8e502a',5,14)
paint(35,'ef9b49',6,3)
for n in range(4):
    for y in range(32):
        for x in range(32):
            p=(32*n+x,128+y)
            c=atlas.getpixel(p)
            rim=min(x,y,31-x,31-y)
            tone=0
            if n==0:
                tone=(-39,16,-10,2)[rim] if rim<4 else 0
                if (x*13+y*17+x*y)%81<2: tone-=24
                if y>24: tone-=3*(y-24)
            if n==1: tone=12 if (x-2*y)%23<2 else -5 if x%9==0 else 0
            if n==2: tone=-min(62,max(0,11-y)*7) + (7 if (x+y//13)%5<2 else -9)
            if n==3: tone=(-44,19,2,-11)[(y+x//6)%4]
            atlas.putpixel(p,value(c[:3],tone)+(255,))
# Recessed paint behind the raised bearings, slats and contact rings.
# The game tints only the hot shoe and the inside of the vents.
for tile,base in ((36,'255659'),(37,'2c6563'),(38,'373636'),(39,'cd5831')):
    paint(tile,base,5,2)
    for y in range(32):
        for x in range(32):
            p=(32*(tile%8)+x,128+y)
            c=atlas.getpixel(p)[:3]
            dx,dy=abs(x-15.5),abs(y-15.5)
            rim=min(x,y,31-x,31-y)
            if tile<=37:
                if rim==0: c=rgb('182632')
                elif rim==1: c=rgb('618080' if x+y<32 else '22353c')
                if y>=28: c=rgb(['1f464e','1b323b','263341','142331'][y-28])
                if y<=2: c=rgb(['152832','24605f','357977'][y])
                if tile==36:
                    if max(dx,dy,(dx+dy)*.69)<12.5: c=rgb('162530')
                elif 5<=x<=26 and 6<=y<=24:
                    c=rgb('12222b')
            if tile==38:
                ring=max(dx,dy,(dx+dy)*.72)
                if ring<14: c=rgb('874622')
                if ring<13.5: c=rgb('522724')
                if ring<10.5: c=rgb('311d1b')
                if ring<6: c=rgb('5a2a1b')
                if ring<4: c=rgb('a9421b')
                if ring<2.5: c=rgb('ffd76a')
                if dx>11 and dy>11: c=rgb('956c4b')
            if tile==39:
                if y<5 or y>25 or x%8==0: c=rgb('5e3730')
                elif y<12: c=rgb('ffb242')
                elif y<20: c=rgb('ff7129')
            atlas.putpixel(p,(*c,255))

# Riveted boiler sheet, crown plate and the pump's enamel casting. Keep
# the edge shadows inside the UV island, including on joined boilers.
for tile,base in ((40,'c86c3b'),(41,'b56138'),(42,'136577'),(43,'123544'),
                  (44,'2ad5da'),(45,'159ae9'),(46,'ff9725'),(47,'145568')):
    paint(tile,base,4,2)
    for y in range(32):
        for x in range(32):
            p=(32*(tile%8)+x,160+y)
            c=atlas.getpixel(p)[:3]
            rim=min(x,y,31-x,31-y)
            if tile in (40,41):
                # A wide rolled highlight, annealed edges and soot near the foot.
                tone=(0,8,17,25,17,10,3,1,-2,-6,-5,0,3,1,-5,-11)[x//2]
                tone+=(-54,21,-16,3,0)[min(4,rim)]-max(0,y-20)*3
                if (7*x+13*y+x*y)%107==3: tone-=24
                c=value(c,tone)
                if tile==40 and x in (3,28): c=value(c,-19)
            elif tile in (42,47):
                c=value(c,(-33,29,8,0)[min(3,rim)]+(14-y)//2)
            elif tile==43:
                radius=((x-15.5)**2+(y-15.5)**2)**.5
                c=value(c,14 if 12<radius<13 else -9 if radius>14 else 0)
            else:
                c=value(c,(-24,19,7,0)[min(3,rim)]+(14-y)//2)
            atlas.putpixel(p,(*c,255))

# Stamp a non-numeric steam symbol directly into the copper and a water
# drop on each blank pump panel. Both stay legible at inventory scale.
def stamp(tile,points,light,shadow):
    for dy,color in ((1,shadow),(0,light)):
        for x,y in points:
            atlas.putpixel((32*(tile%8)+x,160+y+dy),(*rgb(color),255))

steam=set()
for i in range(3):
    wave=(0,-1,-1,-1,0,1,1,1,0,0) if i==1 else (0,-1,-1,0,1,1,0)
    for y,dx in enumerate(wave):
        for w in range(1+(0<y<len(wave)-1)):
            steam.add((10+5*i+dx+w,18-len(wave)+y))
steam.update((x,19) for x in range(8,24))
steam.update((x,20) for x in range(10,22))
stamp(40,steam,'783321','f39d58')
drop={(x,y) for y in range(5,26) for x in range(8,24)
      if (abs(x-15.5)<=(y-4)*.62 if y<16 else (x-15.5)**2+(y-18)**2<56)}
stamp(47,drop,'4adfe8','062936')
stamp(47,{(11,17),(11,18),(11,19),(12,20),(12,21),(13,21)},'efffff','1ab7d9')
# Port arrows follow the local pipe axis (top is outward). They reverse
# with the collars, so color is never the only directional cue.
for tile in (45,46):
    for y in range(32):
        for x in range(32):
            row=y if tile==46 else 31-y
            dx=abs(x-15.5)
            if (3<=row<=18 and dx<=(row-2)*.67) or (18<row<=28 and dx<4):
                atlas.putpixel((32*(tile%8)+x,160+y),(255,253,226,255))
# Honed limestone, basalt and veined blue-grey masonry.
from math import sin
for tile,color in enumerate(("4a5060","737782","abb2b6","d6ceb0","838a90","9da1a0"),48):
    paint(tile,color,7)
    rand=Random(763+tile)
    for y in range(32):
        for x in range(32):
            at=(32*(tile%8)+x,192+y)
            fault=abs((x*.48+y+2.8*sin((x+y)*.31)+sin(y*.87)+tile*3)%18-9)
            delta=rand.uniform(-6,6)+7*sin(x*.29+y*.44)
            if fault<.62:delta-=rand.randrange(6,20)
            if x%4==2 and y%5==1:delta+=10
            atlas.putpixel(at,(*value(atlas.getpixel(at)[:3],delta),255))
atlas.save(Path(__file__).resolve().parents[1]/'assets/forge/enamel.png')
