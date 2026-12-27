#include "interaction/mining.h"
#include "workshop/electric.h"
#include "inventory/craft.h"
#include "raymath.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

// Traverse exact voxel boundaries, including thin glancing hits.
static bool Trace(const Terrain *t,Vector3 start,Vector3 dir,float limit,int cell[3],Vector3 *hit,bool scoop,bool inspect)
{
    float o[]={start.x,start.y,start.z},d[]={dir.x,dir.y,dir.z},edge[3],step[3];
    for(int i=0;i<3;i++){
        cell[i]=floorf(o[i]/BLOCK);
        step[i]=d[i] ? BLOCK/fabsf(d[i]) : INFINITY;
        edge[i]=d[i] ? ((cell[i]+(d[i]>0))*BLOCK-o[i])/d[i] : INFINITY;
    }
    float travel=0;
    while(travel<=limit){
        if((inspect && LavaAt(t,cell[0],cell[1],cell[2])) || BlockAt(t,cell[0],cell[1],cell[2]) || (scoop && WaterAt(t,cell[0],cell[1],cell[2])==WATER_SOURCE)){
            *hit=Vector3Add(start,Vector3Scale(dir,travel));
            return true;
        }
        int a=edge[0]<edge[1]?0:1;
        if(edge[2]<edge[a]) a=2;
        travel=edge[a];
        cell[a]+=d[a]>0?1:-1;
        edge[a]+=step[a];
    }
    return false;
}

static float RandomUnit(void){ return GetRandomValue(-1000,1000)*.001f; }

static void Burst(Mining *m,Vector3 point,int block,int count)
{
    for(int i=0;i<count;i++){
        Chip *c=&m->chips[m->next];
        m->next=(m->next+1)%96;
        c->pos=point;
        c->block=block;
        c->velocity=(Vector3){RandomUnit()*1.65f,1.65f+RandomUnit()*1.1f,RandomUnit()*1.65f};
        c->size=.032f+.021f*RandomUnit();
        c->life=.56f+.18f*RandomUnit();
    }
}

