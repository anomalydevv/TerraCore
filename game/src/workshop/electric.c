#include "workshop/electric.h"
#include "game_state.h"
#include "raymath.h"
#include <stdio.h>

void Notice(Mining *m,const char *message)
{
    snprintf(m->notice,sizeof m->notice,"%s",message);
    m->noticeTime=2.2f;
}

static Vector3 Terminal(BlockPos p,bool input)
{
    return (Vector3){(p.x+(input?.27f:.5f))*BLOCK,(p.y+1.02f)*BLOCK,(p.z+.5f)*BLOCK};
}

static BlockPos Destination(const Terrain *t,const Change *e)
{
    return (BlockPos){e->wireX-t->ox,e->wireY,e->wireZ-t->oz};
}

static Vector3 Curve(Vector3 a,Vector3 b,float u)
{
    Vector3 q=Vector3Lerp(a,b,u);
    float sag=fminf(.35f,.09f*hypotf(a.x-b.x,a.z-b.z));
    q.y+=.075f*sinf(PI*u)*cosf(2*PI*u)-4*u*(1-u)*sag;
    return q;
}

static bool ValidPair(int source,int target)
{
    return (source==COIL && (target==BREAKER || Battery(target))) || (Battery(source) && target==BREAKER) ||
           (source==BREAKER && (target==BULB || target==TNT));
}

bool WireClick(Mining *m,Terrain *t,Items *it,Player *p,bool found)
{
    Stack *hand=it->slots+it->selected;
    if(hand->id!=t->blocks.id[CABLE]){m->wiring=false;return false;}
    BlockPos b=m->target;
    int role=found?t->blocks.byId[BlockAt(t,b.x,b.y,b.z)].role:AIR;
    if(!found){m->wiring=false; Notice(m,"Bağlantı iptal edildi");return true;}
    if(!m->wiring){
        if(!Battery(role) && role!=COIL && role!=BREAKER){Notice(m,"Önce bobine veya şaltere tıkla");return true;}
        Change *src=CellEdit(t,b.x,b.y,b.z);
        if(!src || src->connected){Notice(m,"Çıkış dolu. Anahtarla kabloyu sök.");return true;}
        m->wireStart=(BlockPos){b.x+t->ox,b.y,b.z+t->oz};
        m->wiring=true;
        Notice(m,role==COIL?"Pil veya şalter seç":Battery(role)?"Şalter seç":"Lamba veya TNT seç");
        return true;
    }
    BlockPos a={m->wireStart.x-t->ox,m->wireStart.y,m->wireStart.z-t->oz};
    Change *src=CellEdit(t,a.x,a.y,a.z);
    m->wiring=false;
    if(!src || src->connected || !ValidPair(t->blocks.byId[BlockAt(t,a.x,a.y,a.z)].role,role)){
        Notice(m,"Bağlantı kurulamadı. Bobin → şalter → lamba / TNT");return true;
    }
    if(Vector3DistanceSqr((Vector3){a.x,a.y,a.z},(Vector3){b.x,b.y,b.z})>576){
        Notice(m,"Kablo en fazla 24 blok uzanır");return true;
    }
    for(int k=0;k<1024;k++) for(Change *e=t->changes[k];e;e=e->next)
        if(e->connected && e->wireX==b.x+t->ox && e->wireY==b.y && e->wireZ==b.z+t->oz){
            Notice(m,"Giriş zaten bağlı"); return true;
        }
    src->connected=true;
    src->wireX=b.x+t->ox; src->wireY=b.y; src->wireZ=b.z+t->oz;
    if(!p->creative && !--hand->count) *hand=(Stack){0};
    Notice(m,"Kablo bağlandı");
    return true;
}

static bool Wet(const Terrain *t,Vector3 a,Vector3 b)
{
    int n=2+(int)(Vector3Distance(a,b)*10);
    for(int i=0;i<=n;i++){
        Vector3 q=Curve(a,b,(float)i/n);
        if(WaterAt(t,floorf(q.x/BLOCK),floorf(q.y/BLOCK),floorf(q.z/BLOCK))) return true;
    }
    return false;
}

static void Wind(RelayGame *g,const Machine *fan,float dt)
{
    if(fan->stalled || fabsf(fan->rpm)<.01f) return;
    Terrain *t=&g->terrain;
    BlockPos p=fan->pos;
    int sign=fan->rpm>0?1:-1;
    bool wash=false,heat=false;
    for(int n=1;n<=6;n++){
        int x=p.x+n*sign;
        int r=t->blocks.byId[BlockAt(t,x,p.y,p.z)].role;
        if(r && r!=LAVA && r!=BELT && r!=DEPOT) break;
        wash|=WaterAt(t,x,p.y,p.z)>0;
        heat|=LavaAt(t,x,p.y,p.z)>0 || r==LAVA;
        for(int i=0;i<g->items.used;i++){
            Drop *d=g->items.drops+i;
            if(floorf(d->pos.x/BLOCK)!=x || floorf(d->pos.z/BLOCK)!=p.z ||
               fabsf(d->pos.y/BLOCK-p.y-.5f)>.85f) continue;
            if(!d->onBelt){
                d->sleeping=false;
                d->velocity.x=sign*fminf(4,fabsf(fan->rpm)*.05f);
            }
            if(wash==heat) continue;
            d->processing+=dt;
            if(d->processing<.36f) continue;
            int role=t->blocks.byId[d->stack.id].role;
            int id=heat?Smelt(&t->blocks,d->stack.id):Fleece(role)?t->blocks.id[WOOL]:
                   role==GRAVEL?t->blocks.id[FLINT]:0;
            if(id>0) d->stack.id=id;
            d->processing=0;
        }
    }
}

