#include "world/machines.h"
#include "raymath.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static BlockPos Offset(BlockPos p,int axis,int amount)
{
    if(axis==0) p.x+=amount;
    if(axis==1) p.y+=amount;
    if(axis==2) p.z+=amount;
    return p;
}

static int Coord(BlockPos p,int axis){ return axis==0?p.x:axis==1?p.y:p.z; }
static int Dominant(Vector3 v)
{
    float x=fabsf(v.x),y=fabsf(v.y),z=fabsf(v.z);
    return y>=x && y>=z?1:x>z?0:2;
}

static const BlockDef *At(const Terrain *t,BlockPos p)
{
    return &t->blocks.byId[BlockAt(t,p.x,p.y,p.z)];
}

// Meshing pitch in the plane normal to the shaft: one cell, a diagonal,
// or two cells. A click near a face edge selects the nearest rim contact.
static bool Meshed(int a,int b,int u,int v)
{
    if(!IsCog(a) || !IsCog(b)) return false;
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
    bool overDepot=role==PRESS && base->role==DEPOT && normal.y==1;
    if(overDepot) pos.y++;
    if(role==CRANK) axis=face;
    if(IsMachine(base->role) && role!=SHAFT) axis=base->axis%3;
    if(IsCog(role) && IsCog(base->role)){
        int u=(axis+1)%3,v=(axis+2)%3;
        float h[]={hit.x/BLOCK,hit.y/BLOCK,hit.z/BLOCK};
        float du=h[u]-Coord(anchor,u)-.5f,dv=h[v]-Coord(anchor,v)-.5f;
        if(face!=axis || fmaxf(fabsf(du),fabsf(dv))>.22f){
            int a=du<0?-1:1,b=dv<0?-1:1;
            if(role==base->role){
                int step=role==COG?1:2;
                if(fabsf(du)>=fabsf(dv)){ a*=step;b=0; }
                else{ b*=step;a=0; }
            }
            pos=Offset(Offset(anchor,u,a),v,b);
        }
    }else if(IsCog(role) && !IsMachine(base->role)){
        // A supporting wall or floor may be the actual ray hit.
        for(int k=0;k<3;k++){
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
    if(role==PRESS && axis==1) axis=fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==SHAFT && base->role==PRESS && face==base->axis%3) axis=face;
    if(role>=PIPE) axis=0;
    if(role==STEAM_ENGINE) axis=fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==HEATER) axis=face!=1?face:fabsf(look.x)>fabsf(look.z)?0:2;
    if(role==SAW){
        bool east=fabsf(look.x)>fabsf(look.z);
        if(look.y<-.76f) axis=east?8:6;
        else axis=east?(look.x>0?2:5):(look.z>0?0:3);
    }
    if(role==SHAFT && base->role==SAW) axis=base->axis%3;
    if(role==SHAFT && (base->role==STEAM_HEAD || base->role==MOTOR || base->role==HEATER)) axis=base->axis;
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

static int Key(BlockPos p){ return (p.x*SIDE+p.z)*HEIGHT+p.y; }
static int CompareParts(const void *a,const void *b)
{
    return Key(((const Machine *)a)->pos)-Key(((const Machine *)b)->pos);
}

static int Find(const Machines *m,BlockPos p)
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
    int i=Find(m,pos);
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

static int Level(const Terrain *t,BlockPos p){ return WaterAt(t,p.x,p.y,p.z); }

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
    return role==SAW || (role>=SHAFT && role<=PRESS) || role==STEAM_HEAD || role==HEATER;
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
            cost+=fabsf(a->ratio)*(a->role==SHAFT?1:a->role==COG?2:a->role==LARGE_COG?4:a->role==SAW?4:a->role==PRESS?5:a->role==PUMP?3:a->role==HEATER?HEATER_LOAD:0);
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
                int other=Find(m,pos);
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
                    factor=a->role==b->role?-1:a->role==LARGE_COG?-2:-.5f;
                }
                float ratio=a->ratio*factor;
                if(b->ratio){
                    if(b->ratio!=ratio) conflict=true;
                    continue;
                }
                b->ratio=ratio;
                // Set tooth phase on new contacts. Axial joints turn together.
                b->angle=fmod(a->angle*factor+(d?0:PI/(b->role==COG?8:16)),2*PI);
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

static BlockPos Neighbour(BlockPos p,int d){ return Offset(p,d/2,d%2?-1:1); }