void Mine(Mining *m,Machines *machines,Terrain *t,Landscape *s,Player *p,Camera3D cam,Items *items,Life *life,Controls input,float dt)
{
    for(int i=0;i<96;i++){
        Chip *c=&m->chips[i];
        if(c->life<=0) continue;
        c->life-=dt;
        c->velocity.y-=10*dt;
        Vector3 next=Vector3Add(c->pos,Vector3Scale(c->velocity,dt));
        if(Occupied(t,next,.01f,.02f)) c->velocity=Vector3Scale(c->velocity,-.31f);
        else c->pos=next;
    }
    m->noticeTime-=dt;
    if(p->carried!=t->blocks.id[CABLE]) m->wiring=false;
    m->repeatDelay=p->creative && input.held?fmaxf(0,m->repeatDelay-dt):0;
    s->target=(Vector4){0};
    Vector3 eye=Vector3Add(VisualFeet(p),(Vector3){0,.707f,0});
    Vector3 dir=Vector3Normalize(Vector3Subtract(cam.target,cam.position)),hit,contact;
    if(!p->firstPerson){
        Vector3 right=Vector3Normalize(Vector3CrossProduct(dir,cam.up));
        dir=Vector3Normalize(Vector3Add(dir,Vector3Scale(right,2*AIM_OFFSET*tanf(cam.fovy*DEG2RAD*.5f))));
    }
    int cell[3],check[3];
    const float reach=4*BLOCK;
    if(!input.dropAll && !items->lifted.count && input.place && p->creative && p->carried==t->blocks.id[LAUNCHER]){
        if(m->fire.reload<=0) for(int i=0;i<8;i++) if(m->fire.rounds[i].life<=0){
            m->fire.rounds[i].life=3;
            m->fire.rounds[i].ox=t->ox;
            m->fire.rounds[i].oz=t->oz;
            m->fire.rounds[i].pos=eye;
            m->fire.rounds[i].velocity=Vector3Scale(dir,15);
            m->fire.reload=.36f;
            Emit(&life->audio,p,IMPACT,eye,.72f,.57f);
            break;
        }
        m->preview=m->aimed=m->turning=false;
        return;
    }
    bool scoop=input.place && !input.held && p->carried==t->blocks.id[BUCKET];
    bool found=Trace(t,cam.position,dir,Vector3Distance(cam.position,eye)+reach,cell,&hit,scoop,false);
    if(found){
        Vector3 aim=Vector3Add(hit,Vector3Scale(dir,.002f));
        found=Vector3Distance(eye,hit)<=reach && Trace(t,eye,Vector3Normalize(Vector3Subtract(aim,eye)),
              reach+.005f,check,&contact,scoop,false) && check[0]==cell[0] && check[1]==cell[1] && check[2]==cell[2];
    }
    m->inspected=found?BlockAt(t,cell[0],cell[1],cell[2]):0;
    // A thin stream can be inspected without preventing interaction with the wall behind it.
    if(Trace(t,cam.position,dir,Vector3Distance(cam.position,eye)+reach,check,&contact,false,true)
       && Vector3Distance(eye,contact)<=reach && LavaAt(t,check[0],check[1],check[2]))
        m->inspected=t->blocks.id[LAVA];
    if(p->carried!=t->blocks.id[BELT]) machines->selecting=false;
    m->preview=m->turning=m->aimed=m->openTable=false;
    m->machine=(MachinePlan){0};
    int xPlace=0,yPlace=0,zPlace=0;
    if(found){
        Vector3 adjacent=Vector3Subtract(hit,Vector3Scale(dir,.001f));
        xPlace=floorf(adjacent.x/BLOCK);
        yPlace=floorf(adjacent.y/BLOCK);
        zPlace=floorf(adjacent.z/BLOCK);
        int role=t->blocks.byId[items->slots[items->selected].id].role;
        const BlockDef *focus=&t->blocks.byId[BlockAt(t,cell[0],cell[1],cell[2])];
        m->target=(BlockPos){cell[0],cell[1],cell[2]};
        m->aimed=IsMachine(focus->role) || IsFixture(focus->role);
        bool handle=focus->role==CRANK && (!IsMachine(role) || role==CRANK) &&
                    role!=BUCKET && role!=WATER_BUCKET && role!=LAVA_BUCKET && role!=LIGHTER;
        if(handle && !input.held && (input.useHeld || input.place)){
            m->turning=true;
            m->elapsed=0;
            return;
        }
        if(!input.held && !handle && !(focus->role==MOTOR && role==MOTOR && p->creative && !input.sprint) && IsMachine(role) && (focus->role!=FURNACE || role==BOILER) && !IsBed(focus->role)){
            m->machine=PlanMachine(items,t,p,m->target,(BlockPos){xPlace,yPlace,zPlace},hit,dir);
        }
        if(!input.held && (role==BENCH || role==BED || DyedBed(role)) &&
           BlockAt(t,cell[0],cell[1],cell[2])!=t->blocks.id[FURNACE] &&
           !IsBed(t->blocks.byId[BlockAt(t,cell[0],cell[1],cell[2])].role) &&
           CanPlace(items,t,p,xPlace,yPlace,zPlace)){
            m->preview=true;
            m->plan=FurnitureFootprint(DyedBed(role)?BED:role,p->yaw);
            m->tableCenter=(Vector3){(xPlace+.5f)*BLOCK,(yPlace+.5f)*BLOCK,(zPlace+.5f)*BLOCK};
        }
    }
    Stack *grip=items->slots+items->selected;
    if(items->lifted.count || (input.place && input.dropAll)){
        m->machine=(MachinePlan){0}; m->preview=false;
        if(!input.place || !found) return;
        if(items->lifted.count){
            Stack saved=*grip;
            *grip=items->lifted;
            bool ok=CanPlace(items,t,p,xPlace,yPlace,zPlace) &&
                SetBlock(s,t,xPlace,yPlace,zPlace,grip->id);
            *grip=saved;
            if(ok){items->lifted=(Stack){0};p->lifted=0;}
            Notice(m,ok?"Blok bırakıldı":"Boş bir yer seç");
        }else{
            int id=BlockAt(t,cell[0],cell[1],cell[2]);
            int r=t->blocks.byId[id].role;
            Change *edit=CellEdit(t,cell[0],cell[1],cell[2]);
            bool emptyChest=r==CHEST;
            if(emptyChest && edit && edit->storage) for(int j=0;j<CHEST_SLOTS;j++)
                if(edit->storage[j].count) emptyChest=false;
            if((HasParts(r) && !emptyChest) || r==FURNACE || Oil(r) || r==LAVA || r==TNT ||
               r==CORAL || Flower(r) || r==FERN || !CatalogItem(&t->blocks,t->blocks.id[r]) ||
               (edit && (edit->state || edit->falling)) || IsBurning(&m->fire,t,cell[0],cell[1],cell[2])){
                Notice(m,"Sabit, dolu veya bağlı blok taşınamaz");return;
            }
            if(SetBlock(s,t,cell[0],cell[1],cell[2],AIR)){
                items->lifted=ItemStack(t->blocks.id[r],1);p->lifted=items->lifted.id;
                Notice(m,"İki elle taşıma   Sağ tıkla bırak");
            }
        }
        m->elapsed=0;return;
    }
    if(grip->id==t->blocks.id[SHEARS] && !found && dir.y>.14f && input.useHeld &&
       (items->offhand.id==27 || items->offhand.id==t->blocks.id[COPPER]) && items->offhand.count){
        m->cutTime+=dt;
        p->snipping=.5f-.5f*cosf(22*m->cutTime);
        if(m->cutTime>=.85f){
            m->cutTime=0;
            if(Collect(items,t->blocks.id[WIRE],1)){Notice(m,"Tel için çantada yer aç");return;}
            if(!--items->offhand.count) items->offhand=(Stack){0};
            p->leftItem=items->offhand.id;
            Vector3 point=Vector3Add(eye,Vector3Scale(dir,.53f));point.y-=.11f;
            int first=m->next;
            Burst(m,point,0,14);
            for(int i=0;i<14;i++){
                Chip *c=&m->chips[(first+i)%96];
                c->color=i%2?ORANGE:GOLD;c->size*=.46f;c->life*=.45f;
            }
            Emit(&life->audio,p,SNIP,eye,.8f,1);
            Notice(m,"Bakır tel +1");
        }
        return;
    }
    p->snipping=m->cutTime=0;
    // Resolve a click at blade contact, including clicks released before impact.
    float contactTime=PUNCH_TIME*(ToolKind(p->carried)==3?.53f:.57f);
    bool strike=p->punch<=contactTime && p->punch+dt>contactTime && p->punch>0;
    bool ready=life->attack<=0;
    if(strike && ToolKind(p->carried)==3) Emit(&life->audio,p,SWISH,eye,.28f,1+p->chain*.065f);
    if(p->blocking){m->elapsed=0;return;}
    if((input.held || input.click || strike) && HitCreature(life,items,p,cam.position,dir,
        found?Vector3Distance(cam.position,hit):Vector3Distance(cam.position,eye)+reach,strike)){
        if(strike && ready){
            int first=m->next;
            Emit(&life->audio,p,IMPACT,life->impact,.56f,p->chain==3?.71f:1);
            Burst(m,life->impact,0,14);
            for(int i=0;i<14;i++){
                Chip *c=&m->chips[(first+i)%96];
                c->color=i%3?(Color){222,22,36,255}:(Color){127,6,27,255};
                c->size*=.86f; c->life*=.53f;
            }
        }
        m->elapsed=0;
        return;
    }
    if(input.place && !input.held){
        if(WireClick(m,t,items,p,found)) return;
        Stack *selected=items->slots+items->selected;
        int targetRole=found?t->blocks.byId[BlockAt(t,cell[0],cell[1],cell[2])].role:AIR;
        if(selected->id==t->blocks.id[FILTER_LIST] && targetRole!=FUNNEL){
            // Edit exactly one card, keeping any other copies independent.
            if(selected->count>1){
                int freeSlot=0;
                while(freeSlot<CAPACITY && items->slots[freeSlot].count) freeSlot++;
                if(freeSlot==CAPACITY){ Emit(&life->audio,p,CONTACT,eye,.38f,.55f); return; }
                items->slots[freeSlot]=*selected;
                items->slots[freeSlot].count--;
                selected->count=1;
            }
            items->editingFilter=true;
            return;
        }
        if(found){
            Change *e=CellEdit(t,cell[0],cell[1],cell[2]);
            int r=t->blocks.byId[BlockAt(t,cell[0],cell[1],cell[2])].role;
            Stack *hand=&items->slots[items->selected];
            int held=t->blocks.byId[hand->id].role;
            BlockPos q={xPlace,yPlace,zPlace};
            int dx=q.x-cell[0],dy=q.y-cell[1],dz=q.z-cell[2];
            if(r==BREAKER && e && held!=WRENCH && !input.sprint){
                e->state=!e->state;
                Emit(&life->audio,p,STEP_METAL,hit,.55f,e->state?1.4f:.86f);
                Notice(m,e->state?"Şalter açık":"Şalter kapalı");return;
            }
            if(r==FUNNEL && e && held!=WRENCH && !input.sprint){
                bool ok=UseFunnelFilter(e,items,p->creative);
                Emit(&life->audio,p,CONTACT,hit,.36f,ok?1.4f:.55f);
                return;
            }
            if(r==BASIN && e && !input.sprint && (!hand->count || held==WOOL || Fleece(held) || (held>=DYE0 && held<=DYE5))){
                bool ok=false;
                if(hand->count) ok=FeedBasin(e,&t->blocks,hand,p->creative);
                else if(e->storage) for(int i=BOWL_RESULT;i>=0;i--){
                    Stack *bin=e->storage+i;
                    if(!bin->count) continue;
                    *hand=*bin;
                    *bin=(Stack){0};
                    ok=true;
                    break;
                }
                Emit(&life->audio,p,CONTACT,hit,.36f,ok?1.35f:.55f);
                return;
            }
            if(IsEgg(held) && hand->count){
                bool ok=Hatch(life,p,q.x,q.y,q.z,held);
                if(ok && !p->creative && !--hand->count) hand->id=0;
                Emit(&life->audio,p,CONTACT,hit,.38f,ok?1.45f:.55f);
                return;
            }
            if(r==DEPOT && !input.sprint && held!=PRESS && FeedBelt(MachineAt(machines,m->target),items,p->creative)) return;
            if(e && r==MOTOR && p->creative && (!IsMachine(held) || held==MOTOR) && !input.sprint){
                m->motorPanel=true;
                m->dragging=false;
                m->elapsed=0;
                return;
            }
            if(r==BASIN && (held==BUCKET || held==WATER_BUCKET || held==LAVA_BUCKET)){
                bool ok=BasinBucket(t,m->target,items);
                if(ok) s->light.dirty=true;
                Emit(&life->audio,p,CONTACT,hit,.38f,ok?1.35f:.55f);
                return;
            }
            if(held==OIL_PAIL || (scoop && Oil(r))){
                if(!OilBucket(items,t,s,scoop?cell[0]:xPlace,scoop?cell[1]:yPlace,scoop?cell[2]:zPlace,p->creative))
                    Notice(m,"Petrol için kaynak ve boş yer gerekli");
                return;
            }
            if(held==LAVA_BUCKET || (scoop && r==LAVA)){
                if(scoop) LavaBucket(items,t,s,cell[0],cell[1],cell[2],p->creative);
                else LavaBucket(items,t,s,xPlace,yPlace,zPlace,p->creative);
                return;
            }
            if(held==WRENCH && e){
                if(Electric(r) && e->connected){
                    if(!p->creative && Collect(items,t->blocks.id[CABLE],1)){Notice(m,"Çantada yer aç");return;}
                    e->connected=false;Notice(m,"Kablo söküldü");
                }else if(r==FUNNEL) e->state=!e->state;
                else if(r==SAW){
                    int axis=t->blocks.byId[e->id].axis;
                    axis=axis>=6?axis%3:axis+3;
                    e->id=t->cells[cell[0]][cell[2]][cell[1]]=MachineId(&t->blocks,SAW,axis);
                }else if(r==PIPE && abs(dx)+abs(dy)+abs(dz)==1){
                    int d=dx?dx<0:dy?2+(dy<0):4+(dz<0);
                    e->state=(int)e->state^(1<<d);
                }else if(r==PUMP) e->state=e->state?0:1;
                else if((r==SHAFT || r==BELT) && DetachBelt(s,t,m->target)){
                    if(!p->creative) SpawnDrop(items,t->blocks.id[BELT],hit);
                }else return;
                t->revision++;
                Emit(&life->audio,p,CONTACT,hit,.28f,1.12f);
                return;
            }
            if(r==SAW && e && t->blocks.byId[e->id].axis>=6 && !input.sprint && (held==WOOD || held==STONE)){
                Vector3 top={(cell[0]+.5f)*BLOCK,(cell[1]+1)*BLOCK+.08f,(cell[2]+.5f)*BLOCK};
                if(BlockAt(t,cell[0],cell[1]+1,cell[2]) || items->used==DROP_LIMIT) return;
                for(int i=0;i<items->used;i++) if(Vector3DistanceSqr(items->drops[i].pos,top)<.08f) return;
                items->drops[items->used++]=(Drop){.stack={hand->id,1},.pos=top,.sleeping=true};
                if(!p->creative && !--hand->count) hand->id=0;
                return;
            }
            if(held==BELT){
                if(StartOrJoin(machines,s,t,p,items,m->target))
                    Emit(&life->audio,p,CONTACT,hit,.36f,.9f);
                return;
            }
            if(held==FUNNEL){
                int facing;
                if(dy==1 && Conveyor(MachineAt(machines,m->target))){
                    facing=((int)roundf(p->yaw/(PI*.5f))+4)&3;
                    for(int a=0;a<4;a++){
                        int x=q.x-(a==1)+(a==3),z=q.z-(a==0)+(a==2);
                        int support=t->blocks.byId[BlockAt(t,x,q.y,z)].role;
                        if(support==CHEST || support==BASIN){facing=a;break;}
                    }
                }else if((r==CHEST || r==BASIN) && !dy && abs(dx)+abs(dz)==1)
                    facing=dx?dx>0?1:3:dz>0?0:2;
                else return;
                if(PlaceOriented(items,s,t,p,q.x,q.y,q.z,OrientedId(&t->blocks,FUNNEL,facing))){
                    int bx=q.x-(facing==1)+(facing==3),bz=q.z-(facing==0)+(facing==2);
                    CellEdit(t,q.x,q.y,q.z)->state=t->blocks.byId[BlockAt(t,bx,q.y,bz)].role==BASIN;
                    Emit(&life->audio,p,CONTACT,hit,.36f,.62f);
                }
                return;
            }
            if(IsTable(r) && !input.sprint && !hand->count){
                m->openTable=true;
                m->elapsed=0;
                return;
            }
            if(r==BUILDER && !input.sprint){items->builder=true;return;}
            if(r==CHEST && !input.sprint){
                if(OpenChest(e)) items->chest=e;
                return;
            }
            if(IsDoor(r)){
                int base=cell[1]-(r==DOOR_TOP);
                Change *door=CellEdit(t,cell[0],base,cell[2]);
                if(door){
                    bool inside=fabsf(p->position.x/BLOCK-cell[0]-.5f)<.9999f &&
                                fabsf(p->position.z/BLOCK-cell[2]-.5f)<.9999f &&
                                p->position.y<(base+2)*BLOCK && p->position.y+BODY_HEIGHT>base*BLOCK;
                    if(!door->state || !inside){
                        door->state=!door->state;
                        Emit(&life->audio,p,TREAD,hit,.4f,door->state?.62f:.45f);
                    }
                }
                return;
            }
            if((r==BELT || r==SHAFT) && !IsMachine(held) && held!=CHEST &&
               FeedBelt(MachineAt(machines,m->target),items,p->creative)) return;
            if(Reservoir(r) && (scoop || hand->id==t->blocks.id[WATER_BUCKET])){
                TankBucket(machines,t,m->target,items,p->creative);
                return;
            }
            // Feed from the case or by clicking the floor beneath the die.
            BlockPos press=m->target;
            if(r!=PRESS) press.y+=2;
            if((r==PRESS || yPlace==cell[1]+1) && UsePress(t,press,items,p->creative)) return;
            if(e && r==PRESS){
                if(e->state>=3 && !IsMachine(t->blocks.byId[hand->id].role)){
                    if(!Collect(items,t->blocks.id[e->state==3?COPPER_PLATE:IRON_PLATE],1)) e->state=0;
                    return;
                }
            }
        }
        if(found && (scoop || p->carried==t->blocks.id[WATER_BUCKET])){
            if(scoop) UseBucketMode(items,t,cell[0],cell[1],cell[2],p->creative);
            else UseBucketMode(items,t,xPlace,yPlace,zPlace,p->creative);
            m->elapsed=0;
            return;
        }
        if(found && p->carried==t->blocks.id[LIGHTER]){
            Vector3 normal={xPlace-cell[0],yPlace-cell[1],zPlace-cell[2]};
            IgniteFace(&m->fire,t,cell[0],cell[1],cell[2],normal);
            m->elapsed=0;
            return;
        }
        if(found && IsBed(t->blocks.byId[BlockAt(t,cell[0],cell[1],cell[2])].role)){
            if(life->clock>=.5f){ life->sleep=2; life->notice=0; for(int i=0;i<96;i++) m->chips[i].life=0; }
            else life->notice=1.6f;
            m->elapsed=0;
            return;
        }
        if(found && !m->machine.id && BlockAt(t,cell[0],cell[1],cell[2])==t->blocks.id[FURNACE]){
            items->active=OpenKiln(items,t,cell[0],cell[1],cell[2]);
            m->elapsed=0;
            return;
        }
        Stack *slot=&items->slots[items->selected];
        bool fish=slot->id==t->blocks.id[COOKED_FISH];
        if(!p->creative && slot->count && (fish || slot->id==53 || slot->id==54) && p->hunger<.999f){
            p->hunger=fminf(1,p->hunger+(fish?.38f:slot->id==54?.45f:.15f));
            Emit(&life->audio,p,PICKUP,p->position,.24f,.78f);
            if(!--slot->count) slot->id=0;
            m->elapsed=0;
            return;
        }
        if(!found){ m->elapsed=0; return; }
        if(m->machine.id){
            BlockPos q=m->machine.pos;
            if(m->machine.valid && PlaceOriented(items,s,t,p,q.x,q.y,q.z,m->machine.id)){
                Emit(&life->audio,p,CONTACT,hit,.36f,.62f);
                m->machine=(MachinePlan){0};
            }
        }else if(t->blocks.byId[slot->id].role==TORCH){
            int dx=xPlace-cell[0],dy=yPlace-cell[1],dz=zPlace-cell[2];
            for(int a=0;a<=4;a++){
                if(dx!=TorchX(a) || dz!=TorchZ(a) || dy!=(a==0)) continue;
                int torch=a?WALL_TORCH+a:t->blocks.id[TORCH];
                if(PlaceOriented(items,s,t,p,xPlace,yPlace,zPlace,torch))
                    Emit(&life->audio,p,TREAD,hit,.41f,.47f);
                break;
            }
        }else if(Place(items,s,t,p,xPlace,yPlace,zPlace)){
            Emit(&life->audio,p,TREAD,hit,.41f,.47f);
            m->preview=false;
        }
    }
    bool breaking=p->creative ? input.click || (input.held && m->repeatDelay<=0) : input.held;
    if(!found || !breaking){ m->elapsed=0; return; }
    int x=cell[0],y=cell[1],z=cell[2];
    if(m->x!=x || m->y!=y || m->z!=z) m->elapsed=0;
    m->x=x; m->y=y; m->z=z;
    const BlockDef *b=&t->blocks.byId[BlockAt(t,x,y,z)];
    if(b->role==LAVA || Oil(b->role)){m->elapsed=0;return;}
    if(b->role==BASIN){
        const Change *bowl=CellEdit(t,x,y,z);
        if(bowl && bowl->storage) for(int i=0;i<BOWL_SLOTS;i++) if(bowl->storage[i].count){
            m->elapsed=0;s->target=(Vector4){0};return;
        }
        if(bowl && bowl->state){m->elapsed=0;s->target=(Vector4){0};return;}
    }
    if(!p->creative && IsBurning(&m->fire,t,x,y,z) && b->role==TNT){ m->elapsed=0; return; }
    float before=m->elapsed;
    int tool=items->slots[items->selected].id;
    bool shovel=ToolKind(tool)==1 && (b->role==JUNGLE || b->role==DIRT || b->role==GRASS || b->role==SAND || b->role==GRAVEL || b->role==SNOW);
    bool pick=ToolKind(tool)==2 && ((b->role>=ASHLAR && b->role<=ROSETTE) || (b->role>=PILLAR0 && b->role<=PILLAR9) || CavePart(b->role) || b->role==IRON_BLOCK || b->role==TITANIUM_BLOCK || b->role==MASONRY || b->role==ZINC || b->role==CRYSTAL_BLOCK || b->role==STONE || b->role==COPPER || (b->role>=COAL && b->role<=FURNACE));
    bool sword=ToolKind(tool)==3 && (b->role==CANOPY || b->role==NEEDLES);
    m->elapsed+=dt*((shovel || pick || sword) ? (2.2f+1.25f*Grade(tool)) : 1);
    float fraction=p->creative?1:m->elapsed/b->seconds;
    s->target=(Vector4){x,y,z,fraction};
    bool impact=p->punch<=PUNCH_TIME*.415f && p->punch+dt>PUNCH_TIME*.415f;
    if(ToolKind(tool)==2?impact:(int)((before+.24f)/PUNCH_TIME)!=(int)((m->elapsed+.24f)/PUNCH_TIME))
    {
        Vector3 point=Vector3Subtract(hit,Vector3Scale(dir,.03f));
        Burst(m,point,(int)(b-t->blocks.byId),6);
        if(fraction<1) Emit(&life->audio,p,CONTACT,point,.26f,b->flammable?.42f:.74f);
    }
    if(fraction>=1){
        int id=b->drop;
        Vector3 center={(x+.5f)*BLOCK,(y+.5f)*BLOCK,(z+.5f)*BLOCK};
        if(b->role==BELT || (b->role==SHAFT && CellEdit(t,x,y,z) && CellEdit(t,x,y,z)->state)){
            if(DetachBelt(s,t,m->target) && !p->creative) SpawnDrop(items,t->blocks.id[BELT],center);
            m->elapsed=0; m->repeatDelay=.2f; s->target=(Vector4){0};
            return;
        }
        if(b->role==FUNNEL){
            Change *f=CellEdit(t,x,y,z);
            if(f && f->storage && f->storage->count){m->elapsed=0;s->target=(Vector4){0};return;}
        }
        if(b->role==CHEST){
            Change *chest=CellEdit(t,x,y,z);
            if(chest && chest->storage) for(int j=0;j<CHEST_SLOTS;j++) if(chest->storage[j].count){
                items->chest=chest; m->elapsed=0; s->target=(Vector4){0}; return;
            }
        }
        Kiln *k=NULL;
        Stack recovered[CAPACITY];
        if(b->role==FURNACE){
            k=OpenKiln(items,t,x,y,z);
            if(k && (k->fuel.count || k->input.count || k->output.count)){
                // Return stored items atomically. Never destroy a full furnace's contents.
                memcpy(recovered,items->slots,sizeof recovered);
                if(!p->creative || FillSlots(recovered,k->fuel.id,k->fuel.count) ||
                   FillSlots(recovered,k->input.id,k->input.count) ||
                   FillSlots(recovered,k->output.id,k->output.count)){
                    s->target=(Vector4){0};
                    items->active=k; m->elapsed=0; return;
                }
            }
        }
        int cables=0;
        if(!p->creative && (Electric(b->role) || b->role==TNT)){
            Change *device=CellEdit(t,x,y,z);
            cables=device && device->connected;
            for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next)
                if(e->connected && e->wireX==x+t->ox && e->wireY==y && e->wireZ==z+t->oz) cables++;
        }
        bool naturalStone=(b->role==STONE || b->role==GRAVEL) && !Changed(t,x,y,z);
        bool root=!p->creative && IsRoot(t,x,y,z);
        Change *station=b->role==PRESS?CellEdit(t,x,y,z):NULL;
        int contents=station?(int)station->state:0;
        Change *bed=IsBed(b->role)?CellEdit(t,x,y,z):NULL;
        int dye=bed?(int)bed->state:0;
        if(SetBlock(s,t,x,y,z,AIR)){
            for(int j=0;j<cables;j++) SpawnDrop(items,t->blocks.id[CABLE],center);
            for(int dy=-1;dy<=1;dy+=2){
                int part=BlockAt(t,x,y+dy,z),role=t->blocks.byId[part].role;
                if((Flower(role) || role==FERN || role==CORAL || CavePart(role) || role==SAPLING) && (role==STALACTITE)==(dy<0) &&
                   SetBlock(s,t,x,y+dy,z,AIR) && !p->creative)
                    SpawnDrop(items,part,center);
            }
            if(SteamPart(b->role)){
                int other=y+(b->role==STEAM_ENGINE?1:-1);
                int mate=b->role==STEAM_ENGINE?STEAM_HEAD:STEAM_ENGINE;
                if(BlockAt(t,x,other,z)==MachineId(&t->blocks,mate,b->axis)) SetBlock(s,t,x,other,z,AIR);
            }
            if(IsDoor(b->role)){
                int other=y+(b->role==DOOR?1:-1);
                if(IsDoor(t->blocks.byId[BlockAt(t,x,other,z)].role)) SetBlock(s,t,x,other,z,AIR);
            }
            if(b->role==CHEST || b->role==BASIN) for(int a=0;a<4;a++){
                int u=x+(a==1)-(a==3),w=z+(a==0)-(a==2);
                Change *f=CellEdit(t,u,y,w);
                if(f && f->storage && f->storage->count) continue;
                if(!Conveyor(MachineAt(machines,(BlockPos){u,y-1,w})) && BlockAt(t,u,y,w)==OrientedId(&t->blocks,FUNNEL,a) && SetBlock(s,t,u,y,w,AIR) && !p->creative)
                    SpawnDrop(items,t->blocks.id[FUNNEL],center);
            }
            if(contents && !p->creative) SpawnDrop(items,contents<3?26+contents:t->blocks.id[contents==3?COPPER_PLATE:IRON_PLATE],center);
            for(int a=0;a<=4;a++){
                int u=x+TorchX(a),v=y+(a==0),w=z+TorchZ(a);
                if(BlockAt(t,u,v,w)==(a?WALL_TORCH+a:t->blocks.id[TORCH]) &&
                   SetBlock(s,t,u,v,w,AIR) && !p->creative)
                    SpawnDrop(items,t->blocks.id[TORCH],center);
            }
            if(p->creative) m->repeatDelay=.20f;
            if(k){
                if(k->fuel.count || k->input.count || k->output.count){
                    memcpy(items->slots,recovered,sizeof recovered);
                    k->fuel=k->input=k->output=(Stack){0};
                }
                k->heat=0; k->progress=0;
            }
            if(IsTable(b->role) || IsBed(b->role)){
                int r=b->role;
                int step=SecondHalf(r)?-1:1;
                int other=r==BENCH?TABLE_END:r==TABLE_END?BENCH:r+step;
                if(ReversedBed(r)) step=-step;
                int a=x+(AlongZ(r)?0:step),c=z+(AlongZ(r)?step:0);
                if(BlockAt(t,a,y,c)==t->blocks.id[other]) SetBlock(s,t,a,y,c,AIR);
                id=t->blocks.id[IsBed(r)?(dye>=1 && dye<=6?QUILT0+dye-1:BED):BENCH];
            }
            // A plant has one continuous stem. Detaching a section takes its
            // unsupported tip with it and returns the individual planting units.
            for(int h=y+1;h<HEIGHT;h++){
                int stem=BlockAt(t,x,h,z);
                if(stem!=t->blocks.id[CACTUS] && stem!=t->blocks.id[KELP]) break;
                if(!EditBlock(s,t,x,h,z,AIR)) break;
                if(!p->creative) SpawnDrop(items,stem,center);
            }
            if(root){
                FellTree(items,t,s,x,y,z,p->position);
                SpawnDrop(items,t->blocks.id[SAPLING],center);
            }
            for(int i=0;i<items->used;i++)
                if(Vector3DistanceSqr(center,items->drops[i].pos)<1) items->drops[i].sleeping=false;
            if(!p->creative) SpawnDrop(items,id,center);
            if(!p->creative && naturalStone && GetRandomValue(1,5)==1)
                SpawnDrop(items,t->blocks.id[FLINT],Vector3Add(center,(Vector3){.1f,.04f,0}));
            Emit(&life->audio,p,CONTACT,center,.44f,b->flammable?.32f:.49f);
            Burst(m,center,IsBed(b->role)?id:(int)(b-t->blocks.byId),32);
        }
        m->elapsed=0;
        s->target=(Vector4){0};
    }
}

