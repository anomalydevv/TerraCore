#include "workshop/machine_internal.h"
#include "raymath.h"
#include <string.h>

// The back of a funnel touches its container. Axis zero faces +Z.
static int Back(int facing)
{
    static const int directions[]={5,1,4,0};
    return directions[facing%4];
}

static bool Allows(const Change *e,int id)
{
    if(!e->storage || !e->storage->count) return true;
    const Stack *sample=e->storage;
    return sample->id==id || memchr(sample->allow,id,FILTER_SIZE)!=NULL;
}

bool UseFunnelFilter(Change *e,Items *it,bool creative)
{
    if(!OpenChest(e)) return false;
    Stack *sample=e->storage,*hand=it->slots+it->selected;
    if(!hand->count){
        if(!sample->count || StoreStack(it->slots,*sample)) return false;
        *sample=(Stack){0};
        return true;
    }
    if(sample->count) return false;
    *sample=*hand;
    sample->count=1;
    if(!creative && !--hand->count) *hand=(Stack){0};
    return true;
}

bool FeedBasin(Change *bowl,const BlockFactory *f,Stack *item,bool creative)
{
    if(!bowl || !item->count) return false;
    int role=f->byId[item->id].role;
    int index=role>=DYE0 && role<=DYE5?BOWL_DYE:role==WOOL || Fleece(role)?BOWL_WOOL:-1;
    if(index<0 || !OpenChest(bowl)) return false;
    Stack *slot=bowl->storage+index;
    if(slot->count>=STACK || (slot->count && slot->id!=item->id)) return false;
    *slot=ItemStack(item->id,slot->count+1);
    if(!creative && !--item->count) *item=(Stack){0};
    return true;
}

void MixWool(Machine *bowl,const BlockFactory *f,float dt)
{
    Stack *bins=bowl->edit->storage;
    if(!bins || bowl->edit->state!=1 || !bins[BOWL_DYE].count || !bins[BOWL_WOOL].count){
        bowl->pulse=0;
        return;
    }
    int color=f->byId[bins[BOWL_DYE].id].role-DYE0;
    if((unsigned)color>=6) return;
    int id=f->id[FLEECE0+color];
    Stack *out=bins+BOWL_RESULT;
    if(out->count>=STACK || (out->count && out->id!=id)) return;
    bowl->pulse+=dt;
    if(bowl->pulse<1) return;
    bowl->pulse=0;
    for(int i=0;i<BOWL_RESULT;i++) if(!--bins[i].count) bins[i]=(Stack){0};
    *out=ItemStack(id,out->count+1);
}

bool TryFunnelIntake(Machines *m,BlockPos q,Drop *d)
{
    int j=MachineIndex(m,q);
    if(j<0 || m->parts[j].role!=FUNNEL) return false;
    Machine *f=m->parts+j;
    if(f->edit->state || !Allows(f->edit,d->stack.id)) return false;
    int k=MachineIndex(m,Neighbour(q,Back(f->axis)));
    if(k<0 || m->parts[k].role!=CHEST) return false;
    Machine *box=m->parts+k;
    if(!OpenChest(box->edit)) return true;
    _Static_assert((int)CHEST_SLOTS==(int)CAPACITY,"StoreStack requires full inventory");
    int rest=StoreStack(box->edit->storage,d->stack);
    if(rest!=d->stack.count){
        f->pulse=.32f;
        box->pulse=.5f;
        d->stack.count=rest;
    }
    return true;
}

void EjectFunnel(Machines *m,const Terrain *t,Machine *f,Items *it)
{
    int back=Back(f->axis);
    int k=MachineIndex(m,Neighbour(f->pos,back));
    if(k<0) return;
    Machine *src=m->parts+k;
    if((src->role!=CHEST && src->role!=BASIN) || !src->edit->storage) return;
    Stack *slot=NULL;
    int start=src->role==BASIN?BOWL_RESULT:0;
    int end=src->role==BASIN?BOWL_SLOTS:CHEST_SLOTS;
    for(int i=start;i<end;i++){
        Stack *s=src->edit->storage+i;
        if(s->count && Allows(f->edit,s->id)){slot=s; break;}
    }
    if(!slot) return;
    Stack one=*slot;
    one.count=1;
    BlockPos front=Neighbour(f->pos,back^1);
    BlockPos below=Offset(f->pos,1,-1);
    const Machine *dst=MachineAt(m,front);
    if(dst && dst->role==CHEST){
        if(!OpenChest(dst->edit) || StoreStack(dst->edit->storage,one)) return;
    }else if(dst && dst->role==BASIN){
        if(!FeedBasin(dst->edit,&t->blocks,&one,false)) return;
    }else{
        if(it->used>=DROP_LIMIT) return;
        if(!Conveyor(MachineAt(m,below))){
            if(Conveyor(dst)) below=front;
            else if(Conveyor(MachineAt(m,Offset(front,1,-1))) && !At(t,front)->role) below=Offset(front,1,-1);
        }
        bool belt=Conveyor(MachineAt(m,below));
        if(!belt && ((unsigned)front.x>=SIDE || (unsigned)front.z>=SIDE || At(t,front)->role)) return;
        if(belt && below.x==front.x && below.z==front.z && At(t,Offset(below,1,1))->role) return;
        Vector3 pos=belt?BeltTop(below):(Vector3){(f->pos.x+.5f)*BLOCK,(f->pos.y+.42f)*BLOCK,(f->pos.z+.5f)*BLOCK};
        Vector3 dir={front.x-f->pos.x,0,front.z-f->pos.z};
        if(!belt) pos=Vector3Add(pos,Vector3Scale(dir,.36f));
        for(int i=0;i<it->used;i++) if(Vector3DistanceSqr(it->drops[i].pos,pos)<.042f) return;
        Vector3 speed=belt?Vector3Zero():Vector3Add(Vector3Scale(dir,1.65f),(Vector3){0,.68f,0});
        it->drops[it->used++]=(Drop){.stack=one,.pos=pos,.velocity=speed,.onBelt=belt,.sleeping=belt,.pickupDelay=.45f};
    }
    if(!--slot->count) *slot=(Stack){0};
    f->pulse=.32f;
    if(src->role==CHEST) src->pulse=.5f;
}
