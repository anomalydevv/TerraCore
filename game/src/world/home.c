#include "world/home.h"
#include <math.h>
#include <stdlib.h>

static bool Soil(int role)
{
    return role==GRASS || role==JUNGLE || role==STONE || role==DIRT ||
           role==SNOW || role==GRAVEL || role==SAND;
}

static int Site(const Terrain *t,int x,int z,int ground[13][13])
{
    int lo=HEIGHT,hi=0;
    if(x<7 || z<7 || x>=SIDE-7 || z>=SIDE-7) return -1;
    for(int i=-6;i<=6;i++) for(int j=-6;j<=6;j++){
        int y=HEIGHT-1;
        for(;y>1;y--){
            int role=t->blocks.byId[BlockAt(t,x+i,y,z+j)].role;
            if(WaterAt(t,x+i,y,z+j) || LavaAt(t,x+i,y,z+j)) return -1;
            if(Soil(role)) break;
            if(role && !Flower(role) && role!=FERN) return -1;
        }
        if(y<SEA_LEVEL-1 || y>HEIGHT-15) return -1;
        if(y<lo) lo=y;
        if(y>hi) hi=y;
        if(hi-lo>3) return -1;
        ground[i+6][j+6]=y;
    }
    for(int i=-6;i<=6;i++) for(int j=-6;j<=6;j++)
        for(int y=ground[i+6][j+6];y<=hi+13;y++)
            if(Changed(t,x+i,y,z+j)) return -1;
    return hi+1;
}

// A mirrored timber frame, inset windows, deep gable and two porch bays.
static int Piece(int x,int y,int z)
{
    int a=abs(x);
    if(y==0) return a<=5 && z>=-4 && z<=5?(a==5 || z==-4 || z==5?MASONRY:PLANK):AIR;
    if(y==11-a && z>=-5 && z<=5) return a==6 || z==-5 || z==5?WOOD:PLANK;
    if(y==10-a && (z==-5 || z==5)) return WOOD;
    if(a>5 || z< -4 || z>5 || y>10-a) return AIR;
    if(z==5 && (a==5 || a==2) && y<=5) return WOOD;
    if(z==5 && y==5) return WOOD;
    if(z==5 && a>=3 && y==1) return BALUSTRADE;
    if(z==5 && a==3 && y==2) return TORCH;
    if(z==4 && !a && y<=2) return y==1?DOOR:DOOR_TOP;
    if(z==4 || z==-4){
        if(a==5 || a==2 || y==5 || y==10-a) return WOOD;
        if((a==3 || a==4) && (y==2 || y==3)) return GLASS;
        if(a<=1 && (y==6 || y==7)) return GLASS;
        return y==1?MASONRY:PLANK;
    }
    if(a==5){
        if(!z || y==5) return WOOD;
        if(y==2 || y==3) return GLASS;
        return y==1?MASONRY:PLANK;
    }
    if(y==1 && a==4 && z==-3) return CHEST;
    if(y==1 && a==3 && z==-3) return TORCH;
    if(y==5 && !a) return WOOD;
    return AIR;
}

bool BuildHome(RelayGame *g,BlockPos *door)
{
    Terrain *t=&g->terrain;
    int px=floorf(g->player.position.x/BLOCK),pz=floorf(g->player.position.z/BLOCK);
    int ground[13][13],x=0,z=0,h=-1;
    // Prefer the sight line. Reject water, steep slopes and all saved builds.
    for(int radius=11;radius<=74 && h<0;radius+=3) for(int k=0;k<40;k++){
        float angle=g->player.yaw+(k%2?-1:1)*((k+1)/2)*.15707963f;
        x=px+lroundf(radius*sinf(angle));z=pz-lroundf(radius*cosf(angle));
        h=Site(t,x,z,ground);
        if(h>=0) break;
    }
    if(h<0) return false;
    int side=pz>=z?1:-1;
    *door=(BlockPos){x,h+1,z+4*side};
    for(int i=-6;i<=6;i++) for(int j=-6;j<=6;j++){
        int u=x+i,w=z+j*side;
        for(int y=ground[i+6][j*side+6]+1;y<=h+11;y++){
            int r=y<h?(abs(i)<=5 && j>=-4 && j<=5?MASONRY:j==6 && abs(i)<=2?MASONRY:AIR):Piece(i,y-h,j);
            if(!r) continue;
            if(BlockAt(t,u,y,w) && !EditBlock(&g->landscape,t,u,y,w,0)) return false;
            int id=IsDoor(r)?OrientedId(&t->blocks,r,side==1?0:2):t->blocks.id[r];
            if(!EditBlock(&g->landscape,t,u,y,w,id)) return false;
        }
    }
    if(g->landscape.material.shader.id) FlushEdits(&g->landscape,t);
    return true;
}