void DrawChips(const Mining *m,const Landscape *s)
{
    for(int i=0;i<96;i++){
        const Chip *c=&m->chips[i];
        if(c->life<=0) continue;
        float r=c->size*fminf(1,c->life*5);
        if(c->block){
            DrawFragment(s,&s->terrain->blocks.byId[c->block],c->pos,r,i,c->life);
        }else{
            Vector3 lit=ObjectTint(&s->light,c->pos);
            DrawCube(c->pos,r,r,r,(Color){c->color.r*fmaxf(.38f,lit.x),c->color.g*lit.y,c->color.b*lit.z,255});
        }
    }
}

// Moving grains always occupy a real saved cell. A reload resumes an
// unsupported column from that cell without duplicating or losing its blocks.
static void StartColumn(Terrain *t,Landscape *s,int x,int y,int z)
{
    if(y<=0 || BlockAt(t,x,y-1,z) || LavaAt(t,x,y-1,z)) return;
    float delay=0;
    for(;y<HEIGHT && t->fallCount<FALL_LIMIT;y++){
        int id=BlockAt(t,x,y,z);
        if(id!=t->blocks.id[SAND] && id!=t->blocks.id[GRAVEL]) break;
        Change *e=CellEdit(t,x,y,z);
        if(e && e->falling) break;
        if(!e){
            if(!RecordChange(t,x,y,z,id)) break;
            e=CellEdit(t,x,y,z);
        }
        e->falling=true;
        t->falls[t->fallCount++]=(FallingBlock){x+t->ox,y,z+t->oz,id,0,0,delay};
        delay+=.024f;
        s->dirty[x/CHUNK][z/CHUNK]=true;
    }
}

