#include "inventory/items.h"
#include "workshop/machines.h"
#include "raymath.h"
#include "rlgl.h"
#include <string.h>

int Collect(Items *it,int id,int count)
{
    return FillSlots(it->slots,id,count);
}

int FillSlots(Stack *slots,int id,int count)
{
    return StoreStack(slots,ItemStack(id,count));
}

bool SameStack(Stack a,Stack b)
{
    return a.id==b.id && !memcmp(a.allow,b.allow,FILTER_SIZE);
}

int StoreStack(Stack *slots,Stack item)
{
    int count=item.count;
    for(int pass=0;pass<2;pass++) for(int i=0;i<CAPACITY && count;i++){
        Stack *slot=&slots[i];
        if(pass ? slot->count!=0 : !SameStack(*slot,item)) continue;
        int take=STACK-slot->count;
        if(take>count) take=count;
        if(!slot->count){ *slot=item; slot->count=0; }
        slot->count+=take;
        count-=take;
    }
    return count;
}

bool SpawnDrop(Items *it,int id,Vector3 pos)
{
    for(int i=0;i<it->used;i++){
        Drop *d=&it->drops[i];
        if(!d->onBelt && SameStack(d->stack,ItemStack(id,1)) && d->stack.count<STACK && Vector3DistanceSqr(pos,d->pos)<.035f){
            d->stack.count++;
            d->age=0;
            return true;
        }
    }
    if(it->used>=DROP_LIMIT){
        // Recycle the oldest uncollected stack instead of blocking mining.
        int oldest=0;
        for(int i=1;i<it->used;i++) if(it->drops[i].age>it->drops[oldest].age) oldest=i;
        it->drops[oldest]=it->drops[--it->used];
    }
    it->drops[it->used++]=(Drop){.stack={id,1},.pos=pos,
        .velocity={GetRandomValue(-25,25)*.01f,1.12f,GetRandomValue(-25,25)*.01f}};
    return true;
}

static bool Touch(const Terrain *t,Vector3 pos)
{
    pos.y-=.08f;
    return Occupied(t,pos,.08f,.16f);
}

bool ThrowSelected(Items *it,Player *p,Camera3D cam,bool all)
{
    Stack *slot=&it->slots[it->selected];
    if(!slot->count || it->used>=DROP_LIMIT) return false;
    Vector3 dir=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    Vector3 pos=Vector3Add(p->position,(Vector3){0,.64f,0});
    if(Touch(p->terrain,pos)) return false;
    for(int j=0;j<6;j++){
        Vector3 next=Vector3Add(pos,Vector3Scale(dir,.045f));
        if(Touch(p->terrain,next)) break;
        pos=next;
    }
    int n=all?slot->count:1;
    Vector3 v=Vector3Scale(dir,2.15f);
    v.y+=.72f;
    it->drops[it->used++]=(Drop){.stack=*slot,.pos=pos,.velocity=v,.pickupDelay=.75f};
    it->drops[it->used-1].stack.count=n;
    slot->count-=n;
    if(!slot->count) *slot=(Stack){0};
    p->carried=slot->id;
    return true;
}