// Tanks have a 3x3 footprint. Members may span any number of layers.
// Record a per-cell volume so splitting a tower cannot create water.
void DistributeWater(Machines *m,int group,float volume)
{
    Machine *root=m->parts+group;
    int count[HEIGHT]={0};
    float level[HEIGHT]={0};
    for(int j=group;j>=0;j=m->parts[j].outlet) count[m->parts[j].pos.y]++;
    float left=volume;
    for(int y=0;y<HEIGHT;y++) if(count[y]){
        float liters=fminf(left,1000.f*count[y]);
        left-=liters;
        level[y]=liters/count[y];
    }
    for(int j=group;j>=0;j=m->parts[j].outlet){
        Machine *a=m->parts+j;
        a->total=volume;
        a->limit=root->limit;
        a->edit->state=level[a->pos.y];
    }
}

static void Plumbing(Machines *m,Terrain *t,float dt)
{
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role==STEAM_HEAD) continue;
        a->group=-1;
        a->links=a->ports=0;
        if(a->role!=BOILER) a->flowing=false;
        if(a->role!=PIPE && a->role!=PUMP) continue;
        for(int d=0;d<6;d++){
            BlockPos p=Neighbour(a->pos,d);
            int r=At(t,p)->role;
            if(r==PIPE || r==PUMP || Reservoir(r) || Level(t,p)==WATER_SOURCE) a->links|=1<<d;
            else if(a->role==PIPE && !r && ((int)a->edit->state&(1<<d)) && (unsigned)p.y<HEIGHT &&
                    (unsigned)p.x<SIDE && (unsigned)p.z<SIDE) a->ports|=1<<d;
        }
        a->links|=a->ports;
    }
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(!Reservoir(a->role) || a->group>=0) continue;
        int x=a->pos.x,lo=a->pos.z,hi=lo,n=1;
        a->group=i; a->total=0;
        m->queue[0]=i;
        for(int k=0;k<n;k++){
            Machine *b=m->parts+m->queue[k];
            a->total+=b->edit->state;
            for(int d=0;d<6;d++){
                BlockPos p=Neighbour(b->pos,d);
                int j=Find(m,p);
                if(j<0 || m->parts[j].role!=a->role ||
                   (a->role==TANK && (p.x-x>2 || p.z-lo>2 || hi-p.z>2))) continue;
                Machine *c=m->parts+j;
                if(c->group<0){
                    if(p.z<lo) lo=p.z;
                    if(p.z>hi) hi=p.z;
                    c->group=i;
                    m->queue[n++]=j;
                }
                if(c->group==i) b->links|=1<<d;
            }
        }
        for(int j=0;j<n;j++) m->parts[m->queue[j]].outlet=j+1<n?m->queue[j+1]:-1;
        a->limit=n*1000.f;
    }
    // Index each line once. Keep its intake, reservoir and free mouths separate.
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role!=PIPE || a->group>=0) continue;
        a->group=i; a->source=false;
        a->outlet=a->intake=-1;
        a->discharge=0;
        int n=1;
        m->queue[0]=i;
        for(int k=0;k<n;k++){
            Machine *pipe=m->parts+m->queue[k];
            a->discharge|=pipe->ports;
            for(int d=0;d<6;d++){
                BlockPos p=Neighbour(pipe->pos,d);
                if(Level(t,p)==WATER_SOURCE) a->source=true;
                int j=Find(m,p);
                if(j<0) continue;
                Machine *b=m->parts+j;
                if(b->role==PIPE && b->group<0){ b->group=i; m->queue[n++]=j; }
                if(Reservoir(b->role)){
                    Machine *tank=m->parts+b->group;
                    if(tank->total<tank->limit) a->outlet=b->group;
                    if(tank->total>0) a->intake=b->group;
                }
            }
        }
    }
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role!=PUMP) continue;
        int in[6],out[6],line[6],first=-1,second=-1;
        bool water[6]={0},mouth[6]={0};
        for(int d=0;d<6;d++){
            in[d]=out[d]=line[d]=-1;
            BlockPos p=Neighbour(a->pos,d);
            water[d]=Level(t,p)==WATER_SOURCE;
            int j=Find(m,p);
            if(j>=0){
                Machine *b=m->parts+j;
                if(Reservoir(b->role)) in[d]=out[d]=b->group;
                if(b->role==PIPE){
                    Machine *network=m->parts+b->group;
                    line[d]=b->group; water[d]=network->source;
                    in[d]=network->intake; out[d]=network->outlet;
                    mouth[d]=network->discharge!=0;
                }
            }
            if(a->links&(1<<d)){
                if(first<0) first=d;
                else if(second<0 || d==(first^1)) second=d;
            }
        }
        // Default to the connected source on existing installations. A
        // wrench or reverse shaft rotation exchanges the actual ports.
        int src=first,dst=second;
        if(src>=0 && dst>=0){
            if(water[dst] || (!water[src] && mouth[src] && !mouth[dst])){
                int swap=src;src=dst;dst=swap;
            }
            if((a->rpm<0)!=(a->edit->state>0)){ int swap=src;src=dst;dst=swap; }
        }else dst=first>=0?first^1:(a->axis==2?0:4);
        a->discharge=dst; a->intake=src;
        if(!a->rpm || second<0 || (line[src]>=0 && line[src]==line[dst])) continue;
        int from=water[src]?-1:in[src],to=out[dst];
        if(!water[src] && from<0) continue;
        if((to<0 && !mouth[dst]) || (from>=0 && from==to && !mouth[dst])) continue;
        float send=dt*fabsf(a->rpm)*4;
        if(from>=0) send=fminf(send,m->parts[from].total);
        if(!mouth[dst]) send=fminf(send,m->parts[to].limit-m->parts[to].total);
        if(send<=0) continue;
        if(from>=0) m->parts[from].total-=send;
        if(mouth[dst]) m->parts[line[dst]].flowing=true;
        else m->parts[to].total+=send;
        a->flowing=true;
    }
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(Reservoir(a->role) && a->group==i) DistributeWater(m,i,a->total);
        if(a->role!=PIPE) continue;
        unsigned open=m->parts[a->group].flowing?a->ports:0;
        for(int d=0;d<6;d++){
            unsigned bit=1u<<d;
            if(!((open|a->edit->jets)&bit)) continue;
            BlockPos p=Neighbour(a->pos,d);
            if((unsigned)p.x>=SIDE || (unsigned)p.z>=SIDE || (unsigned)p.y>=HEIGHT) continue;
            if(open&bit){
                if(Level(t,p)==WATER_JET) continue;
                t->water[p.x][p.z][p.y]=WATER_JET;
            }
            WakeWater(t,p.x,p.z);
            t->waterRevision++;
        }
        a->edit->jets=open;
    }
}

