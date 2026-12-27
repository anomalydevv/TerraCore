#include "workshop/machine_internal.h"
#include "raymath.h"
#include <math.h>

#include <stdlib.h>
#include <string.h>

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

Vector3 BeltTop(BlockPos p)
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
            d->stack.count=StoreStack(it->slots,d->stack);
            if(!d->stack.count) *d=it->drops[--it->used];
        }
        return true;
    }
    if(!hand->count || it->used==DROP_LIMIT) return true;
    it->drops[it->used++]=(Drop){.pos=center,.stack=*hand,.sleeping=true,.onBelt=true,.onDepot=depot};
    it->drops[it->used-1].stack.count=1;
    if(!creative && !--hand->count) *hand=(Stack){0};
    return true;
}

static float SurfaceSpeed(const Machine *a)
{
    return (a->axis==0?1:-1)*a->rpm*(2*PI*.28f*BLOCK/60.f);
}

void RideBelt(const Machines *m,const Terrain *t,Player *p,float dt)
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

void StepConveyors(Machines *m,const Terrain *t,Items *it,float dt)
{
    for(int i=0;i<m->count;i++){
        Machine *a=m->parts+i;
        if(a->role!=BASIN) a->pulse=fmaxf(0,a->pulse-dt);
        if(a->role==FUNNEL && a->edit->state && !a->pulse) EjectFunnel(m,t,a,it);
        if(a->role==DOOR || a->role==CHEST){
            float open=a->role==DOOR?a->edit->state:(it->chest==a->edit || a->pulse>0);
            a->motion+=Clamp(open-a->motion,-4*dt,4*dt);
        }
    }
    for(int i=it->used-1;i>=0;i--){
        Drop *d=it->drops+i;
        BlockPos p={floorf(d->pos.x/BLOCK),floorf((d->pos.y-.08f)/BLOCK+.5f)-1,floorf(d->pos.z/BLOCK)};
        const Machine *a=MachineAt(m,p);
        if(!d->onBelt && d->velocity.y<=0){
            BlockPos here={p.x,(int)floorf(d->pos.y/BLOCK),p.z};
            const Machine *at=MachineAt(m,here);
            const Machine *bowl=at && at->role==BASIN?at:a;
            if(bowl && bowl->role==BASIN && d->pos.y<=(bowl->pos.y+1)*BLOCK+.11f &&
               FeedBasin(bowl->edit,&t->blocks,&d->stack,false)){
                if(!d->stack.count) *d=it->drops[--it->used];
                continue;
            }
            if((at && at->role==FUNNEL && TryFunnelIntake(m,here,d)) ||
               (a && a->role==FUNNEL && TryFunnelIntake(m,p,d))){
                if(!d->stack.count) *d=it->drops[--it->used];
                continue;
            }
        }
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
        if(offset+advance>=0 && TryFunnelIntake(m,Offset(p,1,1),d)){
            if(!d->stack.count) *d=it->drops[--it->used];
            else *along=mid;
            continue;
        }
        BlockPos next=Offset(p,2-a->axis,sign);
        bool end=a->role==SHAFT && (a->edit->state>32)==(sign>0);
        if(end && offset+advance>=.24f*BLOCK){
            if(TryFunnelIntake(m,next,d) || TryFunnelIntake(m,Offset(next,1,1),d)){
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
