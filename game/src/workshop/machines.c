#include "workshop/machine_internal.h"
#include "raymath.h"
#include <math.h>

#include <stdlib.h>
#include <string.h>

static int Dominant(Vector3 v)
{
    float x=fabsf(v.x),y=fabsf(v.y),z=fabsf(v.z);
    return y>=x && y>=z?1:x>z?0:2;
}

// Meshing pitch in the plane normal to the shaft: one cell, a diagonal,
// or two cells. A click near a face edge selects the nearest rim contact.
static bool Meshed(int a,int b,int u,int v)
{
    if(!IsCog(a) || !IsCog(b)) return false;
    if(a==MIXER) a=COG;
    if(b==MIXER) b=COG;
    return u*u+v*v==(a!=b?2:a==COG?1:4);
}

MachinePlan PlanMachine(const Items *it,const Terrain *t,const Player *p,BlockPos anchor,
                        BlockPos adjacent,Vector3 hit,Vector3 look)
{
    int role=t->blocks.byId[it->slots[it->selected].id].role;
    if(!IsMachine(role)) return (MachinePlan){0};
    const BlockDef *base=At(t,anchor);
    Vector3 normal={adjacent.x-anchor.x,adjacent.y-anchor.y,adjacent.z-anchor.z};
    int face=Dominant(normal),axis=Dominant(look);
    BlockPos pos=adjacent;
    bool overDepot=((role==PRESS && base->role==DEPOT) || (role==MIXER && base->role==BASIN)) && normal.y==1;
    if(overDepot) pos.y++;
    if(role==CRANK) axis=face;
    if(IsMachine(base->role) && base->role!=BASIN && role!=SHAFT) axis=base->axis%3;
    if(IsCog(role) && IsCog(base->role)){
        int u=(axis+1)%3,v=(axis+2)%3;
        float h[]={hit.x/BLOCK,hit.y/BLOCK,hit.z/BLOCK};
        float du=h[u]-Coord(anchor,u)-.5f,dv=h[v]-Coord(anchor,v)-.5f;
        if(face!=axis || fmaxf(fabsf(du),fabsf(dv))>.22f){
            int a=du<0?-1:1,b=dv<0?-1:1;
            if((role==LARGE_COG)==(base->role==LARGE_COG)){
                int step=role==LARGE_COG?2:1;
                if(fabsf(du)>=fabsf(dv)){ a*=step;b=0; }
                else{ b*=step;a=0; }
            }
            pos=Offset(Offset(anchor,u,a),v,b);
        }
    }else if(IsCog(role) && (!IsMachine(base->role) || base->role==BASIN)){
        // A supporting wall or floor may be the actual ray hit.
        for(int k=0;k<3;k++){
            if(role==MIXER && k==1) continue;
            int u=(k+1)%3,v=(k+2)%3;
            bool match=false;
            for(int a=-2;a<=2;a++) for(int b=-2;b<=2;b++){
                const BlockDef *n=At(t,Offset(Offset(pos,u,a),v,b));
                if(n->axis==k && Meshed(role,n->role,a,b)) match=true;
            }
            if(match){ axis=k;break; }
        }
    }
    if(!IsMachine(base->role) && (role==LARGE_WHEEL || role==LARGE_COG) && face!=axis)
        pos=Offset(pos,face,Coord(adjacent,face)-Coord(anchor,face));
    // The square socket passes through the horizontal center of the case.
    if((role==PRESS || role==MIXER) && axis==1) axis=fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==SHAFT && base->role==PRESS && face==base->axis%3) axis=face;
    if(role>=PIPE && role!=MIXER) axis=0;
    if(role==COIL) axis=IsMachine(base->role)?base->axis%3:face;
    if(role==STEAM_ENGINE) axis=fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==HEATER) axis=face!=1?face:fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==SAW){
        bool east=fabsf(look.x)>fabsf(look.z);
        if(look.y<-.76f) axis=east?8:6;
        else axis=east?(look.x>0?2:5):(look.z>0?0:3);
    }
    if(role==SHAFT && base->role==SAW) axis=base->axis%3;
    if(role==SHAFT && (base->role==STEAM_HEAD || base->role==MOTOR || base->role==HEATER || base->role==COIL)) axis=base->axis;
    bool ok=CanPlace(it,t,p,pos.x,pos.y,pos.z) && (!overDepot || PressBed(t,pos));
    if(role==CRANK){
        if(face!=axis) ok=false;
        if(Coord(adjacent,axis)<Coord(anchor,axis)) axis+=3;
    }
    if(role==LARGE_WHEEL || role==LARGE_COG){
        for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++){
            if(!i && !j) continue;
            if(role==LARGE_COG && i && j) continue;
            BlockPos q=Offset(Offset(pos,(axis+1)%3,i),(axis+2)%3,j);
            if(!CanPlace(it,t,p,q.x,q.y,q.z)) ok=false;
        }
    }
    return (MachinePlan){pos,MachineId(&t->blocks,role,axis),ok};
}