bool TankBucket(Machines *m,const Terrain *t,BlockPos pos,Items *it,bool creative)
{
    const Machine *a=MachineAt(m,pos);
    if(!a || !Reservoir(a->role) || m->revision!=t->revision || !a->limit) return false;
    Stack *slot=&it->slots[it->selected];
    bool take=slot->id==t->blocks.id[BUCKET];
    if(!slot->count || (!take && slot->id!=t->blocks.id[WATER_BUCKET])) return false;
    float next=a->total+(take?-1000:1000);
    if(next<-.01f || next>a->limit+.01f) return false;
    next=Clamp(next,0,a->limit);
    if(!creative){
        int result=t->blocks.id[take?WATER_BUCKET:BUCKET];
        if(slot->count==1) slot->id=result;
        else if(Collect(it,result,1)) return false;
        else slot->count--;
    }
    DistributeWater(m,a->group,next);
    return true;
}

// Only the open cell immediately beneath a press is a work area.
bool PressBed(const Terrain *t,BlockPos pos)
{
    if(pos.y<2 || BlockAt(t,pos.x,pos.y-1,pos.z)) return false;
    int support=BlockAt(t,pos.x,pos.y-2,pos.z);
    return support && t->blocks.byId[support].role!=TORCH;
}

static Vector3 BedPoint(BlockPos p)
{
    return (Vector3){(p.x+.5f)*BLOCK,(p.y-1)*BLOCK+.08f,(p.z+.5f)*BLOCK};
}

static BlockPos AboveDrop(const Drop *d)
{
    return (BlockPos){floorf(d->pos.x/BLOCK),floorf(d->pos.y/BLOCK)+(d->onDepot?2:1),floorf(d->pos.z/BLOCK)};
}

static bool OnBed(const Drop *d,BlockPos p)
{
    BlockPos q=AboveDrop(d);
    return d->sleeping && q.x==p.x && q.y==p.y && q.z==p.z;
}

// Never recycle a different drop when placing a workpiece or finished sheet.
static bool PutOnBed(Items *items,BlockPos p,int id)
{
    for(int i=0;i<items->used;i++){
        Drop *d=&items->drops[i];
        if(d->stack.id==id && d->stack.count<STACK && OnBed(d,p)){
            d->stack.count++;
            d->age=0;
            return true;
        }
    }
    if(items->used>=DROP_LIMIT) return false;
    items->drops[items->used++]=(Drop){.stack={id,1},.pos=BedPoint(p),.sleeping=true};
    return true;
}

static int PressRecipe(int id)
{
    return id==27?1:id==28?2:0; // Copper and iron ingots in the saved item registry.
}

