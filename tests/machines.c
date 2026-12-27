#include "persistence/session.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if(!(test)){fprintf(stderr,"line %d: %s\n",__LINE__,#test);return 1;} } while(0)

static RelayGame g;
static Terrain *t=&g.terrain;
static Machines *m=&g.machines;
static Player *player=&g.player;

static bool Put(int x,int y,int z,int role,int axis)
{
    return EditBlock(&g.landscape,t,x,y,z,role==AIR?0:MachineId(&t->blocks,role,axis));
}

static void Flow(int ticks)
{
    for(int i=0;i<ticks;i++){
        StepWater(t,.1f);
        StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.1f);
    }
}

int main(void)
{
    CHECK(GenerateTerrain(t,63));
    SpawnPlayer(&g);
    const BlockFactory *f=&t->blocks;
    BlockPos bowl={80,60,80},mix={80,62,80};
    CHECK(Put(80,60,80,BASIN,0));
    Items kit={0};
    kit.slots[0]=ItemStack(f->id[MIXER],1);
    MachinePlan above=PlanMachine(&kit,t,player,bowl,(BlockPos){80,61,80},(Vector3){0},(Vector3){0,-1,.2f});
    CHECK(above.valid && above.pos.y==62 && above.id==MachineId(f,MIXER,2));
    for(int i=1;i<=2;i++){
        int id=f->id[i==1?WATER_BUCKET:LAVA_BUCKET];
        kit.slots[0]=ItemStack(id,1);
        CHECK(BasinBucket(t,bowl,&kit) && kit.slots[0].id==f->id[BUCKET]);
        CHECK(CellEdit(t,80,60,80)->state==i);
        kit.slots[0].id=f->id[WATER_BUCKET];
        CHECK(!BasinBucket(t,bowl,&kit) && CellEdit(t,80,60,80)->state==i);
        kit.slots[0].id=f->id[BUCKET];
        CHECK(BasinBucket(t,bowl,&kit) && kit.slots[0].id==id);
    }
    CHECK(Put(80,62,80,MIXER,2) && Put(81,62,80,COG,2) && Put(81,62,79,MOTOR,2));
    CellEdit(t,81,62,79)->state=MOTOR_OFFSET+32;
    Flow(7);
    CHECK(MachineAt(m,mix) && MachineAt(m,mix)->rpm==-32 && MachineAt(m,mix)->motion>.99f);
    CHECK(Put(81,62,80,AIR,0));
    Flow(6);
    CHECK(!MachineAt(m,mix)->rpm && MachineAt(m,mix)->motion==0);
    CHECK(Put(80,62,80,AIR,0) && Put(80,60,80,AIR,0) && Put(81,62,79,AIR,0));
    int iron[9]={0,0,0,0,28,0,0,28};
    int r=MatchRecipe(iron,f);
    CHECK(r>=0 && Product(f,recipes+r)==f->id[SHAFT]);
    iron[7]=0;iron[5]=28;
    CHECK(MatchRecipe(iron,f)<0);
    int grid[9]={f->id[PLANK],0,0,0,0,0,0,0,f->id[SHAFT]};
    r=MatchRecipe(grid,f);
    CHECK(r>=0 && Product(f,recipes+r)==f->id[COG]);
    grid[4]=f->id[PLANK];
    r=MatchRecipe(grid,f);
    CHECK(r>=0 && Product(f,recipes+r)==f->id[LARGE_COG]);
    BlockPos anchor={90,60,90},front={90,60,91};
    g.items.slots[0]=ItemStack(f->id[SHAFT],3);
    for(int k=0;k<3;k++){
        MachinePlan plan=PlanMachine(&g.items,t,player,anchor,front,(Vector3){0},
                                    (Vector3){k==0,k==1,k==2});
        CHECK(plan.valid && f->byId[plan.id].axis==k && f->byId[plan.id].drop==f->id[SHAFT]);
    }
    CHECK(Put(90,60,90,PRESS,2));
    MachinePlan socket=PlanMachine(&g.items,t,player,anchor,front,(Vector3){0},(Vector3){1,0,.15f});
    CHECK(socket.valid && socket.id==MachineId(f,SHAFT,2));
    CHECK(Put(90,60,90,AIR,0));
    CHECK(Put(90,60,90,COG,2));
    g.items.slots[0]=ItemStack(f->id[LARGE_COG],1);
    MachinePlan plan=PlanMachine(&g.items,t,player,anchor,front,
                                 (Vector3){90.8f*BLOCK,60.9f*BLOCK,91*BLOCK},(Vector3){0,0,-1});
    CHECK(plan.valid && plan.pos.x==91 && plan.pos.y==61 && plan.pos.z==90);
    CHECK(Put(91,61,90,LARGE_COG,2));
    CHECK(Put(91,61,91,CRANK,2));
    BlockPos handle={91,61,91};
    float hunger=player->hunger;
    StepMachines(m,t,player,&g.items,&g.life.audio,&handle,.1f);
    CHECK(MachineAt(m,anchor)->rpm==-32 && player->hunger<hunger);
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.1f);
    CHECK(!MachineAt(m,anchor)->rpm);
    CHECK(Put(91,61,92,SHAFT,2));
    hunger=player->hunger;
    StepMachines(m,t,player,&g.items,&g.life.audio,&handle,.1f);
    CHECK(MachineAt(m,anchor)->stalled && !MachineAt(m,anchor)->rpm && player->hunger==hunger);
    CHECK(Put(91,61,92,AIR,0));
    StepMachines(m,t,player,&g.items,&g.life.audio,&handle,.1f);
    CHECK(MachineAt(m,anchor)->rpm==-32);

    Items bucket={0};
    bucket.slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    for(int radius=1;radius<=2;radius++){
        int x=100+radius*8;
        BlockPos wheel={x,60,96},shaft={x,60,97};
        CHECK(Put(x,60,96,radius==1?WHEEL:LARGE_WHEEL,2));
        CHECK(Put(x,60,97,SHAFT,2));
        Flow(2);
        CHECK(!MachineAt(m,wheel)->rpm);
        CHECK(UseBucket(&bucket,t,x+radius,60,96));
        Flow(2);
        CHECK(!MachineAt(m,wheel)->rpm); // adjacent stationary source
        CHECK(UseBucket(&bucket,t,x+radius,60,96));
        for(int side=-1;side<=1;side+=2){
            CHECK(UseBucket(&bucket,t,x+side*radius,63,96));
            Flow(6);
            CHECK(MachineAt(m,shaft)->rpm==-side*8/radius);
            CHECK(MachineAt(m,wheel)->capacity==320*radius);
            CHECK(UseBucket(&bucket,t,x+side*radius,63,96));
            Flow(6);
            CHECK(!MachineAt(m,shaft)->rpm);
        }
    }
    CHECK(Put(90,62,94,SHAFT,1));
    CHECK(Put(90,63,94,CRANK,4));
    CHECK(Put(80,60,80,BASIN,0) && Put(80,62,80,MIXER,2));
    CHECK(BasinBucket(t,bowl,&kit) && kit.slots[0].id==f->id[BUCKET]);
    CHECK(SaveWorld(&g,"build/kinetic-roundtrip.dat"));
    FreeMachines(m);
    CHECK(RestoreWorld(&g,"build/kinetic-roundtrip.dat"));
    CHECK(BlockAt(t,80,62,80)==MachineId(f,MIXER,2));
    CHECK(CellEdit(t,80,60,80) && CellEdit(t,80,60,80)->state==2);
    CHECK(BasinBucket(t,bowl,&kit) && kit.slots[0].id==f->id[LAVA_BUCKET]);
    CHECK(f->byId[BlockAt(t,90,62,94)].axis==1 && f->byId[BlockAt(t,90,63,94)].axis==4);
    StepMachines(m,t,player,&g.items,&g.life.audio,&handle,.1f);
    CHECK(MachineAt(m,anchor)->rpm==-32);
    t->ox+=CHUNK;
    GenerateRegion(t);
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.1f);
    CHECK(!MachineAt(m,anchor) && MachineAt(m,(BlockPos){90-CHUNK,60,90}));
    FreeMachines(m);
    FreeTerrain(t);
    memset(t,0,sizeof *t);
    CHECK(LoadBlocks(&t->blocks,"assets/blocks.json"));
    CHECK(Smelt(f,f->id[SAND])==f->id[GLASS]);
    CHECK(Put(20,20,20,MOTOR,0) && Put(21,20,20,COG,0));
    CHECK(Put(22,20,20,PUMP,0) && Put(23,20,20,PRESS,0));
    CHECK(Put(22,20,19,PIPE,0) && Put(22,20,21,PIPE,0));
    t->water[22][18][20]=WATER_SOURCE;
    for(int i=0;i<3;i++) for(int j=0;j<3;j++) CHECK(Put(22+i,20,22+j,TANK,0));
    CHECK(Put(25,20,22,TANK,0));
    Change *press=CellEdit(t,23,20,20);
    BlockPos pressPos={23,20,20};
    CHECK(Put(23,18,20,STONE,0));
    CHECK(PressBed(t,pressPos));
    g.items=(Items){0};
    g.items.slots[0]=ItemStack(27,1);
    CHECK(UsePress(t,pressPos,&g.items,false));
    CHECK(!g.items.slots[0].count && g.items.used==1 && g.items.drops[0].sleeping);
    LoadAcoustics(&g.life.audio);
    CHECK(g.life.audio.clips[PRESS_BONK].samples);
    player->position=(Vector3){12,9.5f,11};
    for(int i=0;i<50;i++) StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.1f);
    const Machine *tank=MachineAt(m,(BlockPos){22,20,22});
    CHECK(tank && tank->limit==9000 && fabsf(tank->total-320)<.1f);
    CHECK(MachineAt(m,(BlockPos){25,20,22})->limit==1000);
    CHECK(press->state==0 && g.items.used==1);
    CHECK(g.items.drops[0].stack.id==f->id[COPPER_PLATE] && g.items.drops[0].stack.count==1);
    CHECK(g.life.audio.voices[0].clip==g.life.audio.clips+PRESS_BONK && !g.life.audio.voices[1].clip);
    CHECK(UsePress(t,pressPos,&g.items,false) && !g.items.used);
    CHECK(g.items.slots[0].id==f->id[COPPER_PLATE]);
    Items buckets={0};
    buckets.slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    CHECK(TankBucket(m,t,(BlockPos){22,20,22},&buckets,false));
    CHECK(fabsf(tank->total-1320)<.1f && buckets.slots[0].id==f->id[BUCKET]);
    CHECK(TankBucket(m,t,(BlockPos){24,20,24},&buckets,false));
    CHECK(buckets.slots[0].id==f->id[WATER_BUCKET] && fabsf(tank->total-320)<.1f);
    buckets.slots[0]=ItemStack(f->id[BUCKET],1);
    CHECK(!TankBucket(m,t,(BlockPos){24,20,24},&buckets,true));
    CHECK(Put(22,20,21,AIR,0));
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.5f);
    CHECK(fabsf(MachineAt(m,(BlockPos){22,20,22})->total-320)<.1f);
    CHECK(Put(22,20,21,PIPE,0));
    CHECK(Put(21,20,20,AIR,0));
    // Stopped, obstructed or ineligible inputs must not produce sheets.
    Vector3 bedPoint={23.5f*BLOCK,19*BLOCK+.08f,20.5f*BLOCK};
    g.items.drops[0]=(Drop){.pos=bedPoint,.stack={29,1},.sleeping=true};
    g.items.drops[1]=(Drop){.pos=Vector3Add(bedPoint,(Vector3){BLOCK,0,0}),.stack={27,1},.sleeping=true};
    g.items.drops[2]=(Drop){.pos=bedPoint,.stack={28,2},.sleeping=true};
    g.items.used=3;
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,1);
    CHECK(fabsf(MachineAt(m,(BlockPos){22,20,22})->total-320)<.1f);
    CHECK(!press->state && g.items.drops[2].stack.count==2);
    CHECK(Put(21,20,20,COG,0));
    t->water[22][18][20]=0;
    CellEdit(t,20,20,20)->state=4;
    CHECK(Put(23,19,20,STONE,0) && !PressBed(t,pressPos));
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.3f);
    CHECK(!press->state && g.items.drops[2].stack.count==2);
    CHECK(Put(23,19,20,AIR,0));
    g.items.drops[2].sleeping=false;
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.3f);
    CHECK(!press->state && !g.life.audio.voices[1].clip);
    g.items.drops[2].sleeping=true;
    // Exactly one turn regardless of the current phase.
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,60.f/256);
    CHECK(MachineAt(m,pressPos)->rpm==256);
    CHECK(g.items.drops[2].stack.count==1 && g.items.used==4);
    for(int i=0;i<32;i++) StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.016f);
    CHECK(!press->state && g.items.used==3 && g.items.drops[2].stack.id==f->id[IRON_PLATE]);
    CHECK(g.items.drops[2].stack.count==2 && g.items.drops[0].stack.id==29 && g.items.drops[1].stack.id==27);
    CHECK(g.life.audio.voices[2].clip && !g.life.audio.voices[3].clip);
    // Old saved contents wait safely if the world drop pool is full.
    press->state=3;
    g.items.used=DROP_LIMIT;
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.05f);
    CHECK(press->state==3 && g.items.drops[0].stack.id==29);
    g.items.used=0;
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.05f);
    CHECK(!press->state && g.items.used==1 && g.items.drops[0].stack.id==f->id[COPPER_PLATE]);
    // Empty press follows a complete shaft turn. No material, no impact sound.
    g.items.used=0;
    const Machine *empty=MachineAt(m,pressPos);
    float startDepth=PressStroke(empty);
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,30.f/256);
    CHECK(fabsf(PressStroke(empty)+startDepth-1)<.0001f);
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,30.f/256);
    CHECK(fabsf(PressStroke(empty)-startDepth)<.0001f);
    CHECK(!g.items.used && !g.life.audio.voices[3].clip);
    // A reverse crank works without a floor. Stopping must freeze mid-stroke.
    BlockPos reverse={41,30,40},crank={40,30,40};
    CHECK(Put(40,30,40,CRANK,3) && Put(41,30,40,PRESS,0));
    StepMachines(m,t,player,&g.items,&g.life.audio,&crank,15.f/16);
    const Machine *back=MachineAt(m,reverse);
    CHECK(back && back->rpm==-16 && fabsf(PressStroke(back)-.5f)<.0001f);
    StepMachines(m,t,player,&g.items,&g.life.audio,NULL,.5f);
    CHECK(!back->rpm && fabsf(PressStroke(back)-.5f)<.0001f);
    StepMachines(m,t,player,&g.items,&g.life.audio,&crank,15.f/16);
    CHECK(PressStroke(back)>.999f && !g.items.used);
    CHECK(Put(41,28,40,STONE,0));
    g.items.slots[0]=ItemStack(28,1);
    CHECK(UsePress(t,reverse,&g.items,false));
    StepMachines(m,t,player,&g.items,&g.life.audio,&crank,30.f/16);
    CHECK(g.items.used==1 && g.items.drops[0].stack.id==28);
    StepMachines(m,t,player,&g.items,&g.life.audio,&crank,30.f/16);
    CHECK(g.items.used==1 && g.items.drops[0].stack.id==f->id[IRON_PLATE]);
    FreeAcoustics(&g.life.audio);
    g.items=(Items){0};
    CHECK(fabsf(MachineAt(m,(BlockPos){22,20,22})->total-320)<.1f);
    FreeMachines(m);
    FreeTerrain(t);
    // A walking player should not initiate a chase. A real strike still startles.
    memset(t,0,sizeof *t);
    CHECK(LoadBlocks(&t->blocks,"assets/blocks.json"));
    for(int x=80;x<110;x++) for(int z=80;z<110;z++) t->cells[x][z][0]=f->id[GRASS];
    player->position=(Vector3){48,BLOCK,49};
    player->movement=1;
    player->yaw=0;
    Animal *a=&g.life.animals[0];
    *a=(Animal){.hp=1,.pos={48,BLOCK,48},.moving=true,.yaw=1};
    for(int i=1;i<HERD;i++) g.life.animals[i].rest=100;
    Vector3 start=a->pos;
    for(int k=0;k<50;k++){
        player->position.z-=.008f;
        StepLife(&g.life,player,Vector3Zero(),.016f);
    }
    CHECK(!a->moving && !a->startle && Vector3DistanceSqr(a->pos,start)<.00001f);
    CHECK(HitAnimal(&g.life,&g.items,player,(Vector3){48,1,49.6f},(Vector3){0,0,-1},3,true));
    StepLife(&g.life,player,Vector3Zero(),.016f);
    CHECK(a->startle>0 && a->moving && a->pos.z<start.z);
    return 0;
}