void StepDrops(Items *it,const Player *p,float dt)
{
    const Terrain *t=p->terrain;
    it->picked=false;
    for(int i=it->used-1;i>=0;i--){
        Drop *d=&it->drops[i];
        if(d->onBelt) continue;
        d->age+=dt;
        float dist=Vector3DistanceSqr(p->position,d->pos);
        Vector3 delta=Vector3Subtract(d->pos,p->position);
        int under=BlockAt(t,floorf(d->pos.x/BLOCK),floorf((d->pos.y-.105f)/BLOCK),floorf(d->pos.z/BLOCK));
        int support=t->blocks.byId[under].role;
        bool conveyor=support==BELT || (support==SAW && t->blocks.byId[under].axis>=6);
        if(support==SHAFT){
            Change *shaft=CellEdit(t,floorf(d->pos.x/BLOCK),floorf((d->pos.y-.105f)/BLOCK),floorf(d->pos.z/BLOCK));
            conveyor=shaft && shaft->state>0;
        }
        if(!conveyor && fabsf(delta.x)<BLOCK*.5f+.076f && fabsf(delta.z)<BLOCK*.5f+.076f &&
           delta.y>-.076f && delta.y<BODY_HEIGHT+.076f && d->age>fmaxf(.18f,d->pickupDelay)){
            int before=d->stack.count;
            d->stack.count=StoreStack(it->slots,d->stack);
            if(before>d->stack.count) it->picked=true;
        }
        if(!d->stack.count || d->age>180){
            *d=it->drops[--it->used];
            continue;
        }
        if(dist>36*36 || d->sleeping) continue;
        int steps=1+(int)(dt*90);
        for(int j=0;j<steps && !d->sleeping;j++){
            float h=dt/steps;
            bool catchFish=t->blocks.byId[d->stack.id].role==RAW_FISH;
            if(catchFish && Submerged(t,d->pos)) d->velocity.y=fminf(.6f,d->velocity.y+6*h);
            else d->velocity.y=fmaxf(-10,d->velocity.y-10*h);
            Vector3 next=d->pos;
            next.x+=d->velocity.x*h; next.z+=d->velocity.z*h;
            if(!Touch(t,next)) d->pos=next;
            next=d->pos;
            next.y+=d->velocity.y*h;
            if(!Touch(t,next)) d->pos=next;
            else if(d->velocity.y>0) d->velocity.y=0;
            else {
                d->pos.y=ceilf((next.y-.08f)/BLOCK)*BLOCK+.08f;
                d->sleeping=true;
            }
        }
    }
}

Footprint FurnitureFootprint(int role,float yaw)
{
    // Table across the view, bed pointing away from the player.
    int dir=((int)roundf(yaw/(PI*.5f))+(role==BED?3:0)+4)%4;
    static const int dx[]={1,0,-1,0},dz[]={0,1,0,-1};
    static const int first[]={BED,BED_S,BED_W,BED_N};
    int a=role==BED?first[dir]:dir%2?TABLE_Z:BENCH;
    int b=a==BENCH?TABLE_END:a+1;
    if(role==BENCH && dir>=2){int tmp=a;a=b;b=tmp;}
    return (Footprint){dx[dir],dz[dir],a,b};
}

bool CanPlace(const Items *it,const Terrain *t,const Player *p,int x,int y,int z)
{
    const Stack *slot=&it->slots[it->selected];
    int role=t->blocks.byId[slot->id].role;
    if(role==BELT || !slot->count || t->blocks.byId[slot->id].itemOnly || !t->blocks.byId[slot->id].name[0]) return false;
    int ground=t->blocks.byId[BlockAt(t,x,y-1,z)].role;
    if((Flower(role) || role==SAPLING) && ((ground!=DIRT && ground!=GRASS) || WaterAt(t,x,y,z))) return false;
    if(role==CACTUS && ((ground!=SAND && ground!=CACTUS) || WaterAt(t,x,y,z))) return false;
    if(CavePart(role)){
        int support=BlockAt(t,x,y+(role==STALACTITE?1:-1),z);
        if(!support || HasParts(t->blocks.byId[support].role) || WaterAt(t,x,y,z)) return false;
    }
    if(role==KELP && (WaterAt(t,x,y,z)!=WATER_SOURCE || !BlockAt(t,x,y-1,z))) return false;
    if(role==STEAM_HEAD || (role==STEAM_ENGINE && (y+1>=HEIGHT || BlockAt(t,x,y+1,z) ||
       WaterAt(t,x,y,z) || WaterAt(t,x,y+1,z)))) return false;
    if(role==DOOR && (y+1>=HEIGHT || BlockAt(t,x,y+1,z) || !BlockAt(t,x,y-1,z))) return false;
    if(DyedBed(role)) role=BED;
    bool pair=role==BENCH || role==BED;
    Footprint plan=FurnitureFootprint(role,p->yaw);
    for(int i=0;i<=(int)pair;i++){
        int a=x+i*plan.dx,b=z+i*plan.dz;
        if((unsigned)a>=SIDE || (unsigned)y>=HEIGHT || (unsigned)b>=SIDE || BlockAt(t,a,y,b)) return false;
        if(pair && (!y || !BlockAt(t,a,y-1,b))) return false;
        if(fabsf((a+.5f)*BLOCK-p->position.x)<BLOCK-.00001f && fabsf((b+.5f)*BLOCK-p->position.z)<BLOCK-.00001f &&
           (y+1+(role==DOOR || role==STEAM_ENGINE))*BLOCK>VisualFeet(p).y && y*BLOCK<p->position.y+BODY_HEIGHT) return false;
    }
    return true;
}

