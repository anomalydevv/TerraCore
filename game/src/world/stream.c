#include "world/stream.h"
#include <math.h>
#include <string.h>

// Prepare the incoming strip and static light field over several frames.
// No game state is published until the player crosses the chunk boundary.
typedef struct StreamPlan {
    Terrain next;
    LightField light;
    unsigned char roof[SIDE*SIDE];
    int dx,dz,chunk,column,tail;
    bool valid,ready;
    Texture spare;
    int uploaded;
} StreamPlan;

void FreePlan(StreamPlan *p)
{
    if(!p) return;
    if(p->spare.id) UnloadTexture(p->spare);
    MemFree(p->light.pixels);
    MemFree(p->light.queue);
    MemFree(p);
}

static bool Matches(const StreamPlan *p,const Terrain *t,int dx,int dz)
{
    return p && p->valid && dx==p->dx && dz==p->dz &&
        p->next.seed==t->seed && p->next.revision==t->revision &&
        p->next.ox==t->ox+dx*CHUNK && p->next.oz==t->oz+dz*CHUNK;
}

void PreparePlan(Landscape *s,const Terrain *t,float x,float z)
{
    if(fmaxf(fabsf(x),fabsf(z))<=2.15f) return;
    int dx=fabsf(x)>=fabsf(z)-.08f?(x>0?1:-1):0;
    int dz=fabsf(z)>=fabsf(x)-.08f?(z>0?1:-1):0;
    StreamPlan *p=s->plan;
    if(!p){
        p=MemAlloc(sizeof *p);
        if(!p) return;
        memset(p,0,sizeof *p);
        p->light.pixels=MemAlloc(sizeof(Color)*LIGHT_CELLS);
        p->light.queue=MemAlloc(sizeof(int)*LIGHT_CELLS);
        if(!p->light.pixels || !p->light.queue){ FreePlan(p); return; }
        s->plan=p;
    }
    Terrain *n=&p->next;
    if(!Matches(p,t,dx,dz)){
        p->valid=true; p->ready=false; p->uploaded=0;
        p->dx=dx; p->dz=dz; p->chunk=p->column=p->tail=0;
        n->blocks=t->blocks; n->seed=t->seed; n->legacy=t->legacy; n->watersheds=t->watersheds; n->rareFalls=t->rareFalls;
        n->ox=t->ox+dx*CHUNK; n->oz=t->oz+dz*CHUNK; n->revision=t->revision;
        memset(n->flowing,0,sizeof n->flowing);
        for(int i=0;i<SIDE;i++){
            int a=i+dx*CHUNK;
            if((unsigned)a<SIDE)
                memcpy(n->cells[i][dz<0?CHUNK:0],t->cells[a][dz>0?CHUNK:0],(SIDE-(dz?CHUNK:0))*HEIGHT);
        }
        return;
    }
    if(p->ready){
        // Stage the new light texture without writing to the texture in use.
        int rows=LIGHT_CELLS/LIGHT_WIDTH;
        if(p->uploaded>=rows) return;
        if(!p->spare.id){
            Image image={NULL,LIGHT_WIDTH,rows,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
            image.data=MemAlloc(LIGHT_CELLS*sizeof(Color));
            if(!image.data) return;
            p->spare=LoadTextureFromImage(image);
            UnloadImage(image);
            if(!p->spare.id) return;
        }
        Rectangle area={0,p->uploaded,LIGHT_WIDTH,rows/6};
        UpdateTextureRec(p->spare,area,p->light.pixels+p->uploaded*LIGHT_WIDTH);
        p->uploaded+=rows/6;
        return;
    }
    if(p->chunk<COUNT*COUNT){
        // Borrow the edit lists for this call only.
        memcpy(n->changes,t->changes,sizeof n->changes);
        int budget=dx && dz?6:4;
        while(p->chunk<COUNT*COUNT && budget){
            int i=p->chunk++,a=i/COUNT,b=i%COUNT;
            if((unsigned)(a+dx)<COUNT && (unsigned)(b+dz)<COUNT) continue;
            GenerateChunk(n,a*CHUNK,b*CHUNK);
            budget--;
        }
        memset(n->changes,0,sizeof n->changes);
        return;
    }
    if(p->column<SIDE){
        int end=p->column+SIDE/4;
        // Placed basins carry their lava level in the sparse edit lists.
        memcpy(n->changes,t->changes,sizeof n->changes);
        BakeColumns(&p->light,n,p->column,end,p->roof,&p->tail);
        memset(n->changes,0,sizeof n->changes);
        p->column=end;
        return;
    }
    SpreadLight(&p->light,p->roof,p->tail);
    p->ready=true;
}

const Terrain *ConsumePlan(Landscape *s,const Terrain *t,int dx,int dz)
{
    StreamPlan *p=s->plan;
    if(!Matches(p,t,dx,dz) || !p->ready) return NULL;
    p->valid=false;
    Color *old=s->light.pixels;
    s->light.pixels=p->light.pixels;
    p->light.pixels=old;
    s->light.active=s->light.sourceCount=0;
    if(p->uploaded==LIGHT_CELLS/LIGHT_WIDTH){
        Texture oldTexture=s->material.maps[MATERIAL_MAP_BRDF].texture;
        SetMaterialTexture(&s->material,MATERIAL_MAP_BRDF,p->spare);
        SetMaterialTexture(&s->waterMaterial,MATERIAL_MAP_ALBEDO,p->spare);
        p->spare=oldTexture;
        s->light.upload=false;
    }else s->light.upload=true;
    return &p->next;
}