bool UsePress(const Terrain *t,BlockPos p,Items *items,bool creative)
{
    if(At(t,p)->role!=PRESS) return false;
    Stack *hand=&items->slots[items->selected];
    if(PressRecipe(hand->id) && hand->count && PressBed(t,p)){
        if(PutOnBed(items,p,hand->id) && !creative && !--hand->count) hand->id=0;
        return true;
    }
    if(hand->count && hand->id!=t->blocks.id[COPPER_PLATE] && hand->id!=t->blocks.id[IRON_PLATE]) return false;
    for(int i=0;i<items->used;i++){
        Drop *d=&items->drops[i];
        if(!OnBed(d,p) || (d->stack.id!=t->blocks.id[COPPER_PLATE] && d->stack.id!=t->blocks.id[IRON_PLATE])) continue;
        d->stack.count=Collect(items,d->stack.id,d->stack.count);
        if(!d->stack.count) *d=items->drops[--items->used];
        return true;
    }
    return false;
}

// A crank-slider moves the die even when the bed is empty. The rendered
// shaft, piston and contact event all use the very same angular position.
float PressStroke(const Machine *press)
{
    return (float)(.5-.5*cos(press->angle));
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

static void StepPresses(Machines *m,const Terrain *t,Player *player,Items *items,Acoustics *audio)
{
    bool contact=false;
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role!=PRESS || (!a->strikes && !a->edit->state) || !PressBed(t,a->pos)) continue;
        // Settle workpieces stored in version 11 saves before taking new ones.
        float *s=&a->edit->state;
        if(*s>=1 && *s<3 && a->strikes){
            *s=(int)*s+2;
            a->strikes--;
            Emit(audio,player,PRESS_BONK,BedPoint(a->pos),.56f,.84f);
        }
        if((*s==3 || *s==4) && PutOnBed(items,a->pos,t->blocks.id[*s==3?COPPER_PLATE:IRON_PLATE])) *s=0;
        if(!*s && a->strikes) contact=true;
    }
    if(!contact) return;

    // Leave items free to move or be picked up until the instant of contact.
    for(int i=items->used-1;i>=0;i--){
        Drop *d=&items->drops[i];
        int recipe=PressRecipe(d->stack.id);
        if(!recipe || !d->sleeping || !d->stack.count) continue;
        int index=Find(m,AboveDrop(d));
        if(index<0) continue;
        Machine *a=m->parts+index;
        if(a->role!=PRESS || !a->strikes || a->edit->state || !PressBed(t,a->pos)) continue;
        int sheet=t->blocks.id[recipe==1?COPPER_PLATE:IRON_PLATE];
        while(a->strikes && d->stack.count){
            if(d->onDepot){
                d->stack.id=sheet;
                d->age=0;
            }else if(!PutOnBed(items,a->pos,sheet)){
                // A one-item stack can be replaced even when every slot is used.
                if(d->stack.count!=1) break;
                d->stack.id=sheet;
                d->age=0;
                d->pos=BedPoint(a->pos);
            }else d->stack.count--;
            a->strikes--;
            Emit(audio,player,PRESS_BONK,BedPoint(a->pos),.56f,.84f);
            if(d->stack.id==sheet) break;
        }
        if(!d->stack.count) *d=items->drops[--items->used];
    }
}


// Store the span on both end shafts (32 marks the high end), and the
// distance from the low end in each intervening cell. No world pointers
// are required to dismantle the whole belt after a save or an origin shift.
static Change *EditAt(const Terrain *t,BlockPos p){ return CellEdit(t,p.x,p.y,p.z); }

