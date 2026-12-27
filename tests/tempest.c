#include "persistence/session.h"
#include "world/home.h"
#include "workshop/electric.h"
#include "ui/inventory.h"
#include <stdio.h>
#include <math.h>

#define CHECK(c) do{if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);return 1;}}while(0)
static RelayGame g,loaded;
static Terrain *t=&g.terrain;

static bool PlaceDevice(int x,int r)
{
    return EditBlock(&g.landscape,t,x,66,92,t->blocks.id[r]);
}

static bool Link(int x,int y)
{
    g.mining.target=(BlockPos){x,66,92};
    WireClick(&g.mining,t,&g.items,&g.player,true);
    g.mining.target.x=y;
    WireClick(&g.mining,t,&g.items,&g.player,true);
    Change *e=CellEdit(t,x,66,92);
    return e && e->connected && e->wireX==t->ox+y;
}

static void Tick(void)
{
    StepMachines(&g.machines,t,&g.player,&g.items,&g.life.audio,NULL,.1f);
    StepCircuit(&g,.1f);
}

int main(void)
{
    CHECK(GenerateTerrain(t,63));
    SpawnPlayer(&g);
    const unsigned char *id=t->blocks.id;
    int counts[ROLE_COUNT]={0};
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++) for(int y=0;y<HEIGHT;y++)
        counts[t->blocks.byId[t->cells[x][z][y]].role]++;
    printf("oil %d, zinc %d, jungle %d, coral %d\n",counts[OIL],counts[ZINC],counts[JUNGLE],counts[CORAL]);
    CHECK(counts[OIL]>0 && counts[ZINC]>0);
    BlockPos door;
    CHECK(BuildHome(&g,&door));
    CHECK(t->blocks.byId[BlockAt(t,door.x,door.y,door.z)].role==DOOR);
    for(int a=1;a<=5;a++) for(int y=0;y<10;y++)
        CHECK(BlockAt(t,door.x+a,door.y+y,door.z)==BlockAt(t,door.x-a,door.y+y,door.z));
    CHECK(PlaceDevice(80,MOTOR) && PlaceDevice(81,COIL) && PlaceDevice(85,CELL) && PlaceDevice(89,BREAKER) && PlaceDevice(93,BULB));
    g.items.slots[0]=ItemStack(id[CABLE],9);
    CHECK(Link(81,85) && Link(85,89) && Link(89,93));
    CHECK(g.items.slots[0].count==6);
    Change *cell=CellEdit(t,85,66,92),*sw=CellEdit(t,89,66,92),*lamp=CellEdit(t,93,66,92);
    for(int i=0;i<50;i++) Tick();
    CHECK(cell->state==15 && !lamp->powered);
    sw->state=1;
    Tick();
    CHECK(lamp->powered);
    t->water[89][92][67]=9;
    Tick();
    CHECK(!lamp->powered && sw->shorted);
    t->water[89][92][67]=0;
    CHECK(PlaceDevice(80,AIR));
    Tick();
    CHECK(lamp->powered && cell->state<15);
    CHECK(PlaceDevice(98,NANO));
    CellEdit(t,98,66,92)->state=870;
    g.items.offhand=ItemStack(27,3);
    g.items.lifted=ItemStack(id[STONE],1);
    CHECK(SavePockets(&g,"build/tempest-bag.dat") && SaveWorld(&g,"build/tempest-world.dat"));
    CHECK(RestoreWorld(&loaded,"build/tempest-world.dat") && ReadPockets(&loaded,"build/tempest-bag.dat"));
    CHECK(CellEdit(&loaded.terrain,98,66,92)->state==870);
    CHECK(CellEdit(&loaded.terrain,85,66,92)->connected && loaded.items.offhand.count==3 && loaded.items.lifted.id==id[STONE]);
    g.items.lifted=(Stack){0};
    for(int i=0;i<155;i++) Tick();
    CHECK(!lamp->powered && cell->state==0);
    CHECK(PlaceDevice(93,AIR) && !sw->connected && PlaceDevice(93,TNT) && Link(89,93));
    cell->state=5; Tick();
    CHECK(g.mining.fire.slots[0].stage==FUSE);
    CHECK(PlaceDevice(84,MOTOR) && PlaceDevice(83,FAN));
    g.items.used=1;
    g.items.drops[0]=(Drop){.pos={84.5f*BLOCK,66.5f*BLOCK,92.5f*BLOCK},.stack=ItemStack(id[GRAVEL],3)};
    CHECK(PlaceDevice(84,AIR) && PlaceDevice(82,MOTOR));
    t->water[84][92][66]=9;
    for(int i=0;i<5;i++) Tick();
    CHECK(g.items.drops[0].stack.id==id[FLINT] && g.items.drops[0].stack.count==3);
    g.items.slots[0]=ItemStack(id[OIL_PAIL],1);
    CHECK(OilBucket(&g.items,t,&g.landscape,95,65,95,false));
    StepWeather(&g,.3f);
    CHECK(BlockAt(t,95,64,95)==id[OIL] && !OilBucket(&g.items,t,&g.landscape,95,64,95,false));
    CHECK(OilBucket(&g.items,t,&g.landscape,95,65,95,false));
    g.weather.manual=4;
    for(int i=0;i<40;i++) StepWeather(&g,.1f);
    CHECK(g.weather.intensity==3 && !BlockAt(t,95,64,95));
    g.items.slots[0]=ItemStack(id[SHEARS],1);
    g.player.carried=id[SHEARS];
    Camera3D cam={.position={48,34,48},.target={48,35,48}};
    for(int i=0;i<10;i++) Mine(&g.mining,&g.machines,t,&g.landscape,&g.player,cam,&g.items,&g.life,(Controls){.useHeld=true},.1f);
    CHECK(g.items.offhand.count==2 && g.items.slots[1].id==id[WIRE]);
    FreeTerrain(&g.terrain);
    FreeTerrain(&loaded.terrain);
    FreeMachines(&g.machines);
    return 0;
}
