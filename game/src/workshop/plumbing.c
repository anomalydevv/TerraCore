#include "workshop/machine_internal.h"
#include "raymath.h"
#include <math.h>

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

void StepPlumbing(Machines *m,Terrain *t,float dt)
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
                int j=MachineIndex(m,p);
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
                int j=MachineIndex(m,p);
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
            int j=MachineIndex(m,p);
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

bool BasinBucket(Terrain *t,BlockPos pos,Items *it)
{
    if(At(t,pos)->role!=BASIN) return false;
    Change *e=CellEdit(t,pos.x,pos.y,pos.z);
    Stack *slot=&it->slots[it->selected];
    if(!e || !slot->count) return false;
    int held=t->blocks.byId[slot->id].role;
    int liquid=held==WATER_BUCKET?1:held==LAVA_BUCKET?2:0;
    if(e->state ? held!=BUCKET : !liquid) return false;
    int result=t->blocks.id[liquid?BUCKET:e->state==2?LAVA_BUCKET:WATER_BUCKET];
    if(slot->count==1) slot->id=result;
    else if(Collect(it,result,1)) return false;
    else slot->count--;
    e->state=liquid;
    t->revision++;
    return true;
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
