#include "world/voxel.h"
#include <math.h>
#include <string.h>

// Packed in terrain order (y fastest). R = skylight, G = local light,
// B = obstruction, A = queue flag during baking, then transient light.
static int Neighbors(int i,int result[6])
{
    int x=i/(SIDE*HEIGHT),z=i/HEIGHT%SIDE,y=i%HEIGHT,n=0;
    if(x+1<SIDE) result[n++]=i+SIDE*HEIGHT;
    if(x>0) result[n++]=i-SIDE*HEIGHT;
    if(z+1<SIDE) result[n++]=i+HEIGHT;
    if(z>0) result[n++]=i-HEIGHT;
    if(y+1<HEIGHT) result[n++]=i+1;
    if(y>0) result[n++]=i-1;
    return n;
}

static void Queue(LightField *l,int i,int *tail)
{
    if(l->pixels[i].a) return;
    l->pixels[i].a=1;
    l->queue[(*tail)++ % LIGHT_CELLS]=i;
}

void BakeColumns(LightField *l,const Terrain *t,int start,int end,unsigned char *roof,int *tail)
{
    Color lookup[256];
    for(int i=0;i<256;i++){
        const BlockDef *b=&t->blocks.byId[i];
        // Full masonry seals a room. Open joinery and columns filter light
        // proportionally. Values below 128 stay traversable in the shader.
        int r=b->role;
        int shade=i && !HasParts(r) && !Flower(r)?255:0;
        if(r==ASHLAR || r==JOINERY5 || r==FURNACE || r==BOILER) shade=255;
        else if(r==STONE_STAIRS || r==PLINTH || r==ROSETTE || r==JOINERY4) shade=90;
        else if((r>=PILLAR0 && r<=PILLAR9) || r==BUILDER || r==CHEST) shade=53;
        else if(r==BALUSTRADE || (r>=JOINERY0 && r<=JOINERY9) || IsTable(r)) shade=28;
        lookup[i]=(Color){0,b->emission*17,shade,0};
    }
    for(int x=start;x<end;x++) for(int z=0;z<SIDE;z++){
        int base=(x*SIDE+z)*HEIGHT;
        int sky=255;
        roof[x*SIDE+z]=0;
        for(int y=HEIGHT-1;y>=0;y--){
            int id=t->cells[x][z][y];
            Color cell=lookup[id];
            if(id==t->blocks.id[BULB] && id){
                const Change *lamp=CellEdit(t,x,y,z);
                if(lamp && lamp->powered) cell.g=255;
            }
            if(id==t->blocks.id[BASIN]){
                const Change *bowl=CellEdit(t,x,y,z);
                if(bowl && bowl->state==2) cell.g=221;
            }
            if(cell.b && sky){
                if(!roof[x*SIDE+z]) roof[x*SIDE+z]=y+1;
                sky=sky>cell.b?sky-cell.b:0;
            }
            cell.r=sky;
            l->pixels[base+y]=cell;
            if(cell.g) Queue(l,base+y,tail);
        }
    }
}

void SpreadLight(LightField *l,const unsigned char *heights,int tail)
{
    const unsigned char (*roof)[SIDE]=(const unsigned char (*)[SIDE])heights;
    int head=0;
    // Only exposed column edges can spread daylight into covered spaces.
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++){
        int top=roof[x][z];
        if(x && roof[x-1][z]>top) top=roof[x-1][z];
        if(z && roof[x][z-1]>top) top=roof[x][z-1];
        if(x+1<SIDE && roof[x+1][z]>top) top=roof[x+1][z];
        if(z+1<SIDE && roof[x][z+1]>top) top=roof[x][z+1];
        for(int y=roof[x][z];y<top;y++) Queue(l,(x*SIDE+z)*HEIGHT+y,&tail);
    }
    while(head<tail){
        int i=l->queue[head++ % LIGHT_CELLS];
        Color *p=l->pixels+i;
        p->a=0;
        int neighbors[6];
        int count=Neighbors(i,neighbors);
        for(int d=0;d<count;d++){
            int j=neighbors[d];
            Color *q=l->pixels+j;
            int sky=p->r-24-q->b,torch=p->g-17-q->b;
            if(q->b>=128 || (q->r>=sky && q->g>=torch)) continue;
            if(q->r<sky) q->r=sky;
            if(q->g<torch) q->g=torch;
            Queue(l,j,&tail);
        }
    }
    l->dirty=false;
    l->active=l->sourceCount=0;
}

