#include "persistence/session.h"
#include "ui/inventory.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);return 1;} } while(0)

static RelayGame g;
static Terrain *t=&g.terrain;
static Player *p=&g.player;
static Life *life=&g.life;

int main(int argc,char **argv)
{
    if(argc==3){
        CHECK(RestoreWorld(&g,argv[1]));
        CHECK(ReadPockets(&g,argv[2]));
        CHECK(!Occupied(t,p->position,BODY_RADIUS,BODY_HEIGHT));
        FreeKilns(&g.items);
        FreeTerrain(t);
        puts("Existing world and inventory loaded read-only.");
        return 0;
    }
    CHECK(GenerateTerrain(t,63));
    SpawnPlayer(&g);
    BlockFactory *f=&t->blocks;
    const unsigned char *id=f->id;
    Inventory *inv=&g.inventory;
    for(int i=0;i<4;i++) inv->grid[i+i/2]=ItemStack(id[PLANK],1);
    CHECK(MakeResult(inv,f,true) && inv->hand.id==id[BENCH]);
    inv->hand=(Stack){0};
    for(int i=0;i<2;i++){
        int block=id[i?TITANIUM_BLOCK:IRON_BLOCK];
        for(int j=0;j<9;j++) inv->grid[j]=ItemStack(28+i,1);
        inv->near=false;
        CHECK(!MakeResult(inv,f,true) && inv->grid[8].count);
        inv->near=true;
        CHECK(MakeResult(inv,f,true) && inv->hand.id==block);
        inv->near=false;
        inv->grid[0]=inv->hand;
        inv->hand=(Stack){0};
        CHECK(MakeResult(inv,f,true) && inv->hand.id==28+i && inv->hand.count==9);
        inv->hand=(Stack){0};
    }
    for(int x=60;x<132;x++) for(int z=60;z<132;z++) t->cells[x][z][59]=id[STONE];
    p->position=(Vector3){48.25f,30,48.25f};
    Landscape *scene=&g.landscape;
    Machines *drive=&g.machines;
    // A mixed column must fall in order and remain settled after a chunk reload.
    CHECK(EditBlock(scene,t,78,59,80,AIR));
    CHECK(EditBlock(scene,t,78,59,80,id[STONE]));
    CHECK(EditBlock(scene,t,78,63,80,id[STONE]));
    CHECK(EditBlock(scene,t,78,64,80,id[SAND]));
    CHECK(EditBlock(scene,t,78,65,80,id[GRAVEL]));
    CHECK(EditBlock(scene,t,78,63,80,AIR));
    StepLoose(&g.mining,t,scene,p,&g.items,&life->audio,.05f);
    CHECK(t->fallCount==2 && t->falls[0].offset>0 && t->falls[1].offset>0);
    for(int i=0;i<120;i++) StepLoose(&g.mining,t,scene,p,&g.items,&life->audio,.016f);
    CHECK(!t->fallCount && BlockAt(t,78,60,80)==id[SAND] && BlockAt(t,78,61,80)==id[GRAVEL]);
    CHECK(g.mining.next>0);
    GenerateChunk(t,64,80);
    CHECK(BlockAt(t,78,60,80)==id[SAND] && BlockAt(t,78,61,80)==id[GRAVEL]);
    CHECK(!BlockAt(t,78,64,80) && !BlockAt(t,78,65,80));
    g.items.slots[0]=ItemStack(id[CACTUS],3);
    CHECK(!CanPlace(&g.items,t,p,70,60,70));
    t->cells[70][70][59]=id[SAND];
    CHECK(CanPlace(&g.items,t,p,70,60,70));
    CHECK(EditBlock(scene,t,70,60,70,id[CACTUS]));
    CHECK(CanPlace(&g.items,t,p,70,61,70));
    g.items.slots[0]=ItemStack(id[KELP],3);
    t->water[71][70][60]=t->water[71][70][61]=WATER_SOURCE;
    CHECK(EditBlock(scene,t,71,60,70,id[KELP]));
    CHECK(CanPlace(&g.items,t,p,71,61,70));
    CHECK(EditBlock(scene,t,85,60,82,id[GRASS]));
    CHECK(EditBlock(scene,t,85,61,82,id[SAPLING]));
    CHECK(EditBlock(scene,t,85,61,81,id[SAW]));
    StepMachines(drive,t,p,&g.items,&life->audio,NULL,.02f);
    StepForestry(drive,t,scene,p,&g.items,life,45);
    CHECK(IsRoot(t,85,61,82) && !g.items.used);
    // Stopping the through shaft prevents cutting.
    CHECK(EditBlock(scene,t,84,61,81,id[MOTOR]));
    CHECK(EditBlock(scene,t,86,61,81,id[SHAFT]));
    StepMachines(drive,t,p,&g.items,&life->audio,NULL,.02f);
    CHECK(MachineAt(drive,(BlockPos){86,61,81})->rpm==16);
    StepForestry(drive,t,scene,p,&g.items,life,4.1f);
    CHECK(BlockAt(t,85,61,82)==id[SAPLING] && !BlockAt(t,85,62,82));
    CHECK(g.items.trees[0].count>8 && g.items.used==2 && g.items.drops[0].stack.count==8);
    for(int j=0;j<160;j++) StepTrees(&g.items,t,.025f);
    CHECK(!g.items.trees[0].count && g.items.used==2);
    CHECK(EditBlock(scene,t,85,61,80,id[FUNNEL]));
    CHECK(EditBlock(scene,t,85,61,79,id[CHEST]));
    StepMachines(drive,t,p,&g.items,&life->audio,NULL,.02f);
    for(int j=0;j<50;j++) StepForestry(drive,t,scene,p,&g.items,life,1);
    Change *bin=CellEdit(t,85,61,79);
    CHECK(bin->storage && bin->storage[0].id==id[WOOD] && bin->storage[0].count==8);
    CHECK(BlockAt(t,85,61,82)==id[SAPLING]);
    CHECK(EditBlock(scene,t,84,60,88,id[MOTOR]));
    CHECK(EditBlock(scene,t,85,60,88,MachineId(f,SAW,6)));
    g.items.used=1;
    g.items.drops[0]=(Drop){.stack={id[WOOD],1},.pos={42.75f,30.58f,44.25f},.sleeping=true};
    StepMachines(drive,t,p,&g.items,&life->audio,NULL,.02f);
    StepForestry(drive,t,scene,p,&g.items,life,2.4f);
    life->night.enemies[0]=(Hunter){.hp=1,.pos={42.75f,30.5f,44.25f}};
    StepForestry(drive,t,scene,p,&g.items,life,.01f);
    CHECK(life->night.enemies[0].hp<1);
    life->night.enemies[0]=(Hunter){0};
    CHECK(g.items.used==1 && g.items.drops[0].stack.id==id[PLANK] && g.items.drops[0].stack.count==5);
    FreeMachines(drive);
    g.items=(Items){0};
    p->firstPerson=true;p->grounded=true;
    Vector3 eye={48.25f,30.68f,48.25f},dir={0,0,-1};
    Shoal *shoal=&life->shoals[0];
    shoal->count=1;
    shoal->fish[0]=(Fish){.pos={48.25f,30.68f,47.1f},.size=.34f};
    CHECK(!HitCreature(life,&g.items,p,eye,dir,.3f,true));
    CHECK(HitCreature(life,&g.items,p,eye,dir,2,true));
    CHECK(!shoal->count && g.items.used==1 && g.items.drops[0].stack.id==id[RAW_FISH]);
    CHECK(!HitCreature(life,&g.items,p,eye,dir,2,true));
    Kiln *kiln=OpenKiln(&g.items,t,80,60,80);
    CHECK(kiln);
    kiln->input=g.items.drops[0].stack;
    StepKilns(&g.items,f,3);
    CHECK(!kiln->output.count);
    kiln->fuel=ItemStack(id[PLANK],1);
    StepKilns(&g.items,f,2.1f);
    CHECK(kiln->output.id==id[COOKED_FISH] && !kiln->input.count);
    p->health=.5f;p->hunger=.64f;
    g.items.slots[0]=kiln->output;
    Camera3D cam={eye,Vector3Add(eye,dir),{0,1,0},56,CAMERA_PERSPECTIVE};
    Mine(&g.mining,&g.machines,t,&g.landscape,p,cam,&g.items,life,(Controls){.place=true},.016f);
    CHECK(p->hunger==1 && g.items.slots[0].count==0);
    StepPlayer(p,(Controls){0},.05f);
    CHECK(p->health>.5f);
    p->hunger=.8f;
    float hp=p->health;
    StepPlayer(p,(Controls){0},.05f);
    CHECK(p->health==hp);
    t->cells[96][96][60]=id[LAVA];
    StepHeat(p,.2f);
    CHECK(p->heat>.9f && p->burning>2 && p->health<hp && p->health>hp-.05f);
    float previous=p->position.z;
    StepPlayer(p,(Controls){.movement={0,1}},.05f);
    CHECK(previous-p->position.z<.04f);
    t->cells[96][96][60]=0;
    hp=p->health;
    StepHeat(p,.2f);
    CHECK(p->health<hp && p->burning>0);
    t->water[96][96][60]=WATER_SOURCE;
    StepHeat(p,.01f);
    CHECK(!p->burning && !p->heat);
    t->water[96][96][60]=0;

    life->daylight=0;
    p->health=1;
    p->creative=true;
    StepNight(life,p,Vector3Zero(),.02f);
    Hunter *a=life->night.enemies;
    CHECK(a->hp>0);
    for(int tick=0;tick<300;tick++) StepNight(life,p,Vector3Zero(),.05f);
    CHECK(a[1].hp>0 && p->health==1);
    life->daylight=1;
    StepNight(life,p,Vector3Zero(),.25f);
    CHECK(a[0].burning && a[1].burning && a[0].hp>0 && a[0].fade==1);
    for(int tick=0;tick<65;tick++) StepNight(life,p,Vector3Zero(),.05f);
    CHECK(!a[0].hp && !a[1].hp);
    CHECK(Hatch(life,p,96,60,94,VAMPIRE_EGG));
    CHECK(!Hatch(life,p,96,60,94,ZOMBIE_EGG));
    CHECK(Hatch(life,p,98,60,94,RABBIT_EGG));
    StepNight(life,p,Vector3Zero(),.02f);
    CHECK(a[2].hp>0 && a[2].kind==1 && !a[2].tracking && !a[2].windup);
    p->creative=false;
    StepNight(life,p,Vector3Zero(),.02f);
    CHECK(a[2].tracking);
    a[2]=(Hunter){0};
    life->animals[NATURAL_HERD]=(Animal){0};
    life->daylight=0;
    p->creative=false;
    life->night.arrival=0;
    StepNight(life,p,Vector3Zero(),.02f);
    CHECK(a->hp>0 && Vector3Distance(a->pos,p->position)>9);
    *a=(Hunter){.pos={48.25f,30,47.5f},.hp=1.1f,.fade=1};
    StepNight(life,p,Vector3Zero(),.02f);
    CHECK(a->windup>0 && p->health==1);
    a->windup=.02f;
    p->carried=SWORD;
    StepPlayer(p,(Controls){.useHeld=true},.025f);
    StepNight(life,p,Vector3Zero(),.025f);
    CHECK(p->health==1 && a->stun>1 && p->parryTime>0);
    StepPlayer(p,(Controls){0},.025f);
    a->windup=.02f;a->stun=0;
    // Leave a whole cell between the two bodies for the wall.
    a->pos.z=47.25f;
    t->cells[96][95][61]=id[STONE];
    StepNight(life,p,Vector3Zero(),.025f);
    CHECK(a->hp>0 && p->health==1);
    t->cells[96][95][61]=0;
    a->windup=.02f;
    StepNight(life,p,Vector3Zero(),.025f);
    CHECK(p->health>.87f && p->health<.91f);
    for(int i=1;i<=3;i++){
        life->attack=0;
        CHECK(HitCreature(life,&g.items,p,eye,dir,2,true));
        CHECK(p->chain==i);
        if(i<3){
            float left=a->hp;
            CHECK(HitCreature(life,&g.items,p,eye,dir,2,true) && a->hp==left);
        }
    }
    CHECK(a->hp<=0 && p->hitTime>0);
    // Sealed, partial and transparent roofs use distinct light transmission.
    LightField *l=&g.landscape.light;
    l->pixels=MemAlloc(LIGHT_CELLS*sizeof(Color));
    l->queue=MemAlloc(LIGHT_CELLS*sizeof(int));
    CHECK(l->pixels && l->queue);
    int roofs[]={IRON_BLOCK,ASHLAR,PILLAR0,GLASS};
    for(int j=0;j<4;j++){
        int x=75+11*j;
        for(int u=-4;u<=4;u++) for(int v=-4;v<=4;v++)
            t->cells[x+u][80+v][64]=id[roofs[j]];
    }
    BakeLight(l,t);
    float sky[4];
    for(int i=0;i<4;i++) sky[i]=SampleLight(l,(Vector3){(75.5f+11*i)*BLOCK,63.5f*BLOCK,80.5f*BLOCK}).x;
    printf("sky iron %.2f ashlar %.2f pillar %.2f glass %.2f\n",sky[0],sky[1],sky[2],sky[3]);
    CHECK(sky[0]<.65f && sky[0]==sky[1] && sky[2]>sky[1] && sky[2]<sky[3] && sky[3]>.98f);
    MemFree(l->pixels);MemFree(l->queue);
    FreeKilns(&g.items);
    FreeTerrain(t);
    return 0;
}
