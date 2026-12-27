#include "persistence/session.h"
#include "ui/inventory.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{ if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} }while(0)
static RelayGame g;
static Terrain *t=&g.terrain;
static Items *it=&g.items;
static Machines *m=&g.machines;
static Player *p=&g.player;
static void Run(int frames){
    for(int i=0;i<frames;i++){
        StepWater(t,.025f);
        StepDrops(it,p,.025f);
        StepMachines(m,t,p,it,&g.life.audio,NULL,.025f);
    }
}
static bool Put(int x,int y,int z,int r,int axis){
    return EditBlock(&g.landscape,t,x,y,z,IsFixture(r)?OrientedId(&t->blocks,r,axis):MachineId(&t->blocks,r,axis));
}
static void Click(int x,int y,int z,int held){
    p->position=(Vector3){(x+.5f)*BLOCK,(y+.5f)*BLOCK-.707f,(z+3.25f)*BLOCK};
    p->firstPerson=true;
    it->slots[0]=held?ItemStack(t->blocks.id[held],1):(Stack){0};
    p->carried=it->slots[0].id;
    Vector3 eye=p->position;
    eye.y+=.707f;
    Camera3D cam={eye,Vector3Add(eye,(Vector3){0,0,-1}),{0,1,0},56,CAMERA_PERSPECTIVE};
    Mine(&g.mining,m,t,&g.landscape,p,cam,it,&g.life,(Controls){.place=true},.016f);
}
int main(void){
    CHECK(GenerateTerrain(t,63));
    SpawnPlayer(&g);
    BlockFactory *f=&t->blocks;
    CHECK(Put(70,55,70,STONE,0));
    p->position=(Vector3){70.5f*BLOCK,56*BLOCK+.65f,70.5f*BLOCK};
    p->grounded=false;
    p->verticalSpeed=-2;
    float peak=0;
    for(int frame=0;frame<100;frame++){
        StepPlayer(p,(Controls){0},1.f/60);
        peak=fmaxf(peak,p->compression);
    }
    CHECK(peak>.03f && fabsf(p->compression)<.001f);
    p->position.x=70.95f*BLOCK;
    for(int i=0;i<30;i++) StepPlayer(p,(Controls){0},1.f/60);
    CHECK(fabsf(p->edgeBias)>.7f);
    SpawnPlayer(&g);
    int grid[]={28,0,28,0,f->id[BENCH],0,0,0,0};
    int recipe=MatchRecipe(grid,f);
    CHECK(recipe>=0 && Product(f,recipes+recipe)==f->id[BUILDER]);
    CHECK(Put(55,60,50,BUILDER,0));
    Click(55,60,50,AIR);
    CHECK(g.mining.inspected==f->id[BUILDER]);
    CHECK(CatalogGroup(f,f->id[SHAFT])==31 && CatalogGroup(f,f->id[PLANK])==12);
    CHECK(CatalogGroup(f,f->id[LAVA_BUCKET])==32);
    CHECK(it->builder);
    it->builder=false;
    for(int k=0;k<2;k++){
        Stack input=ItemStack(f->id[k?PLANK:STONE],10);
        for(int i=0;i<10;i++){
            CHECK(BuildChoice(it,&input,f,i));
            CHECK(it->slots[i].id==f->id[(k?JOINERY0:PILLAR0)+i] && it->slots[i].count==1);
        }
        CHECK(!input.count && !input.id && !BuildChoice(it,&input,f,0));
        memset(it->slots,0,sizeof it->slots);
    }
    Stack carved=ItemStack(f->id[STONE],5);
    for(int i=10;i<15;i++) CHECK(BuildChoice(it,&carved,f,i));
    CHECK(!carved.count);
    Stack stone=ItemStack(f->id[STONE],1);
    for(int i=0;i<CAPACITY;i++) it->slots[i]=ItemStack(f->id[STONE],STACK);
    CHECK(!BuildChoice(it,&stone,f,0) && stone.count==1);
    memset(it->slots,0,sizeof it->slots);
    int roles[]={WRENCH,BELT,FUNNEL,CHEST,MASONRY,DOOR,BOILER,STEAM_ENGINE,HEATER};
    int count=(int)(sizeof roles/sizeof roles[0]);
    for(int j=0;j<count;j++){
        const Recipe *r=NULL;
        for(int i=0;i<RECIPE_COUNT;i++) if(Product(f,recipes+i)==f->id[roles[j]]) r=recipes+i;
        CHECK(r);
        int ids[9];
        for(int k=0;k<9;k++) ids[k]=Ingredient(f,r->pattern[k]);
        CHECK(MatchRecipe(ids,f)==r-recipes && Product(f,r)==f->id[roles[j]]);
        CHECK(r->amount==(j==4?4:1));
    }
    int plants=0;
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++) for(int y=0;y<SEA_LEVEL;y++){
        if(BlockAt(t,x,y,z)!=f->id[KELP]) continue;
        CHECK(WaterAt(t,x,y,z)==WATER_SOURCE);
        if(!plants++){
            CHECK(EditBlock(&g.landscape,t,x,y,z,AIR) && WaterAt(t,x,y,z)==WATER_SOURCE);
            GenerateChunk(t,x/CHUNK*CHUNK,z/CHUNK*CHUNK);
            CHECK(!BlockAt(t,x,y,z) && WaterAt(t,x,y,z)==WATER_SOURCE);
        }
    }
    CHECK(plants);
    Kiln *kiln=OpenKiln(it,t,25,60,25);
    kiln->input=ItemStack(f->id[KELP],1);
    kiln->fuel=ItemStack(f->id[PLANK],1);
    StepKilns(it,f,2);
    CHECK(kiln->output.id==f->id[DRIED_KELP] && kiln->output.count==1);

    BlockPos low={60,60,50},high={60,60,54};
    CHECK(Put(60,60,50,SHAFT,0) && Put(60,60,54,SHAFT,0));
    CHECK(Put(59,60,50,MOTOR,0) && Put(60,60,52,STONE,0));
    it->slots[0]=ItemStack(f->id[BELT],1);
    CHECK(StartOrJoin(m,&g.landscape,t,p,it,low));
    CHECK(!StartOrJoin(m,&g.landscape,t,p,it,high) && it->slots[0].count);
    CHECK(Put(60,60,52,AIR,0));
    CHECK(StartOrJoin(m,&g.landscape,t,p,it,high) && !it->slots[0].count);
    Run(2);
    p->grounded=true;
    p->position=(Vector3){60.5f*BLOCK,61*BLOCK,50.5f*BLOCK};
    float riding=p->position.z;
    Run(8);
    CHECK(p->position.z>riding);
    p->flying=true;
    riding=p->position.z;
    Run(2);
    CHECK(p->position.z==riding);
    p->flying=p->grounded=false;
    Camera3D down={.position={0,1,0},.target={0,0,0}};
    it->slots[0]=ItemStack(f->id[PLANK],8);
    CHECK(ThrowSelected(it,p,down,false) && it->slots[0].count==7);
    CHECK(ThrowSelected(it,p,down,true) && !it->slots[0].count);
    CHECK(!ThrowSelected(it,p,down,false));
    Run(12);
    CHECK(it->used==2 && it->drops[0].onBelt && it->drops[1].onBelt && it->drops[1].stack.count==7);
    CHECK(Put(60,59,55,STONE,0) && Put(60,59,56,STONE,0));
    Run(370);
    CHECK(it->used==2 && !it->drops[0].onBelt && it->drops[0].pos.z>55*BLOCK &&
          it->drops[0].sleeping && it->drops[0].pos.y<61*BLOCK);
    it->used=0;
    CHECK(Put(60,60,55,DEPOT,0) && Put(60,62,55,PRESS,0) && Put(59,62,55,MOTOR,0));
    Run(2);
    BlockPos depot={60,60,55};
    CHECK(CatalogGroup(f,f->id[DEPOT])==34 && CatalogGroup(f,f->id[ZOMBIE_EGG])==61);
    it->slots[0]=ItemStack(28,1);
    CHECK(FeedBelt(MachineAt(m,low),it,false));
    Run(600);
    CHECK(it->used==1 && it->drops[0].onDepot && it->drops[0].stack.id==f->id[IRON_PLATE]);
    CHECK(FeedBelt(MachineAt(m,depot),it,false) && !it->used);
    it->slots[0]=ItemStack(27,1);
    CHECK(FeedBelt(MachineAt(m,depot),it,false));
    Run(200);
    CHECK(it->used==1 && it->drops[0].stack.id==f->id[COPPER_PLATE]);
    it->used=0;
    CHECK(Put(60,62,55,AIR,0) && Put(59,62,55,AIR,0) && Put(60,60,55,AIR,0));
    // Fit an intake to the belt first, then add the chest on its side.
    Run(2);
    p->firstPerson=true;
    p->position=(Vector3){60.5f*BLOCK,62.5f*BLOCK,52.5f*BLOCK};
    Vector3 eye=Vector3Add(p->position,(Vector3){0,.707f,0});
    Camera3D top={eye,Vector3Add(eye,(Vector3){0,-1,0}),{0,0,-1},56,CAMERA_PERSPECTIVE};
    it->slots[0]=ItemStack(f->id[FUNNEL],1);
    Mine(&g.mining,m,t,&g.landscape,p,top,it,&g.life,(Controls){.place=true},.016f);
    CHECK(f->byId[BlockAt(t,60,61,52)].role==FUNNEL);
    it->slots[0]=ItemStack(f->id[CHEST],1);
    CHECK(Place(it,&g.landscape,t,p,61,61,52));
    CHECK(BlockAt(t,60,61,52)==OrientedId(f,FUNNEL,3));
    Run(2);
    it->slots[0]=ItemStack(f->id[PLANK],1);
    CHECK(FeedBelt(MachineAt(m,low),it,false));
    Run(270);
    CHECK(it->used==0 && CellEdit(t,61,61,52)->storage && CellEdit(t,61,61,52)->storage[0].count==1);
    // A reversed funnel only takes matching items, and hands them to the moving belt.
    Change *sorter=CellEdit(t,60,61,52),*supply=CellEdit(t,61,61,52);
    supply->storage[1]=ItemStack(28,1);
    it->slots[0]=ItemStack(28,1);
    CHECK(UseFunnelFilter(sorter,it,false) && !it->slots[0].count);
    sorter->state=1;
    Run(30);
    CHECK(it->used==1 && it->drops[0].onBelt && it->drops[0].stack.id==28);
    CHECK(!supply->storage[1].count && supply->storage[0].count==1);
    it->used=0;
    CHECK(UseFunnelFilter(sorter,it,false) && it->slots[0].id==28);
    CHECK(Put(60,61,52,AIR,0));
    CHECK(Put(60,60,56,CHEST,0) && Put(60,60,55,FUNNEL,2));
    Run(2);
    CHECK(MachineAt(m,high)->rpm==16);
    it->slots[0]=ItemStack(f->id[MASONRY],2);
    CHECK(FeedBelt(MachineAt(m,low),it,false) && it->used==1 && it->slots[0].count==1);
    Run(100);
    CHECK(it->drops[0].pos.z>51*BLOCK);
    Run(300);
    Change *chest=CellEdit(t,60,60,56);
    CHECK(!it->used && chest->storage && chest->storage[0].count==1 && chest->storage[0].id==f->id[MASONRY]);
    for(int i=0;i<CHEST_SLOTS;i++) chest->storage[i]=ItemStack(f->id[MASONRY],STACK);
    CHECK(FeedBelt(MachineAt(m,low),it,false));
    Run(420);
    CHECK(it->used==1 && it->drops[0].onBelt && it->drops[0].stack.count==1);
    chest->storage[2].count--;
    Run(1);
    CHECK(!it->used && chest->storage[2].count==STACK);
    Click(60,60,56,AIR);
    CHECK(it->chest==chest);
    Run(14);
    CHECK(MachineAt(m,(BlockPos){60,60,56})->motion==1);
    it->chest=NULL;
    CHECK(Put(59,60,50,AIR,0) && Put(59,60,50,CRANK,3));
    BlockPos crank={59,60,50};
    StepMachines(m,t,p,it,&g.life.audio,&crank,.1f);
    CHECK(MachineAt(m,high)->rpm==-16);
    it->slots[0]=ItemStack(f->id[PLANK],1);
    CHECK(FeedBelt(MachineAt(m,high),it,false));
    float start=it->drops[0].pos.z;
    StepMachines(m,t,p,it,&g.life.audio,&crank,.08f);
    CHECK(it->drops[0].pos.z<start);
    start=it->drops[0].pos.z;
    Run(2);
    CHECK(it->drops[0].pos.z==start);
    it->used=0;
    CHECK(Put(70,60,50,TANK,0) && Put(70,61,50,TANK,0));
    CellEdit(t,70,61,50)->state=700;
    CellEdit(t,70,60,50)->state=800;
    Run(3);
    const Machine *upper=MachineAt(m,(BlockPos){70,61,50});
    CHECK(upper && upper->limit==2000 && upper->total==1500 && upper->edit->state==500);
    CHECK(CellEdit(t,70,60,50)->state==1000);
    CHECK(Put(73,60,50,MOTOR,0) && Put(74,60,50,PUMP,0) && Put(74,60,51,PIPE,0));
    CHECK(Put(74,60,49,PIPE,0));
    t->water[74][48][60]=WATER_SOURCE;
    Click(74,60,51,WRENCH);
    Run(10);
    CHECK(CellEdit(t,74,60,51)->jets==16 && WaterAt(t,74,60,52)==WATER_JET);
    CHECK(MachineAt(m,(BlockPos){74,60,50})->discharge==4 && WaterAt(t,74,59,52)>0);
    Click(74,60,51,WRENCH);
    Run(12);
    CHECK(!CellEdit(t,74,60,51)->jets && !WaterAt(t,74,60,52));
    // A two-cell door can be opened by its top, then closed by its base.
    CHECK(Put(80,59,50,STONE,0));
    it->slots[0]=ItemStack(f->id[DOOR],1);
    CHECK(Place(it,&g.landscape,t,p,80,60,50));
    Vector3 feet={80.5f*BLOCK,60*BLOCK,50.5f*BLOCK};
    CHECK(Occupied(t,feet,BODY_RADIUS,BODY_HEIGHT));
    Click(80,61,50,AIR);
    CHECK(!Occupied(t,feet,BODY_RADIUS,BODY_HEIGHT));
    Click(80,60,50,AIR);
    CHECK(Occupied(t,feet,BODY_RADIUS,BODY_HEIGHT));
    for(int x=36;x<=44;x++) for(int z=36;z<=44;z++) CHECK(Put(x,59,z,STONE,0));
    it->selected=0;
    it->slots[0]=ItemStack(f->id[LAVA_BUCKET],1);
    CHECK(LavaBucket(it,t,&g.landscape,40,63,40,false));
    CHECK(it->slots[0].id==f->id[BUCKET]);
    for(int k=0;k<8;k++) StepLava(t,&g.landscape,.24f);
    CHECK(LavaAt(t,40,60,40)==8 && LavaAt(t,41,60,40)>0 && !LavaAt(t,41,63,40));
    CHECK(!LavaBucket(it,t,&g.landscape,41,60,40,false));
    CHECK(LavaBucket(it,t,&g.landscape,40,63,40,false));
    CHECK(it->slots[0].id==f->id[LAVA_BUCKET]);
    for(int k=0;k<18;k++) StepLava(t,&g.landscape,.24f);
    CHECK(!LavaAt(t,40,60,40) && !LavaAt(t,41,60,40));
    CHECK(LavaBucket(it,t,&g.landscape,45,60,45,false));
    t->water[46][45][60]=WATER_SOURCE;
    WakeWater(t,46,45);
    unsigned beforeSteam=t->particleCursor;
    StepLava(t,&g.landscape,.24f);
    CHECK(BlockAt(t,45,60,45)==f->id[STONE] && t->particleCursor>beforeSteam);
    // Install a portable list, including the final slot. A full chest must not destroy overflow.
    int listRecipe[9]={STICK,STICK,STICK,STICK,f->id[FLEECE3],STICK,STICK,STICK,STICK};
    int found=MatchRecipe(listRecipe,f);
    CHECK(found>=0 && Product(f,recipes+found)==f->id[FILTER_LIST]);
    CHECK(Put(74,65,70,CHEST,0));
    Click(74,65,70,FUNNEL);
    Change *gate=CellEdit(t,74,65,71);
    CHECK(gate && gate->id==f->id[FUNNEL] && !gate->state);
    Click(74,65,71,WRENCH);
    CHECK(gate->state==1);
    Stack list=ItemStack(f->id[FILTER_LIST],1);
    list.allow[0]=28;
    list.allow[9]=f->id[FLEECE1];
    it->slots[0]=list;
    CHECK(UseFunnelFilter(gate,it,false));
    Change *source=CellEdit(t,74,65,70);
    CHECK(OpenChest(source));
    source->storage[0]=ItemStack(f->id[WOOD],2);
    source->storage[1]=ItemStack(f->id[FLEECE1],1);
    CHECK(Put(74,65,72,CHEST,0));
    Change *sink=CellEdit(t,74,65,72);
    CHECK(OpenChest(sink));
    for(int i=0;i<CHEST_SLOTS;i++) sink->storage[i]=ItemStack(28,STACK);
    Run(2);
    CHECK(source->storage[1].count==1);
    sink->storage[2]=(Stack){0};
    Run(2);
    CHECK(source->storage[0].count==2 && !source->storage[1].count && sink->storage[2].id==f->id[FLEECE1]);
    CHECK(Put(74,65,72,AIR,0));
    Click(74,65,71,WRENCH);
    CHECK(!gate->state);
    it->used=2;
    it->drops[0]=(Drop){.stack=ItemStack(28,1),.pos={37.25f,33.08f,35.75f},.sleeping=true};
    it->drops[1]=(Drop){.stack=ItemStack(f->id[WOOD],1),.pos={37.25f,33.08f,35.75f},.sleeping=true};
    Run(2);
    CHECK(source->storage[1].id==28 && it->used==1 && it->drops[0].stack.id==f->id[WOOD]);
    it->slots[0]=list;
    CHECK(SavePockets(&g,"build/sorting-bag.dat"));
    it->slots[0]=(Stack){0};
    CHECK(ReadPockets(&g,"build/sorting-bag.dat") && SameStack(list,it->slots[0]));
    CHECK(Put(71,65,70,BASIN,0));
    Stack dye=ItemStack(f->id[DYE1],1);
    CHECK(FeedBasin(CellEdit(t,71,65,70),f,&dye,false));
    ResetLife(&g.life,t);
    g.life.night.arrival=8.5f;
    g.life.night.enemies[3]=(Hunter){.hp=.63f,.kind=1,.summoned=true,.burning=true,.pos={37,33,36},.fade=1};
    g.life.animals[NATURAL_HERD]=(Animal){.hp=.72f,.type=3,.pos={37,33,38}};
    g.life.shoals[1]=(Shoal){.count=1,.fish={{.size=.32f,.pos={30,8,32}}}};
    CHECK(SaveWorld(&g,"build/logistics.dat"));
    ResetLife(&g.life,t);
    CHECK(RestoreWorld(&g,"build/logistics.dat"));
    CHECK(g.life.populationReady && g.life.night.arrival==8.5f && g.life.night.enemies[3].hp==.63f);
    CHECK(g.life.night.enemies[3].burning && g.life.night.enemies[3].summoned);
    CHECK(g.life.animals[NATURAL_HERD].hp==.72f && g.life.shoals[1].fish[0].size==.32f);
    CHECK(SameStack(CellEdit(t,74,65,71)->storage[0],list));
    CHECK(CellEdit(t,71,65,70)->storage[BOWL_DYE].id==f->id[DYE1]);
    CHECK(BlockAt(t,45,60,45)==f->id[STONE]);
    Run(3);
    CHECK(CellEdit(t,60,60,56)->storage[2].count==STACK);
    CHECK(MachineAt(m,high)->edit->state==36);
    CHECK(DetachBelt(&g.landscape,t,(BlockPos){60,60,52}));
    CHECK(!BlockAt(t,60,60,53) && !CellEdit(t,60,60,50)->state && !CellEdit(t,60,60,54)->state);
    CHECK(RestoreWorld(&g,"world.dat") || !FileExists("world.dat"));
    FreeMachines(m);
    it->used=1;
    it->drops[0]=(Drop){.stack={f->id[PLANK],1},.onBelt=true,.sleeping=true};
    m->ready=true; m->revision=t->revision; m->ox=t->ox; m->oz=t->oz; m->seed=t->seed;
    StepMachines(m,t,p,it,&g.life.audio,NULL,.02f);
    CHECK(!it->drops[0].onBelt && !it->drops[0].sleeping);
    FreeMachines(m);
    FreeTerrain(t);
    FreeKilns(it);
    return 0;
}