bool StartOrJoin(Machines *m,Landscape *s,Terrain *t,const Player *p,Items *it,BlockPos pos)
{
    Stack *hand=&it->slots[it->selected];
    Change *end=EditAt(t,pos);
    const BlockDef *b=At(t,pos);
    if(!hand->count || hand->id!=t->blocks.id[BELT] || b->role!=SHAFT || b->axis==1 || !end || end->state) return false;
    if(!m->selecting){
        m->first=(BlockPos){pos.x+t->ox,pos.y,pos.z+t->oz};
        m->selecting=true;
        return true;
    }
    BlockPos start={m->first.x-t->ox,m->first.y,m->first.z-t->oz};
    int axis=b->axis,run=2-axis;
    int span=Coord(pos,run)-Coord(start,run);
    if(!span && Key(start)==Key(pos)){ m->selecting=false; return true; }
    if(At(t,start)->role!=SHAFT || !EditAt(t,start) || EditAt(t,start)->state){
        m->selecting=false;
        return false;
    }
    if(At(t,start)->axis!=axis || Coord(pos,axis)!=Coord(start,axis) || start.y!=pos.y ||
       !span || abs(span)>16) return false;
    if(span<0){ BlockPos swap=start;start=pos;pos=swap;span=-span; }
    for(int i=1;i<span;i++){
        BlockPos q=Offset(start,run,i);
        if(At(t,q)->role!=AIR || Level(t,q) ||
           (fabsf((q.x+.5f)*BLOCK-p->position.x)<BLOCK && fabsf((q.z+.5f)*BLOCK-p->position.z)<BLOCK &&
            (q.y+1)*BLOCK>p->position.y && q.y*BLOCK<p->position.y+BODY_HEIGHT)) return false;
    }
    for(int i=1;i<span;i++){
        BlockPos q=Offset(start,run,i);
        if(!EditBlock(s,t,q.x,q.y,q.z,OrientedId(&t->blocks,BELT,axis))){
            for(int j=1;j<i;j++){
                q=Offset(start,run,j);
                EditBlock(s,t,q.x,q.y,q.z,AIR);
            }
            return false;
        }
        EditAt(t,q)->state=i;
    }
    EditAt(t,start)->state=span;
    EditAt(t,pos)->state=span+32;
    t->revision++;
    if(!p->creative && !--hand->count) hand->id=0;
    m->selecting=false;
    return true;
}

bool DetachBelt(Landscape *s,Terrain *t,BlockPos pos)
{
    const BlockDef *b=At(t,pos);
    Change *e=EditAt(t,pos);
    if(!e || !e->state || (b->role!=SHAFT && b->role!=BELT) || b->axis==1) return false;
    int run=2-b->axis;
    int distance=b->role==BELT?(int)e->state:(e->state>32?(int)e->state-32:0);
    BlockPos start=Offset(pos,run,-distance);
    Change *lo=EditAt(t,start);
    if(!lo || At(t,start)->role!=SHAFT || lo->state<1 || lo->state>16) return false;
    int n=(int)lo->state;
    BlockPos finish=Offset(start,run,n);
    Change *hi=EditAt(t,finish);
    if(!hi || At(t,finish)->role!=SHAFT || hi->state!=32+n) return false;
    for(int i=1;i<n;i++) if(At(t,Offset(start,run,i))->role!=BELT) return false;
    for(int i=1;i<n;i++){
        BlockPos q=Offset(start,run,i);
        EditBlock(s,t,q.x,q.y,q.z,AIR);
    }
    lo->state=hi->state=0;
    t->revision++;
    return true;
}

bool OpenChest(Change *e)
{
    if(!e) return false;
    if(!e->storage){
        e->storage=MemAlloc(CHEST_SLOTS*sizeof(Stack));
        if(!e->storage) return false;
        memset(e->storage,0,CHEST_SLOTS*sizeof(Stack));
    }
    return true;
}

static Vector3 BeltTop(BlockPos p)
{
    return (Vector3){(p.x+.5f)*BLOCK,(p.y+.78f)*BLOCK+.08f,(p.z+.5f)*BLOCK};
}

bool FeedBelt(const Machine *a,Items *it,bool creative)
{
    bool depot=a && a->role==DEPOT;
    if(!depot && !Conveyor(a)) return false;
    Vector3 center=BeltTop(a->pos);
    if(depot) center.y=(a->pos.y+DEPOT_HEIGHT)*BLOCK+.08f;
    Stack *hand=&it->slots[it->selected];
    for(int i=0;i<it->used;i++){
        Drop *d=&it->drops[i];
        if(Vector3DistanceSqr(center,d->pos)>.085f) continue;
        if(!hand->count){
            d->stack.count=Collect(it,d->stack.id,d->stack.count);
            if(!d->stack.count) *d=it->drops[--it->used];
        }
        return true;
    }
    if(!hand->count || it->used==DROP_LIMIT) return true;
    it->drops[it->used++]=(Drop){.pos=center,.stack={hand->id,1},.sleeping=true,.onBelt=true,.onDepot=depot};
    if(!creative && !--hand->count) hand->id=0;
    return true;
}

// Funnel faces point away from their supporting chest, starting at +Z.
static int Back(int facing){ static const int directions[]={5,1,4,0};return directions[facing%4]; }
static bool Intake(Machines *m,BlockPos q,Drop *d)
{
    int j=Find(m,q);
    if(j<0 || m->parts[j].role!=FUNNEL) return false;
    Machine *f=m->parts+j;
    int k=Find(m,Neighbour(q,Back(f->axis)));
    if(k<0 || m->parts[k].role!=CHEST) return false;
    Machine *box=m->parts+k;
    if(!OpenChest(box->edit)) return true;
    _Static_assert((int)CHEST_SLOTS==(int)CAPACITY,"FillSlots expects a full inventory");
    int rest=FillSlots(box->edit->storage,d->stack.id,d->stack.count);
    if(rest!=d->stack.count){
        f->pulse=.32f;
        box->pulse=.5f;
        d->stack.count=rest;
    }
    return true; // overflow remains on the belt
}