static int CompareParts(const void *a,const void *b)
{
    return Key(((const Machine *)a)->pos)-Key(((const Machine *)b)->pos);
}

int MachineIndex(const Machines *m,BlockPos p)
{
    if((unsigned)p.x>=SIDE || (unsigned)p.y>=HEIGHT || (unsigned)p.z>=SIDE) return -1;
    int lo=0,hi=m->count,key=Key(p);
    while(lo<hi){
        int mid=(lo+hi)/2,k=Key(m->parts[mid].pos);
        if(k==key) return mid;
        if(k<key) lo=mid+1;
        else hi=mid;
    }
    return -1;
}

const Machine *MachineAt(const Machines *m,BlockPos pos)
{
    int i=MachineIndex(m,pos);
    return i<0?NULL:m->parts+i;
}

void FreeMachines(Machines *m)
{
    MemFree(m->parts);
    MemFree(m->queue);
    *m=(Machines){0};
}

// Only placed blocks can be machinery. Index the sparse edit records on a
// change, never the entire terrain, preserving rotation across stream shifts.
static bool Reindex(Machines *m,const Terrain *t)
{
    Machines next={.ox=t->ox,.oz=t->oz,.seed=t->seed,.revision=t->revision,.ready=true};
    int capacity=0;
    for(int bucket=0;bucket<1024;bucket++) for(Change *e=t->changes[bucket];e;e=e->next){
        if(e->id<=0) continue;
        const BlockDef *b=&t->blocks.byId[e->id];
        if(!IsMachine(b->role) && !IsFixture(b->role) && b->role!=FURNACE && b->role!=TORCH) continue;
        BlockPos pos={e->x-t->ox,e->y,e->z-t->oz};
        if((unsigned)pos.x>=SIDE || (unsigned)pos.z>=SIDE) continue;
        if(next.count==capacity){
            capacity=capacity?2*capacity:32;
            Machine *list=MemRealloc(next.parts,capacity*sizeof *list);
            if(!list){ FreeMachines(&next); return false; }
            next.parts=list;
        }
        const Machine *old=MachineAt(m,(BlockPos){e->x-m->ox,e->y,e->z-m->oz});
        bool same=old && old->role==b->role && old->axis==b->axis && m->seed==t->seed;
        next.parts[next.count++]=(Machine){.pos=pos,.edit=e,.role=b->role,.axis=b->axis,
            .drive=same?old->drive:0,.torque=same?old->torque:0,
            .angle=same?old->angle:0,.motion=same?old->motion:(b->role==DOOR?e->state:0),.pulse=same?old->pulse:0};
    }
    if(next.count){
        next.queue=MemAlloc(next.count*sizeof(int));
        if(!next.queue){ FreeMachines(&next);return false; }
        qsort(next.parts,next.count,sizeof *next.parts,CompareParts);
    }
    next.selecting=m->selecting;
    next.first=m->first;
    next.thermalTick=m->thermalTick;
    next.tick=m->tick;
    next.growthTick=m->growthTick;
    FreeMachines(m);
    *m=next;
    return true;
}