bool Place(Items *it,Landscape *s,Terrain *t,const Player *p,int x,int y,int z)
{
    return PlaceOriented(it,s,t,p,x,y,z,it->slots[it->selected].id);
}

bool PlaceOriented(Items *it,Landscape *s,Terrain *t,const Player *p,int x,int y,int z,int id)
{
    if((unsigned)id>255 || t->blocks.byId[id].drop!=t->blocks.byId[it->slots[it->selected].id].drop ||
       !CanPlace(it,t,p,x,y,z)) return false;
    if(t->blocks.byId[id].role==TORCH){
        int a=t->blocks.byId[id].axis;
        int support=BlockAt(t,x-TorchX(a),y-(a==0),z-TorchZ(a));
        if(!support || HasParts(t->blocks.byId[support].role) || WaterAt(t,x,y,z)) return false;
    }
    Stack *slot=&it->slots[it->selected];
    Vector3 center={(x+.5f)*BLOCK,(y+.5f)*BLOCK,(z+.5f)*BLOCK};
    int role=t->blocks.byId[slot->id].role;
    if(DyedBed(role)) role=BED;
    bool pair=role==BENCH || role==BED;
    Footprint plan=FurnitureFootprint(role,p->yaw);
    if(role==STEAM_ENGINE && (t->blocks.byId[id].role!=role ||
       !SetBlock(s,t,x,y+1,z,MachineId(&t->blocks,STEAM_HEAD,t->blocks.byId[id].axis)))) return false;
    if(role==CHEST || role==DOOR){
        int facing=((int)roundf(p->yaw/(PI*.5f))+4)&3;
        id=OrientedId(&t->blocks,role,facing);
        if(role==DOOR && !SetBlock(s,t,x,y+1,z,OrientedId(&t->blocks,DOOR_TOP,facing))) return false;
    }
    if(pair && !SetBlock(s,t,x+plan.dx,y,z+plan.dz,t->blocks.id[plan.second])) return false;
    if(!SetBlock(s,t,x,y,z,pair?t->blocks.id[plan.first]:id)){
        if(role==DOOR || role==STEAM_ENGINE) SetBlock(s,t,x,y+1,z,AIR);
        if(pair) SetBlock(s,t,x+plan.dx,y,z+plan.dz,AIR);
        return false;
    }
    int pattern=t->blocks.byId[slot->id].role;
    if(DyedBed(pattern)){
        for(int j=0;j<2;j++){
            int u=x+j*plan.dx,v=z+j*plan.dz;
            CellEdit(t,u,y,v)->state=1+pattern-QUILT0;
            s->dirty[u/CHUNK][v/CHUNK]=true;
        }
    }
    if(role==CHEST){
        for(int a=0;a<4;a++){
            int u=x+(a==1)-(a==3),w=z+(a==0)-(a==2);
            int under=t->blocks.byId[BlockAt(t,u,y-1,w)].role;
            Change *funnel=CellEdit(t,u,y,w);
            if(!funnel || t->blocks.byId[funnel->id].role!=FUNNEL || (under!=BELT && under!=SHAFT)) continue;
            int old=t->blocks.byId[funnel->id].axis;
            int support=t->blocks.byId[BlockAt(t,u-(old==1)+(old==3),y,w-(old==0)+(old==2))].role;
            if(support==CHEST || support==BASIN) continue;
            funnel->id=t->cells[u][w][y]=OrientedId(&t->blocks,FUNNEL,a);
            t->revision++;
        }
    }
    if(Decorative(role)){
        Change *part=CellEdit(t,x,y,z);
        if(part) part->state=((int)roundf(-p->yaw/(PI*.5f))+4)&3;
    }
    if(!p->creative && !--slot->count) slot->id=0;
    for(int i=0;i<it->used;i++){
        Drop *d=&it->drops[i];
        if(Vector3DistanceSqr(center,d->pos)<.4f && Touch(t,d->pos)){
            d->pos.y=(y+1)*BLOCK+.08f;
            d->sleeping=false;
        }
    }
    return true;
}