void BakeLight(LightField *l,const Terrain *t)
{
    unsigned char roof[SIDE*SIDE];
    int tail=0;
    BakeColumns(l,t,0,SIDE,roof,&tail);
    SpreadLight(l,roof,tail);
}

// All mobile emitters start at the same level. A breadth-first traversal
// visits each lit cell once. Keep that list for clearing just the old footprint.
bool UpdateLocalLight(LightField *l,const int *sources,int count,int *first,int *last)
{
    if(count<0 || count>(int)(sizeof l->sources/sizeof l->sources[0])) return false;
    if(count==l->sourceCount && !memcmp(sources,l->sources,count*sizeof(int))) return false;
    *first=LIGHT_CELLS;
    *last=-1;
    for(int k=0;k<l->active;k++){
        int i=l->queue[k];
        l->pixels[i].a=0;
        if(i<*first) *first=i;
        if(i>*last) *last=i;
    }
    l->sourceCount=count;
    memcpy(l->sources,sources,count*sizeof(int));
    l->active=0;
    for(int k=0;k<count;k++){
        int i=sources[k];
        if((unsigned)i>=LIGHT_CELLS || l->pixels[i].b || l->pixels[i].a) continue;
        l->pixels[i].a=255;
        l->queue[l->active++]=i;
    }
    for(int k=0;k<l->active;k++){
        int i=l->queue[k];
        if(i<*first) *first=i;
        if(i>*last) *last=i;
        int level=l->pixels[i].a-19;
        if(level<=0) continue;
        int neighbors[6];
        int count=Neighbors(i,neighbors);
        for(int d=0;d<count;d++){
            int j=neighbors[d];
            Color *q=l->pixels+j;
            if(q->b>=level || q->a) continue;
            q->a=level-q->b;
            l->queue[l->active++]=j;
        }
    }
    return *last>=*first;
}

// Interpolate the eight nearby voxel centers, excluding solid corners.
Vector2 SampleLight(const LightField *l,Vector3 p)
{
    float x=p.x/BLOCK-.5f,y=p.y/BLOCK-.5f,z=p.z/BLOCK-.5f;
    int a=floorf(x),b=floorf(y),c=floorf(z);
    float sum=0,sky=0,warm=0;
    for(int i=a;i<=a+1;i++) for(int j=b;j<=b+1;j++) for(int k=c;k<=c+1;k++){
        if((unsigned)i>=SIDE || (unsigned)k>=SIDE || j<0) continue;
        Color v=j>=HEIGHT?(Color){255,0,0,0}:l->pixels[(i*SIDE+k)*HEIGHT+j];
        if(v.b>=128) continue;
        float weight=(1-fabsf(x-i))*(1-fabsf(y-j))*(1-fabsf(z-k));
        sky+=weight*v.r;
        warm+=weight*fmaxf(v.g,v.a);
        sum+=weight;
    }
    if(sum<=0) return (Vector2){0};
    return (Vector2){sky/(255*sum),warm/(255*sum)};
}

Vector3 ObjectTint(const LightField *l,Vector3 p)
{
    Vector2 light=SampleLight(l,p);
    float sky=light.x,heat=light.y*light.y*l->flicker;
    float daylight=sky*l->day;
    float night=sky*(1-l->day);
    return (Vector3){
        fminf(1, .075f+.925f*daylight+.23f*night+1.28f*heat),
        fminf(1, .085f+.915f*daylight+.29f*night+.83f*heat),
        fminf(1, .12f+.88f*daylight+.44f*night+.47f*heat)
    };
}

void SyncLighting(Landscape *scene,const int *sources,int n)
{
    LightField *field=&scene->light;
    const Terrain *t=scene->terrain;
    bool rebuild=field->dirty;
    if(rebuild) BakeLight(field,t);
    int first,last;
    bool changed=UpdateLocalLight(field,sources,n,&first,&last);
    Texture tex=scene->material.maps[MATERIAL_MAP_BRDF].texture;
    if(rebuild || field->upload){ UpdateTexture(tex,field->pixels); field->upload=false; }
    else if(changed){
        int row=first/LIGHT_WIDTH;
        Rectangle area={0,row,LIGHT_WIDTH,last/LIGHT_WIDTH-row+1};
        UpdateTextureRec(tex,area,field->pixels+row*LIGHT_WIDTH);
    }
}