// A vertical stream pushes down. Otherwise infer horizontal motion from
// upstream levels. Still sources have no velocity, opposing flows cancel.
static int Current(const Terrain *t,BlockPos p,int k)
{
    int n=Level(t,p);
    if(!n || n==WATER_SOURCE) return 0;
    if(Level(t,Offset(p,1,1))) return k==1?-1:0;
    if(k==1) return 0;
    return (Level(t,Offset(p,k,-1))>n)-(Level(t,Offset(p,k,1))>n);
}

static int WheelDrive(const Terrain *t,const Machine *a)
{
    int radius=a->role==WHEEL?1:2,u=(a->axis+1)%3,v=(a->axis+2)%3;
    int torque=0;
    for(int r=1;r<=radius;r++) for(int side=-1;side<=1;side+=2){
        torque+=side*Current(t,Offset(a->pos,u,r*side),v);
        torque-=side*Current(t,Offset(a->pos,v,r*side),u);
    }
    return ((torque>0)-(torque<0))*(radius==1?8:4);
}

float HeaterOutput(float rpm)
{
    float speed=fminf(fabsf(rpm)/HEATER_RATED_RPM,1);
    return HEATER_LIMIT*speed*(1.5f-.5f*speed);
}

static bool HasSpindle(int role)
{
    return role==FAN || role==COIL || role==MIXER || role==SAW || (role>=SHAFT && role<=PRESS) || role==STEAM_HEAD || role==HEATER;
}

void SolveDrives(Machines *m,const Terrain *t,int driver)
{
    m->speedChanged=false;
    m->driver=driver;
    m->waterRevision=t->waterRevision;
    for(int i=0;i<m->count;i++) m->parts[i].ratio=0;
    for(int root=0;root<m->count;root++){
        if(m->parts[root].ratio) continue;
        m->parts[root].ratio=1;
        int tail=1;
        m->queue[0]=root;
        float speed=0,capacity=0,cost=0;
        bool conflict=false,unlimited=false;
        for(int head=0;head<tail;head++){
            int index=m->queue[head];
            Machine *a=m->parts+index;
            int axis=a->axis%3,u=(axis+1)%3,v=(axis+2)%3;
            if(!HasSpindle(a->role) && a->role!=BELT) continue;
            float motor=a->role==MOTOR?MotorRPM(a->edit->state):a->role==STEAM_HEAD?a->drive:a->role==CRANK && index==driver?(a->axis<3?16:-16):
                      a->role==WHEEL || a->role==LARGE_WHEEL?WheelDrive(t,a):0;
            if(motor){
                if(a->role==MOTOR) unlimited=true;
                float needed=motor/a->ratio;
                if(speed && fabsf(needed-speed)>.001f) conflict=true;
                else speed=needed;
                capacity+=a->role==STEAM_HEAD?a->torque:a->role==CRANK?128:a->role==WHEEL?320:640;
            }
            cost+=fabsf(a->ratio)*(a->role==SHAFT?1:a->role==COG?2:a->role==LARGE_COG?4:a->role==SAW?4:(a->role==PRESS || a->role==MIXER)?5:(a->role==COIL || a->role==FAN)?4:a->role==PUMP?3:a->role==HEATER?HEATER_LOAD:0);
            static const int offsets[][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
                {0,1,1},{0,-1,1},{0,1,-1},{0,-1,-1},{0,2,0},{0,-2,0},{0,0,2},{0,0,-2}};
            int n=IsCog(a->role)?14:Conveyor(a)?4:2;
            for(int k=0;k<n;k++){
                int d=offsets[k][0],i=offsets[k][1],j=offsets[k][2];
                bool across=Conveyor(a) && k>=2;
                if(a->role==BELT && !across) continue;
                int step=k==2?1:-1;
                if(across && a->role==SHAFT && step!=(a->edit->state>32?-1:1)) continue;
                BlockPos pos=across?Offset(a->pos,2-axis,step):Offset(Offset(Offset(a->pos,axis,d),u,i),v,j);
                int other=MachineIndex(m,pos);
                if(other<0) continue;
                Machine *b=m->parts+other;
                if(b->axis%3!=axis) continue;
                if(across){
                    if(!Conveyor(b) || (b->role==SHAFT && step==(b->edit->state>32?-1:1))) continue;
                    d=1;
                }else if(!HasSpindle(b->role)) continue;
                float factor=1;
                if(!d){
                    if(!Meshed(a->role,b->role,i,j)) continue;
                    factor=(a->role==LARGE_COG)==(b->role==LARGE_COG)?-1:a->role==LARGE_COG?-2:-.5f;
                }
                float ratio=a->ratio*factor;
                if(b->ratio){
                    if(b->ratio!=ratio) conflict=true;
                    continue;
                }
                b->ratio=ratio;
                // Set tooth phase on new contacts. Axial joints turn together.
                b->angle=fmod(a->angle*factor+(d?0:PI/(b->role==LARGE_COG?16:8)),2*PI);
                m->queue[tail++]=other;
            }
        }
        float load=unlimited?0:cost*fabsf(speed);
        for(int i=0;i<tail;i++){
            Machine *a=m->parts+m->queue[i];
            a->load=load; a->capacity=capacity;
            a->stalled=capacity>0 && (conflict || load>capacity);
            a->rpm=a->stalled?0:speed*a->ratio;
        }
    }
}