void FellTree(Items *it,Terrain *t,Landscape *s,int x,int y,int z,Vector3 player)
{
    FallingTree *tree=NULL;
    for(int i=0;i<4;i++) if(!it->trees[i].count){tree=&it->trees[i]; break;}
    if(!tree) return;
    tree->pivot=(Vector3){(x+.5f)*BLOCK,y*BLOCK,(z+.5f)*BLOCK};
    Vector3 away=Vector3Subtract(tree->pivot,player);
    away.y=0;
    if(Vector3LengthSqr(away)<.001f) away.z=-1;
    tree->axis=Vector3Normalize((Vector3){away.z,0,-away.x});
    tree->harvested=false;
    tree->speed=.14f;
    tree->down=tree->settle=0;
    tree->length=BLOCK;
    tree->angle=0;
    for(int h=y+1;h<=y+16 && h<HEIGHT;h++)
    for(int i=-4;i<=4;i++) for(int j=-4;j<=4;j++){
        if(i*i+j*j>16) continue;
        int a=x+i,b=z+j,k=BlockAt(t,a,h,b);
        if(k!=t->blocks.id[NEEDLES] && (i || j || k!=t->blocks.id[WOOD])) continue;
        Change *e=CellEdit(t,a,h,b);
        if((e && e->state!=PLANTED_TIMBER && e->state!=PLANTED_CROWN) || tree->count>=640 || !RecordChange(t,a,h,b,AIR)) continue;
        t->cells[a][b][h]=AIR;
        WakeWater(t,a,b);
        tree->length=(h-y+1)*BLOCK;
        tree->part[tree->count++]=(TreePart){{i*BLOCK,(h-y+.5f)*BLOCK,j*BLOCK},k};
    }
    // Coalesce the entire canopy into a single set of dirty chunks.
    for(int a=x-6;a<=x+6;a+=1) for(int b=z-6;b<=z+6;b++)
        if((unsigned)a<SIDE && (unsigned)b<SIDE) s->dirty[a/CHUNK][b/CHUNK]=true;
    s->light.dirty=true;
}

void StepTrees(Items *it,const Terrain *t,float dt)
{
    for(int i=0;i<4;i++){
        FallingTree *tree=&it->trees[i];
        if(!tree->count) continue;
        // The hinge tears free late in the swing. Branches cushion the
        // descent, but only trunk contact starts the rebound.
        int leaves=0;
        for(int j=0;j<tree->count;j++) leaves+=tree->part[j].id==t->blocks.id[NEEDLES];
        int steps=1+(int)(dt*120);
        float h=dt/steps;
        for(int k=0;k<steps;k++){
            if(tree->settle>0){
                tree->settle+=h;
                tree->angle+=tree->speed*h;
                tree->speed+=h*(10-18*tree->speed);
                continue;
            }
            tree->speed+=1.5f*9.81f/tree->length*sinf(tree->angle+.04f)*h;
            tree->angle+=tree->speed*h;
            if(tree->angle>1.12f){
                tree->down+=9.81f*h;
                tree->pivot.y-=tree->down*h;
                tree->angle=fminf(1.59f,tree->angle);
            }
            Quaternion q=QuaternionFromAxisAngle(tree->axis,tree->angle);
            bool hit=false,brush=false;
            for(int j=0;j<tree->count;j++){
                TreePart part=tree->part[j];
                Vector3 pt=Vector3Add(tree->pivot,Vector3RotateByQuaternion(part.offset,q));
                pt.y-=.21f;
                if(!Occupied(t,pt,.19f,.42f)) continue;
                if(part.id==t->blocks.id[WOOD]) hit=true;
                else brush=true;
            }
            if(brush) tree->speed*=expf(-1.7f*h);
            if(hit || tree->pivot.y<0 || (leaves==tree->count && brush)){
                tree->settle=h;
                tree->speed=-fminf(1.0f,.32f*tree->speed);
            }
        }
        if(tree->settle<.175f) continue;
        if(tree->harvested){tree->count=0;continue;}
        Quaternion q=QuaternionFromAxisAngle(tree->axis,tree->angle);
        int quota=GetRandomValue(2,10);
        if(quota>leaves) quota=leaves;
        for(int j=0;j<tree->count;j++){
            TreePart part=tree->part[j];
            if(part.id==t->blocks.id[NEEDLES]){
                if(GetRandomValue(1,leaves--)>quota) continue;
                quota--;
            }
            Vector3 offset=Vector3RotateByQuaternion(part.offset,q);
            Vector3 point=Vector3Add(tree->pivot,offset);
            while(point.y<HEIGHT*BLOCK && Touch(t,point)) point.y+=.12f;
            int before=it->used;
            SpawnDrop(it,part.id,point);
            if(it->used>before){
                Vector3 tangent=Vector3CrossProduct(tree->axis,offset);
                Drop *d=&it->drops[before];
                d->velocity=Vector3Add(d->velocity,Vector3Scale(tangent,.15f*tree->speed));
            }
        }
        tree->count=0;
    }
}