static float SurfaceSpeed(const Machine *a)
{
    return (a->axis==0?1:-1)*a->rpm*(2*PI*.28f*BLOCK/60.f);
}

static void RideBelt(const Machines *m,const Terrain *t,Player *p,float dt)
{
    if(!p->grounded || p->flying || p->verticalSpeed>0 || p->climb>0) return;
    Vector3 foot=p->position;
    BlockPos cell={floorf(foot.x/BLOCK),floorf((foot.y-.025f)/BLOCK),floorf(foot.z/BLOCK)};
    const Machine *a=MachineAt(m,cell);
    if(!Conveyor(a)){
        // The centre can pass the final roller while the heels still touch it.
        for(int axis=0;axis<=2;axis+=2) for(int k=-1;k<=1;k+=2){
            BlockPos q=Offset(cell,axis,k);
            const Machine *edge=MachineAt(m,q);
            if(!Conveyor(edge) || edge->role!=SHAFT || 2-edge->axis!=axis ||
               k*SurfaceSpeed(edge)>=0) continue;
            float along=axis==0?foot.x:foot.z;
            if(fabsf(along-(Coord(q,axis)+.5f)*BLOCK)<BLOCK*.5f+BODY_RADIUS) a=edge;
        }
    }
    if(!Conveyor(a) || !a->rpm) return;
    float travel=Clamp(SurfaceSpeed(a)*dt,-.49f*BLOCK,.49f*BLOCK);
    if(a->axis==0) foot.z+=travel; else foot.x+=travel;
    if(!Occupied(t,foot,BODY_RADIUS,BODY_HEIGHT)) p->position=foot;
}

static void StepConveyors(Machines *m,const Terrain *t,Items *it,float dt)
{
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        a->pulse=fmaxf(0,a->pulse-dt);
        if(a->role==DOOR || a->role==CHEST){
            float open=a->role==DOOR?a->edit->state:(it->chest==a->edit || a->pulse>0);
            a->motion+=Clamp(open-a->motion,-4*dt,4*dt);
        }
    }
    for(int i=it->used-1;i>=0;i--){
        Drop *d=it->drops+i;
        BlockPos p={floorf(d->pos.x/BLOCK),floorf((d->pos.y-.08f)/BLOCK+.5f)-1,floorf(d->pos.z/BLOCK)};
        const Machine *a=MachineAt(m,p);
        if(a && a->role==DEPOT && d->sleeping){
            d->onDepot=d->onBelt=true;
            d->pos.y=(p.y+DEPOT_HEIGHT)*BLOCK+.08f;
            continue;
        }
        d->onDepot=false;
        if(!Conveyor(a)){
            if(d->onBelt) d->onBelt=d->sleeping=false;
            continue;
        }
        if(!d->sleeping && (d->velocity.y>0 || d->pos.y>(p.y+1)*BLOCK+.1f)) continue;
        Vector3 c=BeltTop(p);
        d->sleeping=d->onBelt=true;
        d->velocity=Vector3Zero();
        d->pos.y=c.y;
        float *along=a->axis==0?&d->pos.z:&d->pos.x;
        float mid=a->axis==0?c.z:c.x;
        if(a->axis==0) d->pos.x=c.x; else d->pos.z=c.z;
        if(!a->rpm) continue;
        // Tangential speed at the upper face is angular velocity cross radius.
        float speed=SurfaceSpeed(a);
        int sign=speed>0?1:-1;
        float advance=fminf(fabsf(speed*dt),.49f*BLOCK);
        float offset=(*along-mid)*sign;
        if(offset+advance>=0 && Intake(m,Offset(p,1,1),d)){
            if(!d->stack.count) *d=it->drops[--it->used];
            else *along=mid;
            continue;
        }
        BlockPos next=Offset(p,2-a->axis,sign);
        bool end=a->role==SHAFT && (a->edit->state>32)==(sign>0);
        if(end && offset+advance>=.24f*BLOCK){
            if(Intake(m,next,d) || Intake(m,Offset(next,1,1),d)){
                if(!d->stack.count) *d=it->drops[--it->used];
                else *along=mid+sign*.24f*BLOCK;
                continue;
            }
            if(At(t,Offset(next,1,1))->role) continue;
            if(At(t,next)->role==DEPOT){
                Vector3 top=BeltTop(next);
                top.y=(next.y+DEPOT_HEIGHT)*BLOCK+.08f;
                bool busy=false;
                for(int j=0;j<it->used;j++)
                    if(j!=i && Vector3DistanceSqr(top,it->drops[j].pos)<.085f) busy=true;
                if(!busy){
                    d->pos=top;
                    d->onDepot=true;
                }else *along=mid+sign*.24f*BLOCK;
                continue;
            }
            *along=mid+sign*.70f*BLOCK;
            d->sleeping=d->onBelt=false;
            d->pos.y=(p.y+1)*BLOCK+.085f;
            d->age=0;
            d->pickupDelay=.32f;
            d->velocity.y=.76f;
            float launch=sign*Clamp(fabsf(speed)*1.35f,1.1f,3.2f);
            if(a->axis==0) d->velocity.z=launch; else d->velocity.x=launch;
            continue;
        }
        *along+=advance*sign;
    }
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
    int driver=crank?Find(m,*crank):-1;
    if(driver>=0 && m->parts[driver].role!=CRANK) driver=-1;
    if(changed || m->speedChanged || driver!=m->driver || m->waterRevision!=t->waterRevision) SolveDrives(m,t,driver);
    for(int i=0;i<m->count;i++) Rotate(&m->parts[i],dt);
    RideBelt(m,t,p,dt);
    StepConveyors(m,t,items,dt);
    StepPresses(m,t,p,items,audio);
    m->tick+=dt;
    if(changed || m->tick>=.05f){ Plumbing(m,t,m->tick); m->tick=0; }
    if(!p->creative && driver>=0 && m->parts[driver].rpm) p->hunger=fmaxf(0,p->hunger-dt*.001f);
}

