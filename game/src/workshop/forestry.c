#include "workshop/machine_internal.h"
#include "raymath.h"
#include <math.h>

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
            TryFunnelIntake(m,out,&batch);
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