// Batch wood end grain separately from bark and the terrain atlas.
static void DrawBoxPart(const Landscape *s,const BlockDef *b,Vector3 center,Quaternion rotation,Vector3 half,int batch,int fabric)
{
    static const int faces[6][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3}};
    Vector3 v[8];
    // Icons render at the origin before the first world frame.
    Vector3 light={1,1,1};
    if(s->light.flicker>0 && fabric!=32 && fabric!=33) light=ObjectTint(&s->light,center);
    if(s->light.flicker>0 && (b->role==SAND || b->role==GRAVEL) && half.x>.2f){
        // The centre still belongs to a solid collision cell while sliding.
        for(int axis=0;axis<2;axis++) for(int side=-1;side<=1;side+=2){
            Vector3 outside=center;
            if(axis) outside.x+=side*BLOCK; else outside.z+=side*BLOCK;
            light=Vector3Max(light,ObjectTint(&s->light,outside));
        }
    }
    for(int k=0;k<8;k++){
        Vector3 corner={k&1?half.x:-half.x,k&2?half.y:-half.y,k&4?half.z:-half.z};
        v[k]=Vector3Add(center,Vector3RotateByQuaternion(corner,rotation));
    }
    for(int f=0;f<6;f++){
        int tile=b->role==FURNACE?(f==1?16:17):(f==5 || (f==4 && b->role==WOOD)?b->top:b->side);
        int map=tile>=10?6:tile>=8?5:tile==7?4:tile>=5?3:0;
        if(batch>=0 && map!=batch) continue;
        if(batch<0){rlSetTexture(fabric?rlGetTextureIdDefault():s->material.maps[map].texture.id); rlBegin(RL_QUADS);}
        if(map==3) tile-=5;
        if(map==5) tile-=8;
        int tint=f==5?255:f<2?212:164;
        Color color={tint,tint,tint,255};
        if(b->role==ZINC) color=ColorTint(color,(Color){138,222,214,255});
        if(b->role==CRYSTAL_BLOCK) color=ColorTint(color,(Color){80,232,255,255});
        if(b->role==KAPOK) color=ColorTint(color,(Color){212,171,143,255});
        if(b->role==JUNGLE) color=ColorTint(color,(Color){122,199,140,255});
        if(b->role==CANOPY) color=ColorTint(color,(Color){159,255,176,255});
        if(fabric>=50 && fabric<=55) color=ColorTint(color,PigmentColor(fabric-50));
        switch(fabric){
            case 56: color=(Color){tint*.23f,tint*.59f,tint*.17f,255}; break;
            case 40: color=(Color){tint*.91f,tint*.49f,tint*.27f,255}; break;
            case 41: color=(Color){tint*.78f,tint*.84f,tint*.86f,255}; break;
            case 37: color=(Color){tint*.85f,tint*.12f,tint*.05f,255}; break;
            case 32: color=(Color){255,151,32,255}; break;
            case 33: color=(Color){255,235,139,255}; break;
            case 34: color=(Color){tint*.19f,tint*.2f,tint*.23f,255}; break;
            case 30: color=(Color){tint,tint*.95f,tint*.87f,255}; break;
            case 31: color=(Color){tint*.17f,tint*.46f,tint*.49f,255}; break;
        }
        rlColor4ub(color.r*light.x,color.g*light.y,color.b*light.z,255);
        for(int j=0;j<4;j++){
            int k=faces[f][j];
            Vector3 pt=v[k];
            float u=(j==1||j==2)?.96f:.04f,w=j>=2?.96f:.04f;
            if(f<4){
                u=(k&(f<2?1:4))?.94f:.06f;
                w=(k&2)?.06f:.94f;
            }
            if(batch<=-2){
                int seed=-batch-2;
                u=.09f+.20f*(seed%4)+.18f*u;
                w=.09f+.20f*((seed/4)%4)+.18f*w;
            }
            if(map==6){
                int index=tile>=23?tile-23+18:tile-10;
                if(tile>=23 && batch>-2){u=u>.5f?.998f:.002f;w=w>.5f?.998f:.002f;}
                u=(index%3+u)/3; w=(index/3+w)/7;
            }else if(map!=4){u=(tile%2+u)*.5f; if(map==0 || map==5) w=(tile/2+w)*.5f;}
            if(fabric){u=.21f;w=.14f;}
            rlTexCoord2f(u,w);
            rlVertex3f(pt.x,pt.y,pt.z);
        }
        if(batch<0){rlEnd(); rlSetTexture(0);}
    }
}