// Only planted stems are tagged. A workshop made from logs must never
// become part of a harvested tree, even after saving and streaming back.
static void GrowPine(Terrain *t,Landscape *s,Player *p,int x,int y,int z)
{
    const unsigned char *id=t->blocks.id;
    int soil=BlockAt(t,x,y-1,z);
    if((soil!=id[GRASS] && soil!=id[DIRT]) || y+9>=HEIGHT ||
        x<2 || z<2 || x>=SIDE-2 || z>=SIDE-2) return;
    if(fabsf(p->position.x-(x+.5f)*BLOCK)<.43f && fabsf(p->position.z-(z+.5f)*BLOCK)<.43f &&
       p->position.y<(y+10)*BLOCK && p->position.y+BODY_HEIGHT>y*BLOCK) return;
    for(int h=1;h<=9;h++)
        if(BlockAt(t,x,y+h,z) || WaterAt(t,x,y+h,z) || LavaAt(t,x,y+h,z)) return;
    if(!EditBlock(s,t,x,y,z,AIR)) return;
    for(int h=0;h<=9;h++){
        int radius=h<4 || h==9?0:h==4 || h==6?2:1;
        for(int i=-radius;i<=radius;i++) for(int j=-radius;j<=radius;j++){
            if(i*i+j*j>radius*radius+1) continue;
            bool stem=!i && !j && h<8;
            int u=x+i,v=y+h,w=z+j;
            if(BlockAt(t,u,v,w) || WaterAt(t,u,v,w) || LavaAt(t,u,v,w)) continue;
            if(fabsf(p->position.x-(u+.5f)*BLOCK)<.43f && fabsf(p->position.z-(w+.5f)*BLOCK)<.43f &&
               p->position.y<(v+1)*BLOCK && p->position.y+BODY_HEIGHT>v*BLOCK) continue;
            if(EditBlock(s,t,u,v,w,id[stem?WOOD:NEEDLES]))
                CellEdit(t,u,v,w)->state=stem?(h?PLANTED_TIMBER:PLANTED_ROOT):PLANTED_CROWN;
        }
    }
}

