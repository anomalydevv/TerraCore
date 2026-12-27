#include "workshop/machine_internal.h"
#include "raymath.h"
#include <math.h>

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

void StepPresses(Machines *m,const Terrain *t,Player *player,Items *items,Acoustics *audio)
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
        int index=MachineIndex(m,AboveDrop(d));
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
