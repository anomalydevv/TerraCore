#include "game_state.h"
#include "workshop/steam.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>

static Vector3 Midpoint(BlockPos p)
{
    return (Vector3){(p.x+.5f)*BLOCK,(p.y+.5f)*BLOCK,(p.z+.5f)*BLOCK};
}

// A base has a single inlet. Prefer the bottom flange, then the side ports.
// A single engine must never count as an outlet on two separate vessels.
static int Inlet(const Machines *m,BlockPos p)
{
    static const BlockPos port[]={{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
    for(int i=0;i<5;i++){
        const Machine *a=MachineAt(m,(BlockPos){p.x+port[i].x,p.y+port[i].y,p.z+port[i].z});
        if(a && a->role==BOILER) return a->group;
    }
    return -1;
}

typedef struct {
    float sum,peak;
    int count;
} Plates;

static float HeatBelow(const RelayGame *g,BlockPos p,Plates *plates)
{
    const Terrain *t=&g->terrain;
    int x=p.x,y=p.y-1,z=p.z;
    int role=t->blocks.byId[BlockAt(t,x,y,z)].role;
    if(role==BOILER) return 0;
    if(role==HEATER){
        const Machine *heater=MachineAt(&g->machines,(BlockPos){x,y,z});
        if(heater && !heater->stalled && heater->rpm!=0){
            float power=HeaterOutput(heater->rpm);
            plates->sum+=power;
            plates->peak=fmaxf(plates->peak,power);
            plates->count++;
        }
        return 0;
    }
    int lava=LavaAt(t,x,y,z);
    if(lava) return .55f+.45f*lava/9.f;
    if(role==TORCH) return .25f;
    if(role==FURNACE){
        for(const Kiln *k=g->items.kilns;k;k=k->next)
            if(k->x==x+t->ox && k->y==y && k->z==z+t->oz && k->heat>0)
                return .45f+.045f*k->heat;
    }
    if(WaterAt(t,x,y,z)) return 0;
    const FireSystem *fire=&g->mining.fire;
    for(int i=0;i<FIRE_LIMIT;i++){
        const Fire *f=fire->slots+i;
        if(f->stage==FLAME && f->x+f->normal.x==x+t->ox && f->y+f->normal.y==y &&
           f->z+f->normal.z==z+t->oz) return .65f;
    }
    return 0;
}

static void Rupture(RelayGame *g,int group)
{
    Machines *m=&g->machines;
    Terrain *t=&g->terrain;
    SteamSystem *steam=&g->steam;
    float closest=1e10f;
    Vector3 center={0};
    int count=0;
    // Limit damage to the vessel. Never erase a nearby container or its contents.
    for(int i=group;i>=0;i=m->parts[i].outlet){
        Machine *a=m->parts+i;
        Vector3 p=Midpoint(a->pos);
        float dist=Vector3DistanceSqr(p,g->player.position);
        if(!EditBlock(&g->landscape,t,a->pos.x,a->pos.y,a->pos.z,AIR)) continue;
        if(dist<closest){ closest=dist; center=p; }
        a->role=AIR;
        count++;
    }
    if(!count) return;
    Vector3 world=Vector3Add(center,(Vector3){t->ox*BLOCK,0,t->oz*BLOCK});
    steam->blasts[steam->cursor++%STEAM_BURSTS]=(SteamBlast){world,0,fminf(2,sqrtf(count))};
    float shock=Clamp(1-sqrtf(closest)/(2.5f+.3f*fminf(count,5)),0,1);
    if(!g->player.creative) g->player.health=fmaxf(0,g->player.health-.58f*shock);
    steam->flash=fmaxf(steam->flash,shock);
    Emit(&g->life.audio,&g->player,EXPLOSION,center,.76f,1.26f);
    for(int j=0;j<g->items.used;j++)
        if(Vector3DistanceSqr(g->items.drops[j].pos,center)<16) g->items.drops[j].sleeping=false;
}

// All cells store the same intensive properties, but water is distributed by
// height. Mixing uses local mass, so a split never duplicates water or heat.
static void Boil(RelayGame *g,int group,float dt)
{
    Machines *m=&g->machines;
    Machine *root=m->parts+group;
    Plates plates={0};
    float heat=0,energy=0,mass=0,pressure=0;
    int cells=0;
    for(int j=group;j>=0;j=m->parts[j].outlet){
        Machine *a=m->parts+j;
        // An engine may be in the next unloaded chunk. A partial vessel
        // must not build pressure or rupture before all outlets are known.
        if(!a->pos.x || !a->pos.z || a->pos.x==SIDE-1 || a->pos.z==SIDE-1){
            root->drive=root->torque=0;
            return;
        }
        float weight=.2f+a->edit->state*.001f;
        energy+=weight*fmaxf(20,a->edit->temperature);
        mass+=weight;
        pressure+=a->edit->pressure;
        heat+=HeatBelow(g,a->pos,&plates);
        cells++;
    }
    float temp=energy/mass;
    float fill=Clamp(root->total/root->limit,0,1);
    pressure/=cells;
    bool wet=root->total>.001f;
    // Count each powered contact once, regardless of its position in the
    // vessel traversal. Slower or stopped neighbours cannot reduce output.
    float extra=fmaxf(0,plates.sum-plates.peak);
    float plate=plates.peak+HEATER_CONTACT*extra;
    float steamLimit=plates.peak+fminf(HEATER_ASSIST*extra,HEATER_MAX_ASSIST*plates.peak);
    bool frictionOnly=heat==0 && plate>0;
    float loss=HEATER_WALL_LOSS*(cells-1);
    bool preheat=frictionOnly && plate<=loss;
    float net=plate-loss*Clamp((temp-20)/80,0,1);
    if(heat>0) net=fmaxf(0,net);
    float change=wet && (heat>0 || plate>0)?14*(heat+net)/mass:-4.f;
    temp=Clamp(temp+dt*change,20,100);
    heat+=Clamp(net,0,steamLimit);
    float rate=!preheat && temp>=99.99f && wet ? heat*(.3f+.7f*sqrtf(fill)) : 0;
    float used=fminf(root->total,dt*rate*9);
    if(used>0) DistributeWater(m,group,fmaxf(0,root->total-used));
    if(root->total<=.001f){ wet=false; rate=0; }
    if(root->vents){
        float target=fminf(5.8f,rate*3.2f/root->vents);
        pressure+=Clamp(target-pressure,-4*dt,2.4f*dt);
    }else pressure=fmaxf(0,pressure+dt*(rate>0?.70f*rate/cells:-.46f));
    if(pressure>=BURST_BAR){ Rupture(g,group); return; }
    root->drive=root->vents && wet && pressure>.01f ? roundf(36*pressure) : 0;
    root->torque=root->drive>0?roundf(pressure*(192+96*sqrtf(cells*fill))/8)*8:0;
    // Friction alone cannot sustain its own drive, even with a full tank.
    if(frictionOnly) root->torque=fminf(root->torque,root->drive*(HEATER_LOAD-1));
    for(int j=group;j>=0;j=m->parts[j].outlet){
        Machine *a=m->parts+j;
        a->edit->temperature=temp;
        a->edit->pressure=pressure;
        a->vents=root->vents;
        a->activeHeaters=plates.count;
        a->flowing=rate>0;
        a->intake=preheat?-1:heat>0?(int)ceilf(heat*100):0;
        if(!a->vents && pressure>=5 && Vector3DistanceSqr(Midpoint(a->pos),g->player.position)<100)
            g->steam.warning=fmaxf(g->steam.warning,pressure);
    }
}

void StepSteam(RelayGame *g,float dt)
{
    SteamSystem *s=&g->steam;
    Machines *m=&g->machines;
    for(int i=0;i<STEAM_BURSTS;i++) if(s->blasts[i].size){
        s->blasts[i].age+=dt;
        if(s->blasts[i].age>2.6f) s->blasts[i].size=0;
    }
    s->flash=fmaxf(0,s->flash-3*dt);
    if(!m->count){ s->warning=0; return; }
    m->thermalTick+=dt;
    if(m->thermalTick<.05f && s->revision==m->revision && s->ox==m->ox && s->oz==m->oz) return;
    s->revision=m->revision; s->ox=m->ox; s->oz=m->oz;
    dt=m->thermalTick;
    m->thermalTick=0;
    s->warning=0;
    for(int i=0;i<m->count;i++) m->parts[i].vents=0;
    for(int i=0;i<m->count;i++){
        Machine *h=m->parts+i;
        if(h->role!=STEAM_HEAD) continue;
        BlockPos foot={h->pos.x,h->pos.y-1,h->pos.z};
        const Machine *base=MachineAt(m,foot);
        h->group=base && base->role==STEAM_ENGINE && base->axis==h->axis?Inlet(m,foot):-1;
        if(h->group>=0) m->parts[h->group].vents++;
    }
    for(int i=0;i<m->count;i++)
        if(m->parts[i].role==BOILER && m->parts[i].group==i) Boil(g,i,dt);
    for(int i=0;i<m->count;i++){
        Machine *h=m->parts+i;
        if(h->role!=STEAM_HEAD) continue;
        const Machine *root=h->group>=0?m->parts+h->group:NULL;
        float rpm=root?root->drive:0,torque=root?root->torque:0;
        if(h->drive!=rpm || h->torque!=torque) m->speedChanged=true;
        h->drive=rpm;
        h->torque=torque;
    }
    if(m->speedChanged) SolveDrives(m,&g->terrain,m->driver);
}

static float Scatter(unsigned seed)
{
    unsigned h=(seed^0x87315a3u)*2654435761u;
    h=(h^(h>>13))*2246822519u;
    return (h>>8)/16777216.f;
}

void DrawSteam(const RelayGame *g,Camera3D cam)
{
    const Machines *m=&g->machines;
    Texture2D mist=g->mining.fire.sprite;
    float time=fmod(GetTime(),2048);
    if(!m->count && !g->steam.cursor) return;
    // Shards travel ahead of the condensation front. Write depth before vapor.
    for(int i=0;i<STEAM_BURSTS;i++){
        const SteamBlast *b=g->steam.blasts+i;
        if(!b->size || b->age>=1.2f) continue;
        Vector3 p=Vector3Subtract(b->world,(Vector3){g->terrain.ox*BLOCK,0,g->terrain.oz*BLOCK});
        if(Vector3DistanceSqr(cam.position,p)>1600) continue;
        float age=b->age;
        for(int j=0;j<31;j++){
            float angle=j*2.4f,r=age*(1.6f+Scatter(j+13)*4.6f);
            Vector3 d={cosf(angle)*r,age*(1+5*Scatter(j+31)-5*age),sinf(angle)*r};
            if(d.y<-.45f) continue;
            Vector3 v=Vector3Add(p,d);
            if(BlockAt(&g->terrain,v.x/BLOCK,v.y/BLOCK,v.z/BLOCK)) continue;
            float size=(.022f+.082f*Scatter(j+14))*(1-.56f*age);
            rlPushMatrix();
            rlTranslatef(v.x,v.y,v.z);
            rlRotatef(j*53+age*510,.48f,.86f,.24f);
            DrawCube(Vector3Zero(),size,size*.57f,size*.25f,j%2?(Color){196,103,53,255}:(Color){78,87,94,255});
            rlPopMatrix();
        }
    }
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    for(int i=0;i<m->count;i++){
        const Machine *a=m->parts+i;
        if(a->role!=STEAM_HEAD && a->role!=BOILER) continue;
        bool vent=a->role==STEAM_HEAD;
        if(vent?a->drive<=0:a->vents || a->edit->pressure<5) continue;
        Vector3 p=Midpoint(a->pos);
        if(Vector3DistanceSqr(cam.position,p)>400) continue;
        float power=vent?Clamp(a->drive/148,.16f,1):.3f;
        if(vent){
            if(a->axis==2) p.x+=.35f*BLOCK; else p.z-=.35f*BLOCK;
            if(a->axis==2) p.z-=.28f*BLOCK; else p.x-=.28f*BLOCK;
            p.y+=.48f*BLOCK;
        }else p.y+=.47f*BLOCK;
        float beat=.65f+.35f*sinf(a->angle*2);
        for(int k=0;k<(vent?10:4);k++){
            float age=fmodf(time*(.9f+power*.65f)+k*.31f,1);
            float dir=k*2.4f+i;
            float radius=vent?age*.13f:.25f+age*.07f;
            Vector3 v={radius*cosf(dir)+.13f*age*age,age*(.28f+power*.56f),radius*sinf(dir)};
            DrawBillboard(cam,mist,Vector3Add(p,v),.105f+.36f*age,
                (Color){220,241,249,(unsigned char)((110+118*beat)*(1-age))});
        }
    }
    for(int i=0;i<STEAM_BURSTS;i++){
        const SteamBlast *b=g->steam.blasts+i;
        if(!b->size) continue;
        Vector3 p=Vector3Subtract(b->world,(Vector3){g->terrain.ox*BLOCK,0,g->terrain.oz*BLOCK});
        if(Vector3DistanceSqr(cam.position,p)>1600) continue;
        float age=b->age,front=b->size*(1-expf(-5*age));
        for(int k=0;k<84;k++){
            float t=age/(1.3f+1.3f*Scatter(k+10));
            if(t>=1) continue;
            float d=2.4f*k,r=front*(.12f+1.14f*Scatter(k));
            float rise=front*(1.4f*Scatter(k+45)-.22f)+2.1f*t*t;
            Vector3 q=Vector3Add(p,(Vector3){cosf(d)*r+.3f*t,rise,sinf(d)*r});
            float radius=.15f+front*(.34f+.64f*Scatter(k+73))+1.22f*t;
            int grey=161+58*Scatter(k+51);
            DrawBillboard(cam,mist,q,radius,(Color){grey,grey+19,grey+28,(unsigned char)(149*(1-t)*(1-t))});
        }
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}