static void MillDrop(Machine *a,Items *items,Terrain *t,Vector3 center,float dt)
{
    for(int i=0;i<items->used;i++){
        Drop *d=&items->drops[i];
        int r=t->blocks.byId[d->stack.id].role;
        if(d->onBelt || (r!=WOOD && r!=STONE) || !d->sleeping ||
           fabsf(d->pos.y-center.y-.33f)>.08f || fabsf(d->pos.x-center.x)>.25f ||
           fabsf(d->pos.z-center.z)>.25f) continue;
        if(items->used>=DROP_LIMIT && d->stack.count>1) return;
        a->motion+=dt*fabsf(a->rpm)/36;
        Vector3 direction=a->axis%3==0?(Vector3){0,0,1}:(Vector3){-1,0,0};
        if(a->rpm<0) direction=Vector3Negate(direction);
        d->pos=Vector3Add(center,Vector3Scale(direction,.32f*Clamp(a->motion,0,1)-.16f));
        d->pos.y+=.36f;
        if(a->motion<1) return;
        a->motion=0;
        Vector3 pos=d->pos;
        if(!--d->stack.count) *d=items->drops[--items->used];
        Vector3 speed=Vector3Scale(direction,1.23f);
        speed.y=.65f;
        items->drops[items->used++]=(Drop){.stack={t->blocks.id[r==WOOD?PLANK:ASHLAR],r==WOOD?5:1},
            .pos=pos,.velocity=speed,.pickupDelay=.35f};
        return;
    }
    a->motion=0;
}

void StepForestry(Machines *m,Terrain *t,Landscape *s,Player *p,Items *items,Life *life,float dt)
{
    m->growthTick+=dt;
    if(m->growthTick>=1){
        float elapsed=m->growthTick;
        m->growthTick=0;
        for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next){
            if(e->id!=t->blocks.id[SAPLING]) continue;
            int x=e->x-t->ox,z=e->z-t->oz;
            if((unsigned)x>=SIDE || (unsigned)z>=SIDE) continue;
            e->state=fminf(45,e->state+elapsed);
            if(e->state>=45) GrowPine(t,s,p,x,e->y,z);
        }
    }
    for(int i=0;i<m->count;i++){
        Machine *a=&m->parts[i];
        if(a->role!=SAW || a->stalled || !a->rpm) continue;
        int x=a->pos.x,y=a->pos.y,z=a->pos.z;
        Vector3 center={(x+.5f)*BLOCK,(y+.5f)*BLOCK,(z+.5f)*BLOCK};
        Vector3 edge=center;
        if(a->axis>=6) edge.y+=.3f;
        else{
            x+=(a->axis==2)-(a->axis==5);
            z+=(a->axis==0)-(a->axis==3);
            edge.x+=.3f*(x-a->pos.x);
            edge.z+=.3f*(z-a->pos.z);
        }
        if(!p->creative && !p->hurtTime && fabsf(edge.x-p->position.x)<.22f &&
           fabsf(edge.z-p->position.z)<.22f && edge.y>p->position.y-.09f &&
           edge.y<p->position.y+BODY_HEIGHT){
            p->health=fmaxf(0,p->health-.06f);
            p->hurtTime=.8f;
        }
        SawContact(life,items,t,edge);
        if(a->axis>=6){MillDrop(a,items,t,center,dt);continue;}
        if(!IsRoot(t,x,y,z)){a->motion=0;continue;}
        a->motion+=dt*fabsf(a->rpm)/64;
        if(a->motion<1) continue;
        int slot=0;
        while(slot<4 && items->trees[slot].count) slot++;
        if(slot==4 || items->used>DROP_LIMIT-3 || x<4 || z<4 || x>=SIDE-4 || z>=SIDE-4) continue;
        if(!EditBlock(s,t,x,y,z,AIR)) continue;
        FellTree(items,t,s,x,y,z,center);
        a->motion=0;
        Emit(&life->audio,p,CONTACT,edge,.56f,.66f);
        FallingTree *tree=&items->trees[slot];
        tree->harvested=true;
        int logs=1;
        for(int j=0;j<tree->count;j++) if(tree->part[j].id==t->blocks.id[WOOD]) logs++;
        BlockPos out={2*a->pos.x-x,y,2*a->pos.z-z};
        const Machine *belt=MachineAt(m,out);
        int products[]={WOOD,NEEDLES};
        int leaves=tree->count+1-logs;
        for(int j=0;j<2;j++){
            int amount=j?(leaves>2?2:leaves):logs;
            if(!amount) continue;
            Drop batch={.stack={t->blocks.id[products[j]],amount},.pos=Vector3Add(center,(Vector3){0,.34f,0})};
            Intake(m,out,&batch);
            if(!batch.stack.count) continue;
            if(Conveyor(belt)){
                batch.pos=BeltTop(out);
                batch.onBelt=batch.sleeping=true;
            }
            items->drops[items->used++]=batch;
        }
        int soil=BlockAt(t,x,y-1,z);
        if((soil!=t->blocks.id[GRASS] && soil!=t->blocks.id[DIRT]) ||
           !EditBlock(s,t,x,y,z,t->blocks.id[SAPLING])) SpawnDrop(items,t->blocks.id[SAPLING],edge);
    }
}