void StepCircuit(RelayGame *g,float dt)
{
    Machines *m=&g->machines;
    Terrain *t=&g->terrain;
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role==FAN) Wind(g,a,dt);
        if(!Electric(a->role)) continue;
        a->flowing=a->role==COIL && fabsf(a->rpm)>.01f && !a->stalled;
        a->edit->shorted=false;
    }
    // Generation, storage and switching are independent of position sorting and avoid stale lamp power.
    for(int stage=0;stage<3;stage++) for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        Change *e=a->edit;
        if((stage==0?a->role!=COIL:stage==1?!Battery(a->role):a->role!=BREAKER) || !e->connected) continue;
        BlockPos b=Destination(t,e);
        int role=t->blocks.byId[BlockAt(t,b.x,b.y,b.z)].role;
        if(!ValidPair(a->role,role)) continue;
        e->shorted=Wet(t,Terminal(a->pos,false),Terminal(b,role==BREAKER || Battery(role))) ||
            WaterAt(t,b.x,b.y+1,b.z) || WaterAt(t,a->pos.x,a->pos.y+1,a->pos.z);
        if(e->shorted) continue;
        if(stage==1){
            if(!a->flowing && e->state<=0) continue;
        }else if(!a->flowing || (stage==2 && !e->state)) continue;
        if(role==TNT){Ignite(&g->mining.fire,t,b.x,b.y,b.z);continue;}
        const Machine *target=MachineAt(m,b);
        if(target) m->parts[target-m->parts].flowing=true;
    }
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(!Electric(a->role)) continue;
        if(Battery(a->role)){
            const Machine *sw=a->edit->connected?MachineAt(m,Destination(t,a->edit)):NULL;
            bool drain=sw && sw->role==BREAKER && sw->edit->connected && sw->edit->state &&
                !sw->edit->shorted && !a->edit->shorted;
            if(drain){
                BlockPos load=Destination(t,sw->edit);
                drain=ValidPair(BREAKER,t->blocks.byId[BlockAt(t,load.x,load.y,load.z)].role);
            }
            a->edit->state=Clamp(a->edit->state+dt*((a->flowing?4:0)-drain),0,a->role==NANO?900:15);
            a->edit->powered=a->edit->state>0 && !a->edit->shorted;
            continue;
        }
        bool on=a->flowing && !a->edit->shorted && (a->role!=BREAKER || a->edit->state);
        if(a->role==BULB && on!=a->edit->powered){g->landscape.light.dirty=true;t->revision++;}
        a->edit->powered=on;
    }
}

static void Lead(Vector3 a,Vector3 b,bool live,bool wet)
{
    Color sheath=wet?(Color){107,54,41,255}:live?(Color){39,78,75,255}:(Color){36,33,40,255};
    int n=8+(int)(Vector3Distance(a,b)*2);
    Vector3 last=a;
    for(int i=1;i<=n;i++){
        Vector3 q=Curve(a,b,(float)i/n);
        bool end=i==1 || i==n;
        DrawCylinderEx(last,q,end?.029f:.017f,end?.029f:.017f,7,end?(Color){178,100,46,255}:sheath);
        if(!end) DrawSphereEx(q,.017f,3,6,sheath);
        last=q;
    }
    DrawSphereEx(a,.044f,5,9,wet?RED:live?GOLD:GRAY);
    DrawSphereEx(b,.044f,5,9,wet?RED:live?GOLD:GRAY);
}

void DrawCircuit(const RelayGame *g,Camera3D cam)
{
    const Terrain *t=&g->terrain;
    for(int i=0;i<g->machines.count;i++){
        const Machine *a=g->machines.parts+i;
        Vector3 center={(a->pos.x+.5f)*BLOCK,(a->pos.y+.5f)*BLOCK,(a->pos.z+.5f)*BLOCK};
        if(Vector3DistanceSqr(center,cam.position)>42*42) continue;
        if(a->role==FAN && !a->stalled && fabsf(a->rpm)>.01f){
            int sign=a->rpm>0?1:-1;
            for(int j=0;j<25;j++){
                float d=.28f+fmodf((float)GetTime()*1.35f+j*.173f,2.7f);
                Vector3 p={center.x+d*sign,center.y+.14f*sinf(j*7),center.z+.14f*cosf(j*3)};
                if(BlockAt(t,p.x/BLOCK,p.y/BLOCK,p.z/BLOCK)) continue;
                DrawLine3D(p,Vector3Add(p,(Vector3){.12f*sign,0,0}),Fade(SKYBLUE,.51f));
            }
        }
        if(Battery(a->role)){
            float f=a->edit->state/(a->role==CELL?15:900);
            for(int j=0;j<5;j++){
                Vector3 p={center.x+(j-2)*.066f,center.y+.182f,center.z+.175f};
                DrawCube(p,.048f,.028f,.013f,j<5*f?LIME:DARKGRAY);
            }
        }
        if(!Electric(a->role) || !a->edit->connected) continue;
        BlockPos b=Destination(t,a->edit);
        int r=t->blocks.byId[BlockAt(t,b.x,b.y,b.z)].role;
        Vector3 from=Terminal(a->pos,false);
        if(ValidPair(a->role,r) && Vector3DistanceSqr(from,cam.position)<42*42)
            Lead(from,Terminal(b,r==BREAKER || Battery(r)),a->edit->powered,a->edit->shorted);
    }
    if(g->mining.wiring && g->player.carried==t->blocks.id[CABLE]){
        BlockPos a=g->mining.wireStart;
        a.x-=t->ox; a.z-=t->oz;
        Vector3 q=Vector3Add(cam.position,Vector3Scale(Vector3Normalize(Vector3Subtract(cam.target,cam.position)),1.2f));
        q.y-=.18f;
        Lead(Terminal(a,false),q,false,false);
    }
}