void FurnitureOutline(Vector3 center,Footprint plan)
{
    for(int half=0;half<2;half++){
        Part parts[6];
        int n=FurnitureParts(half?plan.second:plan.first,parts);
        Vector3 base=Vector3Add(center,(Vector3){half*plan.dx*BLOCK,0,half*plan.dz*BLOCK});
        for(int i=0;i<n;i++)
            DrawCubeWiresV(Vector3Add(base,Vector3Scale(parts[i].offset,BLOCK)),Vector3Scale(parts[i].size,BLOCK),WHITE);
    }
}

void DrawFragment(const Landscape *s,const BlockDef *b,Vector3 pos,float width,int seed,float life)
{
    int fabric=Fleece(b->role)?50+b->role-FLEECE0:b->role==WOOL?30:b->role==TNT?37:0;
    if(Flower(b->role)) fabric=seed%3?50+(b->role-BLOOM0)%6:56;
    if(DyedBed(b->role) && seed%2) fabric=50+b->role-QUILT0;
    Quaternion spin=QuaternionFromEuler(life*9,seed+life*6,life*5);
    DrawBoxPart(s,b,pos,spin,(Vector3){width*.5f,width*.36f,width*.44f},-2-seed,fabric);
}

void DrawItemBlock(const Landscape *s,const BlockDef *b,Vector3 center,Quaternion rotation,float half,int batch)
{
    if(DyedBed(b->role) || Fleece(b->role)){
        int dye=50+(b->role-BLOOM0)%6;
        if(Fleece(b->role)) DrawBoxPart(s,b,center,rotation,(Vector3){half,half,half},batch,dye);
        else for(int side=0;side<2;side++){
            Part parts[6];
            int n=FurnitureParts(side?BED_HEAD:BED,parts);
            for(int j=0;j<n;j++){
                Vector3 offset=parts[j].offset;
                offset.x+=side?.5f:-.5f;
                Vector3 pos=Vector3Add(center,Vector3RotateByQuaternion(Vector3Scale(offset,half),rotation));
                DrawBoxPart(s,b,pos,rotation,Vector3Scale(parts[j].size,half*.5f),batch,parts[j].fabric==31?dye:parts[j].fabric);
            }
        }
        return;
    }
    if(b->role==OIL_PAIL){ DrawHandcraft(s,OIL_PAIL,center,rotation,half);return; }
    if((b->role>=BLOOM0 && b->role<=BULB) || b->role==FERN || b->role==CORAL || IsEgg(b->role) || b->role==SAPLING || b->role==TORCH || Decorative(b->role) || CavePart(b->role) || IsMachine(b->role) || IsFixture(b->role) || b->role==WRENCH || b->role==KELP || b->role==DRIED_KELP || b->role==FURNACE || b->role==COPPER_PLATE || b->role==IRON_PLATE){
        DrawMachineItem(s,b->role,center,rotation,half);
        return;
    }
    if(b->role==RAW_FISH || b->role==COOKED_FISH || b->role==LIGHTER || b->role==FLINT || b->role==BUCKET || b->role==WATER_BUCKET || b->role==LAVA_BUCKET){
        DrawHandcraft(s,b->role,center,rotation,half);
        return;
    }
    if(!HasParts(b->role) && b->role!=TNT){
        DrawBoxPart(s,b,center,rotation,(Vector3){half,half,half},batch,b->role==WOOL?30:0);
        return;
    }
    int halves=IsBed(b->role)||IsTable(b->role)?2:1;
    for(int side=0;side<halves;side++){
        Part parts[6];
        int n=FurnitureParts(side?(b->role==BED?BED_HEAD:TABLE_END):b->role,parts);
        for(int i=0;i<n;i++){
            Vector3 offset=parts[i].offset;
            if(halves==2) offset.x+=side?.5f:-.5f;
            Vector3 pos=Vector3Add(center,Vector3RotateByQuaternion(Vector3Scale(offset,2*half),rotation));
            DrawBoxPart(s,b,pos,rotation,Vector3Scale(parts[i].size,half),batch,parts[i].fabric);
        }
    }
}

