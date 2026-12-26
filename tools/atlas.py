"""Rebuild the game's atlas inputs from seeded scalar fields, without source images."""
from pathlib import Path
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]/'assets'/'textures'
N=256
rng=np.random.default_rng(6219)
# Duplicate a 16 texel border for the shader's wrap-safe mip sampling.
y,x=np.mgrid[:N,:N]/N
sin=np.sin
def field(n,m=None):
    a=rng.normal(size=(m or n,n))
    u,v=x*n,y*(m or n)
    i,j=u.astype(int),v.astype(int)
    u-=i;v-=j
    u=u*u*(3-2*u);v=v*v*(3-2*v)
    def row(k):
        return a[k%len(a),i]*(1-u)+a[k%len(a),(i+1)%n]*u
    return row(j)*(1-v)+row(j+1)*v
def rgb(c,h):
    return np.array(c)+h[...,None]
def seamless(tile):
    # Evaluate a periodic domain over the central 224 pixels and wrap its gutter.
    idx=np.floor((np.arange(N)-16)%224*N/224).astype(int)
    return tile[idx[:,None],idx[None,:]]
def save(name,a):
    Image.fromarray(np.uint8(np.clip(a,0,255))).save(root/(name+'.png'))
def atlas(a,b,c,d):
    return np.vstack((np.hstack((seamless(a),seamless(b))),np.hstack((seamless(c),seamless(d)))))
def normals(h):
    v,u=np.gradient(h)
    q=np.stack((-u,-v,np.ones_like(u)),axis=-1)
    return 128+127*q/np.linalg.norm(q,axis=-1,keepdims=True)
dust=field(N)
noise=field(6)*.55+field(15)*.32+field(40)*.2+field(98)*.15
grass=field(80,34)*15+noise*25+dust*7
dirt=field(32)*10+noise*17+dust*9
warp=y+.034*field(4)+.009*field(12)
split=np.maximum(0,1-abs(sin(8*np.pi*warp+2*field(4)))*7)
stone=14*noise+field(23)*6+field(65)*5+6*dust-24*split+4*sin(warp*32*np.pi)
copper=noise*20+8*dust
save('albedo',atlas(rgb([89,137,51],grass),rgb([125,85,56],dirt),rgb([105,108,111],stone),rgb([172,84,46],copper)))
save('normal',atlas(*[normals(h*.032) for h in [grass,dirt,stone,copper]]))
save('metallic',atlas(0*x,0*x,0*x,x*0+175))
grain=field(64,5)*13+field(16,3)*16+6*dust
bark=rgb([105,65,38],grain-26*(grain<-19))
pine=rgb([41,96,45],noise*31+field(60,16)*16+dust*9)
pine[noise<-.75]=0
save('forest',np.hstack((bark,pine)))
r=np.hypot(x-.49,y-.51)+.006*noise
save('rings',np.where((r>.448)[...,None],bark,rgb([188,137,76],8*noise+4*dust+13*sin(215*r)-23*(sin(215*r)>.87))))
board=rgb([171,109,57],grain.T*.68-44*((y*5%1)<.042)-21*((y*5%1)>.95))
bench=board.copy()
bench[(abs(x-.5)>.378)|(abs(y-.5)>.378)]=bark[(abs(x-.5)>.378)|(abs(y-.5)>.378)]
bench[(abs(x-.5)% .188<.009)|(abs(y-.5)%.188<.009)]*=.79
save('worktop',np.hstack((board,bench)))
# Slag brick cladding and a single arched iron fire door.
u=(x*3+.5*(np.floor(y*5)%2))%1
v=y*5%1
dist=np.minimum(np.minimum(u,1-u),np.minimum(v,1-v))
brick=rgb([95,85,76],stone*.66+11*field(3,5)-40*(dist<.058)+14*((dist>=.058)&(dist<.096)))
door=brick.copy()
arch=np.maximum(np.hypot(x-.5,np.minimum(y-.53,0)),y-.49)
door[arch<.335]=rgb([54,57,61],stone*.6)[arch<.335]
door[arch<.27]=rgb([21,19,18],dust*3)[arch<.27]
# Ore and sediment slots are populated at startup by MineralAtlas.
a=np.zeros((3*N,3*N,3))
a[2*N:,:N]=door
a[2*N:,N:2*N]=brick
save('minerals',a)
