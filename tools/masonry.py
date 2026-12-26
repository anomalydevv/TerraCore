"""Build seamless material tiles and their tangent-space normals, 256 px."""
import numpy as np
from PIL import Image
from pathlib import Path
out=Path(__file__).resolve().parents[1]/'assets/textures'
rng=np.random.default_rng(6354)
n=256
y,x=np.mgrid[0:n,0:n]+.5
def field(w,h):
    # Smooth periodic value noise at several scales.
    v=rng.normal(size=(h,w))
    a,b=x*w/n,y*h/n
    i,j=a.astype(int),b.astype(int)
    u,t=a-i,b-j
    u,t=u*u*(3-2*u),t*t*(3-2*t)
    return ((1-u)*v[j,i]+u*v[j,(i+1)%w])*(1-t)+((1-u)*v[(j+1)%h,i]+u*v[(j+1)%h,(i+1)%w])*t
def rgb(v):
    return np.asarray(v)[...,None]
def finish(name,base,height,scale):
    dx,dy=[(np.roll(height,1,d)-np.roll(height,-1,d))*scale for d in (1,0)]
    normal=np.stack([dx,dy,np.ones_like(dx)],axis=-1)
    normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
    for suffix,pixels in [('',base),('_normal',127.5+normal*127.5)]:
        Image.fromarray(np.clip(pixels,0,255).astype('uint8')).save(out/(name+suffix+'.png'))
dust=field(128,128)
weather=field(20,20)
row=np.floor(y/64).astype(int)
u=(x+64*(row%2)+.7*field(12,22))%128
v=(y+.68*field(18,22))%64
id_=2*row+((x+64*(row%2))//128).astype(int)%2
a,b=np.abs(u-64)-58,np.abs(v-32)-26
sdf=np.hypot(np.maximum(a,0),np.maximum(b,0))+np.minimum(np.maximum(a,b),0)
raised=np.clip((3.7-sdf+.45*dust)/5.5,0,1)
pits=np.maximum(0,field(64,64)-1.4)
texture=weather*5+field(6,6)*3+4*dust-14*pits+field(128,32)*3
tints=np.array([[143,146,148],[124,129,132],[155,155,152],[134,136,138],
                [141,144,149],[149,151,151],[125,126,125],[138,140,144]])
base=tints[id_]+rgb(texture+12*np.exp(-((sdf+.6)/2)**2))
mortar=np.array([85,88,91])+rgb(5*dust-23*(raised>.04))
color=mortar+rgb(np.minimum(1,raised*2))*(base-mortar)
finish('bricks',color,raised+.007*texture,1.45)
# Four sawn pine boards with elliptical knots and chamfered seams.
v=(y+.39*field(5,12))%64
bend=field(5,8)*1.1+field(6,25)*.48
knots=np.zeros_like(v)
for cx,cy in [(44,28),(204,104),(98,218)]:
    a,b=(x-cx+128)%256-128,(y-cy+128)%256-128
    r=np.hypot(.43*a,b)
    bend+=np.sign(b)*6*np.exp(-r*r/185)
    knots+=(20*np.cos(r*1.5)-21)*np.exp(-r*r/67)-42*np.exp(-r*r/16)
grain=np.sin((y+bend)*np.pi/4+field(3,22))*.6+field(6,85)
fibre=grain*6+field(3,18)*6+field(24,120)*3+knots
edge=np.minimum(v,64-v)
bevel=np.clip((edge-1.1)/3.5,0,1)
tone=np.array([182,113,60])+rgb(fibre+np.array([8,-3,4,-10])[row]+1.6*dust)
color=tone*rgb(.44+.56*np.clip(edge-1,0,1))+rgb(12*np.exp(-((v-3.3)/1.4)**2))
finish('plank',color,bevel+.0045*fibre,1.25)