void DrawDrops(const Items *it,const Terrain *t,const Landscape *s,Vector3 eye)
{
    for(int i=0;i<it->used;i++){
        const Drop *d=&it->drops[i];
        const BlockDef *b=&t->blocks.byId[d->stack.id];
        if(d->stack.id<55 && s->gear[d->stack.id].meshCount){
            if(Vector3DistanceSqr(eye,d->pos)<625){
                Vector3 tint=ObjectTint(&s->light,d->pos);
                SetShaderValue(s->gearShader,GetShaderLocation(s->gearShader,"objectTint"),&tint,SHADER_UNIFORM_VEC3);
                DrawModel(s->gear[d->stack.id],d->pos,1,WHITE);
            }
            continue;
        }
        if(d->sleeping && (b->role==COPPER_PLATE || b->role==IRON_PLATE)){
            Vector3 floor=d->pos;
            floor.y-=.067f;
            if(Vector3DistanceSqr(eye,d->pos)<625)
                DrawItemBlock(s,b,floor,QuaternionIdentity(),.18f,-1);
            continue;
        }
        if((CustomItem(b->role)) && Vector3DistanceSqr(eye,d->pos)<625)
            DrawItemBlock(s,b,d->pos,QuaternionFromEuler(0,d->age*1.8f,0),.076f,-1);
    }
    for(int i=0;i<t->fallCount;i++){
        const FallingBlock *f=t->falls+i;
        Vector3 pt={(f->x-t->ox+.5f)*BLOCK,(f->y+.5f)*BLOCK-f->offset,(f->z-t->oz+.5f)*BLOCK};
        if(Vector3DistanceSqr(pt,eye)>36*36) continue;
        float tilt=.043f*sinf(PI*f->offset/BLOCK);
        DrawItemBlock(s,t->blocks.byId+f->id,pt,QuaternionFromEuler(tilt,0,-tilt),BLOCK*.5f,-1);
    }
    const int maps[]={0,3,4,5,6};
    for(int pass=0;pass<5;pass++){
        int map=maps[pass];
        rlSetTexture(s->material.maps[map].texture.id);
        rlBegin(RL_QUADS);
        for(int i=0;i<it->used;i++){
            const Drop *d=&it->drops[i];
            if(d->stack.id<55 && s->gear[d->stack.id].meshCount) continue;
            const BlockDef *b=&t->blocks.byId[d->stack.id];
            if(CustomItem(b->role)) continue;
            if((b->top>=5)!=(map!=0) || (map==4 && b->top!=7) || Vector3DistanceSqr(eye,d->pos)>25*25) continue;
            DrawItemBlock(s,b,d->pos,QuaternionFromEuler(0,d->age*1.8f,0),.076f,map);
        }
        if(map==3 || map==4) for(int i=0;i<4;i++){
            const FallingTree *tree=&it->trees[i];
            if(!tree->count) continue;
            Quaternion q=QuaternionFromAxisAngle(tree->axis,tree->angle);
            for(int j=0;j<tree->count;j++){
                TreePart part=tree->part[j];
                const BlockDef *b=&t->blocks.byId[part.id];
                if(map==4 && b->top!=7) continue;
                Vector3 point=Vector3Add(tree->pivot,Vector3RotateByQuaternion(part.offset,q));
                DrawItemBlock(s,b,point,q,BLOCK*.5f,map);
            }
        }
        rlEnd();
        rlSetTexture(0);
    }
}