void StepLoose(Mining *m,Terrain *t,Landscape *s,Player *p,Items *it,Acoustics *audio,float dt)
{
    if(t->loose && t->fallCount<FALL_LIMIT){
        t->loose=false;
        for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next){
            if(e->falling || (e->id>0 && e->id!=t->blocks.id[SAND] && e->id!=t->blocks.id[GRAVEL])) continue;
            int x=e->x-t->ox,z=e->z-t->oz;
            if((unsigned)x<SIDE && (unsigned)z<SIDE)
                StartColumn(t,s,x,e->y+(e->id<=0),z);
        }
    }
    int keep=0;
    for(int i=0;i<t->fallCount;i++){
        FallingBlock f=t->falls[i];
        int x=f.x-t->ox,z=f.z-t->oz;
        Change *e=CellEdit(t,x,f.y,z);
        if(!e || !e->falling || e->id!=f.id) continue;
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE){e->falling=false;continue;}
        f.delay-=dt;
        if(f.delay>0){t->falls[keep++]=f;continue;}
        float h=fminf(dt,-f.delay);
        float prev=f.speed;
        f.speed=fminf(WaterAt(t,x,f.y-1,z)?1.45f:13,f.speed+9.81f*h);
        f.offset+=(prev+f.speed)*.5f*h;
        bool done=false;
        while(!done){
            int below=BlockAt(t,x,f.y-1,z);
            if(!f.y || below || LavaAt(t,x,f.y-1,z)){
                Change *under=CellEdit(t,x,f.y-1,z);
                if(below && under && under->falling){
                    // Limit contact to the block's actual interpolated surface.
                    // Resetting the upper block each frame makes stacks jump.
                    float limit=0;
                    for(int j=keep-1;j>=0;j--){
                        const FallingBlock *lower=t->falls+j;
                        if(lower->x==f.x && lower->z==f.z && lower->y==f.y-1){
                            limit=lower->offset;
                            break;
                        }
                    }
                    f.offset=fminf(f.offset,limit);
                    break;
                }
                done=true;
                break;
            }
            if(f.offset<BLOCK) break;
            Vector3 pos={(x+.5f)*BLOCK,f.y*BLOCK,(z+.5f)*BLOCK};
            if(fabsf(pos.x-p->position.x)<BLOCK*.5f+BODY_RADIUS &&
               fabsf(pos.z-p->position.z)<BLOCK*.5f+BODY_RADIUS &&
               pos.y>p->position.y && pos.y-BLOCK<p->position.y+BODY_HEIGHT){
                if(EditBlock(s,t,x,f.y,z,AIR)) SpawnDrop(it,f.id,pos);
                done=true;
                break;
            }
            if(!EditBlock(s,t,x,f.y-1,z,f.id)){done=true;break;}
            EditBlock(s,t,x,f.y,z,AIR);
            for(int y=f.y+1;y<HEIGHT;y++){
                int stem=BlockAt(t,x,y,z);
                if(stem!=t->blocks.id[CACTUS] && stem!=t->blocks.id[KELP]) break;
                if(!EditBlock(s,t,x,y,z,AIR)) break;
                SpawnDrop(it,stem,(Vector3){pos.x,(y+.5f)*BLOCK,pos.z});
            }
            f.y--; f.offset-=BLOCK;
            e=CellEdit(t,x,f.y,z);
            e->falling=true;
        }
        if(!done){ t->falls[keep++]=f;continue; }
        e->falling=false;
        s->dirty[x/CHUNK][z/CHUNK]=true;
        t->loose=true;
        if(f.speed>1.5f && !WaterAt(t,x,f.y+1,z)){
            for(int j=0;j<8;j++){
                float angle=j*PI*.25f;
                Vector3 dir={cosf(angle),0,sinf(angle)};
                Vector3 pt={(x+.5f)*BLOCK,f.y*BLOCK+.04f,(z+.5f)*BLOCK};
                int k=m->next;
                Burst(m,Vector3Add(pt,Vector3Scale(dir,.32f)),f.id,1);
                Chip *dust=m->chips+k;
                dust->velocity=Vector3Scale(dir,.47f+.24f*RandomUnit());
                dust->velocity.y=.65f+.32f*RandomUnit();
                dust->life=.16f+.05f*RandomUnit();
                dust->size*=.58f;
            }
        }
        if(f.speed>.4f) Emit(audio,p,Footstep(t->blocks.byId[f.id].role),
            (Vector3){(x+.5f)*BLOCK,(f.y+.5f)*BLOCK,(z+.5f)*BLOCK},fminf(.4f,.08f*f.speed),.79f);
    }
    t->fallCount=keep;
}
