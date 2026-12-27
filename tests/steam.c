#include "persistence/session.h"
#include "ui/inventory.h"
#include "raymath.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do{ if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} }while(0)

static RelayGame game;
static Terrain *t=&game.terrain;
static Machines *m=&game.machines;
static Items *it=&game.items;
static Player *p=&game.player;
static const Machine *At(int x,int y,int z){ return MachineAt(m,(BlockPos){x,y,z}); }
static bool Put(int x,int y,int z,int role,int axis)
{
    return EditBlock(&game.landscape,t,x,y,z,MachineId(&t->blocks,role,axis));
}
static void Tick(int n)
{
    for(int j=0;j<n;j++){
        StepMachines(m,t,p,it,&game.life.audio,NULL,.05f);
        StepSteam(&game,.05f);
    }
}
static void Aim(int x,int y,int z,Controls input)
{
    p->position=(Vector3){(x+.5f)*BLOCK,(y+.5f)*BLOCK-.707f,(z+3.25f)*BLOCK};
    p->firstPerson=true;
    p->carried=it->slots[0].id;
    Vector3 eye=p->position;
    eye.y+=.707f;
    Camera3D cam={eye,Vector3Add(eye,(Vector3){0,0,-1}),{0,1,0},56,CAMERA_PERSPECTIVE};
    Mine(&game.mining,m,t,&game.landscape,p,cam,it,&game.life,input,.016f);
}
int main(void)
{
    CHECK(GenerateTerrain(t,63));
    SpawnPlayer(&game);
    BlockFactory *f=&t->blocks;
    const char *legacy=getenv("RELAY_CHECK_SAVE");
    if(legacy && getenv("RELAY_CHECK_BAG")){
        CHECK(RestoreWorld(&game,legacy));
        CHECK(ReadPockets(&game,getenv("RELAY_CHECK_BAG")));
        puts("Existing world and inventory loaded read-only");
        FreeTerrain(t);
        FreeKilns(it);
        return 0;
    }
    p->creative=true;
    CHECK(Put(60,60,60,MOTOR,0) && Put(61,60,60,SHAFT,0));
    Tick(1);
    CHECK(At(61,60,60)->rpm==16);
    it->slots[0]=ItemStack(f->id[MOTOR],1);
    Aim(60,60,60,(Controls){.place=true});
    CHECK(game.mining.motorPanel && !BlockAt(t,60,60,61));
    CHECK(!SetMotorSpeed(&game,-1) && !SetMotorSpeed(&game,513));
    int speeds[]={0,1,2,4,127,256,511,512};
    for(unsigned i=0;i<sizeof speeds/sizeof speeds[0];i++){
        CHECK(SetMotorSpeed(&game,speeds[i]));
        Tick(2);
        CHECK(At(61,60,60)->rpm==speeds[i]);
    }
    game.mining.motorPanel=false;
    // Six faces connect, even beyond the old tank footprint. Glass tanks stay separate.
    for(int x=68;x<=72;x++) CHECK(Put(x,60,70,BOILER,0));
    CHECK(Put(70,61,70,BOILER,0) && Put(70,59,70,BOILER,0));
    CHECK(Put(70,60,69,BOILER,0) && Put(70,60,71,BOILER,0));
    CHECK(Put(73,60,70,TANK,0));
    Tick(1);
    CHECK(At(70,60,70)->limit==9000 && At(70,60,70)->links==63 && At(73,60,70)->limit==1000);
    it->slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    CHECK(TankBucket(m,t,(BlockPos){72,60,70},it,false));
    CHECK(it->slots[0].id==f->id[BUCKET] && At(70,59,70)->edit->state==1000);
    CHECK(TankBucket(m,t,(BlockPos){68,60,70},it,false) && it->slots[0].id==f->id[WATER_BUCKET]);
    CHECK(TankBucket(m,t,(BlockPos){70,60,71},it,true));
    CHECK(Put(70,60,70,AIR,0));
    Tick(1);
    CHECK(At(70,59,70)->total==1000 && At(69,60,70)->total==0);
    // Pump water from a real source through a pipe into a boiler.
    CHECK(Put(81,60,80,BOILER,0) && Put(81,60,81,PIPE,0) && Put(81,60,82,PUMP,0));
    CHECK(Put(80,60,82,MOTOR,0));
    t->water[81][83][60]=WATER_SOURCE;
    Tick(20);
    CHECK(At(81,60,80)->total>60 && At(81,60,80)->total<66);
    CHECK(At(81,60,82)->intake==4 && At(81,60,82)->discharge==5 && At(81,60,82)->flowing);
    // Reverse the actual pump, then restore the original supply to the boiler.
    it->slots[0]=ItemStack(f->id[WRENCH],1);
    Aim(81,60,82,(Controls){.place=true});
    Tick(2);
    CHECK(At(81,60,82)->intake==5 && At(81,60,82)->discharge==4 && !At(81,60,82)->flowing);
    Aim(81,60,82,(Controls){.place=true});
    Tick(2);
    CHECK(At(81,60,82)->discharge==5 && At(81,60,82)->flowing);
    // Top clearance, player collision, rollback and the real placement path.
    CHECK(Put(90,60,90,BOILER,0) && Put(90,59,90,LAVA,0) && Put(90,62,90,STONE,0));
    it->slots[0]=ItemStack(f->id[STEAM_ENGINE],1);
    p->creative=false;
    CHECK(!Place(it,&game.landscape,t,p,90,61,90) && !BlockAt(t,90,61,90));
    CHECK(Put(90,62,90,AIR,0));
    CHECK(!CanPlace(it,t,p,90,HEIGHT-1,90));
    p->position=(Vector3){90.5f*BLOCK,62.1f*BLOCK,90.5f*BLOCK};
    CHECK(!CanPlace(it,t,p,90,61,90));
    p->position=t->spawn;
    CHECK(PlaceOriented(it,&game.landscape,t,p,90,61,90,MachineId(f,STEAM_ENGINE,2)));
    CHECK(!it->slots[0].count && BlockAt(t,90,62,90)==MachineId(f,STEAM_HEAD,2));
    CHECK(Put(90,62,89,SHAFT,2));
    Tick(80);
    CHECK(At(90,62,89)->rpm==0 && At(90,60,90)->edit->pressure==0);
    it->slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    CHECK(TankBucket(m,t,(BlockPos){90,60,90},it,false));
    CHECK(it->slots[0].id==f->id[BUCKET]);
    it->slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    CHECK(!TankBucket(m,t,(BlockPos){90,60,90},it,true));
    Tick(80);
    CHECK(At(90,62,89)->rpm==0 && At(90,60,90)->edit->temperature>50);
    Tick(120);
    const Machine *boiler=At(90,60,90),*shaft=At(90,62,89);
    CHECK(boiler->vents==1 && boiler->total<1000 && boiler->edit->temperature==100);
    CHECK(shaft->rpm>100 && shaft->capacity>shaft->load && shaft->angle!=0);
    float full=shaft->rpm;
    boiler->edit->state=100;
    Tick(40);
    CHECK(shaft->rpm>0 && shaft->rpm<full);
    CHECK(SaveWorld(&game,"build/steam-test.dat"));
    float bar=boiler->edit->pressure,water=boiler->edit->state;
    CHECK(RestoreWorld(&game,"build/steam-test.dat"));
    CHECK(CellEdit(t,90,60,90)->pressure==bar && CellEdit(t,90,60,90)->state==water);
    Tick(1);
    CHECK(At(61,60,60)->rpm==512 && At(90,62,89)->rpm>0);
    CHECK(At(90,60,90)->edit->temperature==100);
    // Compare a torch with a lava source under identical water loads.
    CHECK(Put(110,65,110,BOILER,0) && Put(110,64,110,TORCH,0));
    CHECK(Put(115,65,110,BOILER,0) && Put(115,64,110,LAVA,0));
    CellEdit(t,110,65,110)->state=CellEdit(t,115,65,110)->state=1000;
    Tick(40);
    float warm=At(110,65,110)->edit->temperature;
    CHECK(warm>20 && At(115,65,110)->edit->temperature>warm);
    CHECK(Put(110,64,110,AIR,0) && Put(115,64,110,AIR,0));
    CHECK(Put(90,59,90,AIR,0));
    Tick(40);
    CHECK(At(90,62,89)->rpm==0 && At(90,60,90)->edit->pressure==0);
    p->creative=true;
    Aim(90,62,90,(Controls){.click=true});
    CHECK(!BlockAt(t,90,62,90) && !BlockAt(t,90,61,90));
    // A sealed vessel warns first. A late outlet relieves pressure.
    CHECK(Put(90,59,90,LAVA,0));
    CellEdit(t,90,60,90)->state=1000;
    Tick(204);
    CHECK(game.steam.warning>=5 && game.steam.warning<8);
    CHECK(Put(91,60,90,STEAM_ENGINE,0) && Put(91,61,90,STEAM_HEAD,0));
    Tick(30);
    CHECK(game.steam.warning==0 && At(90,60,90)->edit->pressure<4);
    Aim(91,60,90,(Controls){.click=true});
    CHECK(!BlockAt(t,91,61,90) && !BlockAt(t,91,60,90));
    CHECK(Put(91,60,90,CHEST,0));
    p->creative=false;
    p->health=1;
    Tick(180);
    CHECK(!BlockAt(t,90,60,90) && game.steam.cursor==1 && p->health<1);
    CHECK(BlockAt(t,91,60,90)==f->id[CHEST]);
    Tick(80);
    CHECK(!game.steam.blasts[0].size && game.steam.warning==0);

    // A crank is just strong enough for a single heater and a shaft.
    CHECK(CatalogGroup(f,f->id[HEATER])==33);
    CHECK(HeaterOutput(0)==0 && HeaterOutput(16)==HeaterOutput(-16));
    CHECK(HeaterOutput(16)<HeaterOutput(32) && HeaterOutput(32)==HeaterOutput(512));
    it->selected=0;
    it->slots[0]=ItemStack(f->id[HEATER],1);
    CHECK(Put(125,60,130,SHAFT,2));
    MachinePlan plate=PlanMachine(it,t,p,(BlockPos){125,60,130},(BlockPos){125,60,131},
                                  (Vector3){0},(Vector3){1,0,0});
    CHECK(plate.valid && plate.id==MachineId(f,HEATER,2));
    CHECK(PlaceOriented(it,&game.landscape,t,p,125,60,131,plate.id) && !it->slots[0].count);
    CHECK(Put(125,60,129,CRANK,2));
    BlockPos handle={125,60,129};
    StepMachines(m,t,p,it,&game.life.audio,&handle,.05f);
    CHECK(At(125,60,131)->rpm==16 && At(125,60,131)->load==128);
    CHECK(Put(125,60,132,HEATER,2));
    StepMachines(m,t,p,it,&game.life.audio,&handle,.05f);
    CHECK(At(125,60,131)->stalled && At(125,60,131)->rpm==0);
    // All rigs start cold. The last pair has one unpowered plate at right
    // angles so its extra casing cannot be mistaken for an active contact.
    for(int i=0;i<5;i++){
        int z=140+4*i, cells=i==3?1:i==4?2:i+1;
        CHECK(Put(139,60,z,MOTOR,0));
        CellEdit(t,139,60,z)->state=MOTOR_OFFSET+(i==0?32:i==3?16:512);
        for(int j=0;j<cells;j++){
            CHECK(Put(140+j,60,z,HEATER,i==4 && j?2:0) && Put(140+j,61,z,BOILER,0));
            CellEdit(t,140+j,61,z)->state=1000;
        }
        CHECK(Put(140,62,z,STEAM_ENGINE,2) && Put(140,63,z,STEAM_HEAD,2));
        CHECK(Put(140,63,z+1,SHAFT,2));
    }
    // Three intermeshed gears drive nine heaters under a full 3x3x2 vessel.
    CHECK(Put(160,60,138,MOTOR,2));
    CellEdit(t,160,60,138)->state=MOTOR_OFFSET+512;
    for(int x=160;x<163;x++){
        CHECK(Put(x,60,139,COG,2));
        for(int z=140;z<143;z++){
            CHECK(Put(x,60,z,HEATER,2));
            for(int y=61;y<=62;y++){
                CHECK(Put(x,y,z,BOILER,0));
                CellEdit(t,x,y,z)->state=1000;
            }
        }
    }
    CHECK(Put(161,63,141,STEAM_ENGINE,0) && Put(161,64,141,STEAM_HEAD,0));
    CHECK(Put(162,64,141,SHAFT,0));
    Tick(480);
    CHECK(At(140,61,140)->edit->temperature<100 && At(140,61,140)->edit->temperature>96);
    CHECK(At(140,61,152)->edit->temperature<75);
    CHECK(At(140,61,144)->activeHeaters==2 && At(140,61,156)->activeHeaters==1);
    CHECK(At(140,61,144)->edit->temperature>At(140,61,156)->edit->temperature+20);
    CHECK(At(161,62,141)->activeHeaters==9 && At(161,60,141)->rpm==-512);
    Tick(180);
    float single=At(140,63,141)->rpm,pair=At(140,63,145)->rpm,trio=At(140,63,149)->rpm;
    CHECK(single==32 && At(140,61,140)->total<1000);
    CHECK(At(140,63,141)->capacity<HEATER_LOAD*single);
    CHECK(single<pair && pair<single*1.2f && pair<trio && trio<=single*1.35f);
    CHECK(At(140,63,153)->rpm==0 && At(140,63,157)->rpm==0);
    CHECK(SaveWorld(&game,"build/heater-test.dat"));
    CHECK(RestoreWorld(&game,"build/heater-test.dat"));
    Tick(1);
    CHECK(At(125,60,131)->axis==2 && At(140,63,141)->rpm==single);
    CHECK(At(161,62,141)->activeHeaters==9);
    Tick(840);
    CHECK(At(140,63,153)->rpm>0 && At(140,63,153)->rpm<At(140,63,141)->rpm);
    CHECK(At(140,63,157)->rpm>0 && At(140,63,157)->rpm<At(140,63,145)->rpm);
    const Machine *large=At(161,62,141),*output=At(162,64,141);
    CHECK(large->edit->temperature==100 && large->total<18000 && large->flowing);
    CHECK(output->rpm>trio && output->rpm<=single*1.5f && output->capacity<HEATER_LOAD*output->rpm);
    printf("Heater RPM: single %.0f, double %.0f, triple %.0f, 3x3x2 %.0f at %.1f C\n",
           single,pair,trio,output->rpm,large->edit->temperature);
    // Disconnect eight plates. A single contact cannot maintain this vessel.
    for(int x=160;x<163;x++) for(int z=140;z<143;z++)
        if(x!=160 || z!=140) CHECK(Put(x,60,z,AIR,0));
    CHECK(Put(139,60,140,AIR,0));
    Tick(40);
    CHECK(At(140,60,140)->rpm==0 && At(140,63,141)->rpm==0 && At(140,61,140)->edit->temperature<95);
    CHECK(At(161,62,141)->activeHeaters==1 && At(161,62,141)->intake<0);
    CHECK(At(161,62,141)->edit->temperature<100 && At(162,64,141)->rpm==0);
    // Independent heat sources still work on the large vessel.
    CHECK(Put(162,60,142,LAVA,0));
    Tick(220);
    CHECK(At(162,64,141)->rpm>95);
    FreeMachines(m);
    FreeTerrain(t);
    FreeKilns(it);
    puts("Motor, plumbing, boiler, shaft, steam, relief, explosion and persistence passed");
    return 0;
}