static void Rotate(Machine *a,float dt)
{
    const double tau=6.283185307179586;
    double turns=(double)a->rpm*dt/60.0;
    if(a->role==PRESS){
        // Count crossings of bottom dead center, including reverse drives
        // and frames that advance past the exact contact point.
        double start=(turns<0?-a->angle:a->angle)/tau+.5+1e-8;
        a->strikes=(int)(floor(start+fabs(turns))-floor(start));
    }
    if(turns) a->angle=fmod(a->angle+tau*turns,tau);
}

void StepMachines(Machines *m,Terrain *t,Player *p,Items *items,Acoustics *audio,
                  const BlockPos *crank,float dt)
{
    bool changed=!m->ready || m->revision!=t->revision || m->ox!=t->ox ||
                 m->oz!=t->oz || m->seed!=t->seed;
    if(changed && !Reindex(m,t)){ FreeMachines(m); return; }
    if(!m->count){
        for(int i=0;i<items->used;i++) if(items->drops[i].onBelt)
            items->drops[i].onDepot=items->drops[i].onBelt=items->drops[i].sleeping=false;
        return;
    }
    int driver=crank?MachineIndex(m,*crank):-1;
    if(driver>=0 && m->parts[driver].role!=CRANK) driver=-1;
    if(changed || m->speedChanged || driver!=m->driver || m->waterRevision!=t->waterRevision) SolveDrives(m,t,driver);
    for(int i=0;i<m->count;i++){
        Machine *a=&m->parts[i];
        Rotate(a,dt);
        if(a->role!=MIXER) continue;
        int k=PressBed(t,a->pos)?MachineIndex(m,Offset(a->pos,1,-2)):-1;
        bool active=k>=0 && m->parts[k].role==BASIN && a->rpm!=0;
        a->motion+=Clamp((active?1:0)-a->motion,-2*dt,2*dt);
        if(active && a->motion>.8f){
            m->parts[k].motion=fmodf(m->parts[k].motion+a->rpm*dt*PI/30,2*PI);
            MixWool(m->parts+k,&t->blocks,dt);
        }
    }
    RideBelt(m,t,p,dt);
    StepConveyors(m,t,items,dt);
    StepPresses(m,t,p,items,audio);
    m->tick+=dt;
    if(changed || m->tick>=.05f){ StepPlumbing(m,t,m->tick); m->tick=0; }
    if(!p->creative && driver>=0 && m->parts[driver].rpm) p->hunger=fmaxf(0,p->hunger-dt*.001f);
}
