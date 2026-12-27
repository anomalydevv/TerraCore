#include "inventory/craft.h"
#include "persistence/session.h"
#include "raymath.h"
#include "ui/inventory.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#define CHECK(expr) do { if(!(expr)){ fprintf(stderr,"line %d: %s\n",__LINE__,#expr); return 1; } } while(0)

static Terrain a,b;
int main(void)
{
    int oldFalls=0,newFalls=0;
    for(unsigned seed=0;seed<64;seed++){
        CHECK(GenerateTerrain(&a,seed));
        // Compare the same 64 starting regions under both generation rules.
        b.blocks=a.blocks;
        b.seed=seed;
        b.watersheds=true;
        GenerateRegion(&b);
        bool was=false,now=false;
        for(int x=1;x<SIDE-1;x++) for(int z=1;z<SIDE-1;z++){
            was|=WaterAt(&b,x,SEA_LEVEL+4,z)==WATER_SOURCE;
            now|=WaterAt(&a,x,SEA_LEVEL+4,z)==WATER_SOURCE;
        }
        oldFalls+=was;
        newFalls+=now;
        Vector3 p=a.spawn;
        CHECK(!Submerged(&a,p) && !Occupied(&a,p,BODY_RADIUS,BODY_HEIGHT));
        p.y-=.01f;
        CHECK(Occupied(&a,p,BODY_RADIUS,BODY_HEIGHT));
    }
    printf("Elevated headwaters across 64 seeds: %d -> %d\n",oldFalls,newFalls);
    CHECK(newFalls>0 && newFalls*2<oldFalls);
    GenerateTerrain(&b,63);
    CHECK(!memcmp(a.cells,b.cells,sizeof(a.cells)));
    GenerateTerrain(&b,64);
    CHECK(memcmp(a.cells,b.cells,sizeof(a.cells)));
    int caves=0, ores=0, solids=0;
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++){
        CHECK(a.cells[x][z][0]!=AIR);
        for(int y=2;y<=12;y++){
            int role=a.blocks.byId[a.cells[x][z][y]].role;
            if(role==AIR && !a.water[x][z][y]) caves++;
            if(role==COAL || role==IRON || role==COPPER || role==GOLD_ORE || role==TITANIUM || role==DIAMOND) ores++;
            if(role!=AIR) solids++;
        }
    }
    printf("Seed 63: %d dry air, %d ores, %d solid at y=2..12\n",caves,ores,solids);
    CHECK(caves>10000 && ores>0 && ores*100<solids*12);
    int lakes=0;
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++)
        lakes+=WaterAt(&a,x,SEA_LEVEL-1,z)==WATER_SOURCE;
    CHECK(lakes>0);
    int trench=0,deep=0,snow=0,sand=0,gravel=0,cacti=0;
    for(int i=-16;i<=16;i++) for(int j=-16;j<=16;j++){
        b.ox=i*CHUNK*6;
        b.oz=j*CHUNK*6;
        GenerateChunk(&b,0,0);
        for(int x=0;x<CHUNK;x++) for(int z=0;z<CHUNK;z++) for(int y=1;y<HEIGHT;y++){
            if(b.cells[x][z][y]!=b.blocks.id[CACTUS]) continue;
            CHECK(b.cells[x][z][y-1]==b.blocks.id[SAND] || b.cells[x][z][y-1]==b.blocks.id[CACTUS]);
            cacti++;
        }
        trench+=WaterAt(&b,0,2,0)==WATER_SOURCE;
        deep+=WaterAt(&b,0,SEA_LEVEL-10,0)==WATER_SOURCE;
        for(int y=0;y<HEIGHT;y++){
            int id=b.cells[0][0][y];
            snow+=id==b.blocks.id[SNOW] && y>40;
            sand+=id==b.blocks.id[SAND];
            gravel+=id==b.blocks.id[GRAVEL];
        }
    }
    CHECK(cacti && deep && trench && snow && sand && gravel);
    int rx=-1,ry=0,rz=0;
    for(int x=20;x<SIDE-20;x++) for(int z=20;z<SIDE-20;z++)
        for(int y=0;y<HEIGHT;y++) if(IsRoot(&a,x,y,z)){
            rx=x; ry=y; rz=z;
            for(int i=-8;i<=8;i++) for(int j=-8;j<=8;j++){
                if((!i && !j) || i*i+j*j>=81) continue;
                for(int h=0;h<HEIGHT;h++) CHECK(!IsRoot(&a,x+i,h,z+j));
            }
        }
    CHECK(rx>=0);
    static Items timber;
    static Landscape scene;
    a.cells[rx][rz][ry]=AIR;
    FellTree(&timber,&a,&scene,rx,ry,rz,(Vector3){rx*BLOCK,ry*BLOCK,rz*BLOCK});
    int parts=timber.trees[0].count;
    CHECK(parts>10 && BlockAt(&a,rx,ry+1,rz)==AIR);
    StepTrees(&timber,&a,.025f);
    CHECK(timber.trees[0].angle>0 && !timber.used);
    for(int i=0;i<240;i++) StepTrees(&timber,&a,.025f);
    CHECK(!timber.trees[0].count && timber.used>0);
    int total=0;
    for(int i=0;i<timber.used;i++) total+=timber.drops[i].stack.count;
    int logs=0,leaves=0;
    for(int i=0;i<parts;i++) logs+=timber.trees[0].part[i].id==a.blocks.id[WOOD];
    for(int i=0;i<timber.used;i++) if(timber.drops[i].stack.id==a.blocks.id[NEEDLES]) leaves+=timber.drops[i].stack.count;
    CHECK(leaves>=2 && leaves<=10 && total==logs+leaves);
    const BlockFactory *f=&a.blocks;
    CHECK(f->byId[f->id[COAL]].drop==f->id[LUMP]);
    CHECK(f->byId[f->id[LUMP]].itemOnly && Fuel(f,f->id[LUMP])==8);
    static Color pixels[LIGHT_CELLS];
    static int queue[LIGHT_CELLS];
    LightField field={.pixels=pixels,.queue=queue,.dirty=true};
    memset(b.cells,f->id[STONE],sizeof b.cells);
    for(int x=14;x<23;x++) b.cells[x][16][4]=AIR;
    int start=(14*SIDE+16)*HEIGHT+4;
    BakeLight(&field,&b);
    CHECK(!pixels[start].r && !pixels[start].g);
    b.cells[14][16][4]=f->id[TORCH];
    BakeLight(&field,&b);
    CHECK(pixels[start].g==255 && pixels[start+2*SIDE*HEIGHT].g==221);
    b.cells[16][16][4]=f->id[STONE];
    BakeLight(&field,&b);
    CHECK(!pixels[start+3*SIDE*HEIGHT].g);
    int first,last,emitter=start+SIDE*HEIGHT;
    CHECK(UpdateLocalLight(&field,&emitter,1,&first,&last));
    CHECK(pixels[emitter].a==255 && !pixels[start+3*SIDE*HEIGHT].a);
    CHECK(!UpdateLocalLight(&field,&emitter,1,&first,&last));
    CHECK(UpdateLocalLight(&field,&emitter,0,&first,&last));
    CHECK(!pixels[emitter].a && pixels[emitter].g==238);
    for(int y=4;y<HEIGHT;y++) b.cells[14][16][y]=AIR;
    BakeLight(&field,&b);
    CHECK(!pixels[start].g && pixels[start].r==255 && pixels[start+SIDE*HEIGHT].r==231);
    Inventory catalog={0};
    int groups[]={DYE0,BED,WOOL,BLOOM0,PILLAR0,JOINERY0};
    int options[]={DYE5,QUILT4,FLEECE3,BLOOM11,PILLAR8,JOINERY9};
    for(int j=0;j<6;j++){
        SelectTemplate(&catalog,f,f->id[groups[j]],false);
        CHECK(!catalog.hand.count && catalog.family==groups[j]);
        SelectTemplate(&catalog,f,f->id[options[j]],j%2);
        CHECK(!catalog.family && catalog.hand.id==f->id[options[j]] && catalog.hand.count==(j%2?STACK:1));
        catalog=(Inventory){0};
    }
    Stack bag=ItemStack(7,24);
    MoveStack(&catalog.hand,&bag,false);
    catalog.origin=2;
    ClickCatalog(&catalog,8,false);
    CHECK(!catalog.hand.id && !catalog.hand.count && !bag.count && catalog.origin==-1);
    ClickCatalog(&catalog,8,true);
    CHECK(catalog.hand.id==8 && catalog.hand.count==STACK);
    MoveStack(&catalog.hand,&bag,true);
    ClickCatalog(&catalog,8,true);
    CHECK(!catalog.hand.count && !catalog.hand.id && bag.id==8 && bag.count==1);
    ClickCatalog(&catalog,7,false);
    CHECK(catalog.hand.id==7 && catalog.hand.count==1);
    Stack cursor={0},source=ItemStack(7,10),target=ItemStack(7,126);
    MoveStack(&cursor,&source,false);
    CHECK(!source.count && cursor.count==10);
    MoveStack(&cursor,&target,true);
    CHECK(target.count==127 && cursor.count==9);
    MoveStack(&cursor,&target,false);
    CHECK(target.count==128 && cursor.count==8);
    MoveStack(&cursor,&source,false);
    CHECK(!cursor.count && source.count==8);
    static RelayGame session;
    session.terrain.blocks=*f;
    strcpy(session.chat.line,"!give tn");
    CHECK(CompleteChat(&session) && !strcmp(session.chat.line,"!give tnt "));
    strcat(session.chat.line,"129");
    CHECK(SubmitChat(&session) && session.items.slots[0].count==128 && session.items.slots[1].count==1);
    strcpy(session.chat.line,"!give cakmak 1");
    CHECK(SubmitChat(&session) && session.items.slots[2].id==f->id[LIGHTER]);
    strcpy(session.chat.line,"!give diamond_pick 2");
    CHECK(SubmitChat(&session) && session.items.slots[3].id==47);
    strcpy(session.chat.line,"!give stone -1");
    CHECK(!SubmitChat(&session));
    strcpy(session.chat.line,"!give stone 99999999999999999999999999");
    CHECK(!SubmitChat(&session));
    strcpy(session.chat.line,"!give stone 3840");
    CHECK(!SubmitChat(&session) && !session.items.slots[4].count);
    strcpy(session.chat.line,"!give testere 1");
    CHECK(SubmitChat(&session) && session.items.slots[4].id==f->id[SAW]);
    strcpy(session.chat.line,"!give fidan 1");
    CHECK(SubmitChat(&session) && session.items.slots[5].id==f->id[SAPLING]);
    strcpy(session.chat.line,"!give not_an_item");
    CHECK(!SubmitChat(&session));
    memset(&session.items,0,sizeof session.items);
    session.terrain.seed=568;
    session.items.slots[2]=ItemStack(28,117);
    session.items.selected=2;
    session.items.equipped[3]=52;
    session.inventory.grid[4]=ItemStack(28,2);
    session.inventory.hand=ItemStack(28,3);
    CHECK(SavePockets(&session,"build/test-pockets.dat"));
    memset(&session,0,sizeof session);
    session.terrain.blocks=*f;
    CHECK(ReadPockets(&session,"build/test-pockets.dat"));
    CHECK(session.items.selected==2 && session.items.slots[2].count==122);
    CHECK(session.items.equipped[3]==52 && session.terrain.seed==0);
    CHECK(!session.inventory.hand.count && !session.inventory.grid[4].count);
    session.terrain.ox=-4*CHUNK;
    session.terrain.oz=7*CHUNK;
    session.terrain.seed=568;
    session.player.position=(Vector3){48.25f,21,48.25f};
    session.player.yaw=.75f;
    session.player.creative=session.player.flying=true;
    CHECK(RecordChange(&session.terrain,96,42,96,AIR));
    CHECK(RecordChange(&session.terrain,96,43,96,AIR));
    CHECK(RecordChange(&session.terrain,95,42,96,f->id[TORCH]));
    OpenKiln(&session.items,&session.terrain,94,42,96)->fuel=ItemStack(f->id[LUMP],3);
    CHECK(RecordChange(&session.terrain,91,40,96,WATER_EDIT));
    CHECK(RecordChange(&session.terrain,90,41,96,f->id[TANK]));
    CellEdit(&session.terrain,90,41,96)->state=432.5f;
    CHECK(SaveWorld(&session,"build/test-world.dat"));
    session.terrain.ox=0;
    session.player.position=(Vector3){0};
    session.player.creative=session.player.flying=false;
    CHECK(RestoreWorld(&session,"build/test-world.dat"));
    CHECK(CellEdit(&session.terrain,90,41,96)->state==432.5f);
    CHECK(session.player.creative && session.player.flying);
    CHECK(WaterAt(&session.terrain,91,40,96)==WATER_SOURCE);
    CHECK(session.terrain.ox==-64 && session.terrain.oz==112 && session.terrain.seed==568);
    CHECK(session.player.position.y==21 && session.player.position.x==48.25f && session.player.yaw==.75f);
    CHECK(BlockAt(&session.terrain,95,42,96)==f->id[TORCH]);
    CHECK(OpenKiln(&session.items,&session.terrain,94,42,96)->fuel.count==3);
    CHECK(!session.terrain.legacy && !session.terrain.watersheds);
    session.terrain.watersheds=true;
    CHECK(SaveWorld(&session,"build/test-watershed.dat"));
    session.terrain.watersheds=false;
    CHECK(RestoreWorld(&session,"build/test-watershed.dat"));
    CHECK(!session.terrain.legacy && session.terrain.watersheds && !session.terrain.rareFalls);
    session.terrain.rareFalls=true;
    CHECK(SaveWorld(&session,"build/test-river.dat"));
    session.terrain.rareFalls=false;
    CHECK(RestoreWorld(&session,"build/test-river.dat") && session.terrain.rareFalls);
    session.player.creative=session.player.flying=false;
    session.terrain.legacy=true;
    CHECK(SaveWorld(&session,"build/test-legacy.dat"));
    session.terrain.legacy=false;
    CHECK(RestoreWorld(&session,"build/test-legacy.dat") && session.terrain.legacy);
    CHECK(!session.player.creative && !session.player.flying);
    CHECK(BlockAt(&session.terrain,95,42,96)==f->id[TORCH]);
    CHECK(!RestoreWorld(&session,"build/test-pockets.dat") && session.terrain.seed==568);
    FreeTerrain(&session.terrain);
    FreeKilns(&session.items);
    memset(&session.terrain,0,sizeof session.terrain);
    Terrain *pool=&session.terrain;
    pool->blocks=*f;
    Items pail={0};
    pail.slots[0]=ItemStack(f->id[WATER_BUCKET],1);
    for(int x=10;x<28;x++) for(int z=10;z<28;z++) pool->cells[x][z][1]=f->id[STONE];
    CHECK(!UseBucket(&pail,pool,18,1,18));
    CHECK(UseBucket(&pail,pool,18,5,18) && pail.slots[0].id==f->id[BUCKET]);
    StepWater(pool,.1f);
    CHECK(WaterAt(pool,18,4,18) && !WaterAt(pool,19,5,18));
    for(int i=0;i<11;i++) StepWater(pool,.1f);
    CHECK(WaterAt(pool,19,2,18)>WaterAt(pool,21,2,18));
    CHECK(!WaterAt(pool,18,1,18) && !WaterAt(pool,18,0,18));
    CHECK(Submerged(pool,(Vector3){9.25f,1.2f,9.25f}));
    Player swimmer=NewPlayer();
    swimmer.terrain=pool;
    swimmer.position=(Vector3){9.25f,1.02f,9.25f};
    StepPlayer(&swimmer,(Controls){.swim=true},.04f);
    CHECK(swimmer.position.y>1.02f && swimmer.verticalSpeed>0);
    CHECK(!UseBucket(&pail,pool,19,2,18));
    swimmer.position.y=2;
    swimmer.verticalSpeed=0;
    for(int i=0;i<10;i++) StepPlayer(&swimmer,(Controls){0},.05f);
    CHECK(swimmer.position.y<1.86f && swimmer.swimWeight>.95f);
    StepPlayer(&swimmer,(Controls){.descend=true},.05f);
    CHECK(swimmer.verticalSpeed<-1);
    memset(b.cells,0,sizeof b.cells);
    memset(b.water,0,sizeof b.water);
    for(int x=12;x<26;x++) for(int z=12;z<26;z++)
        for(int y=2;y<7;y++) b.water[x][z][y]=WATER_SOURCE;
    Player slow=NewPlayer();
    slow.terrain=&b;
    slow.position=(Vector3){9.25f,2,9.25f};
    Player fast=slow;
    for(int i=0;i<9;i++){
        StepPlayer(&slow,(Controls){.movement={0,1}},.05f);
        StepPlayer(&fast,(Controls){.movement={0,1},.sprint=true},.05f);
    }
    CHECK(slow.position.z-fast.position.z>.5f);
    CHECK(fast.crawl>.95f && slow.crawl==0);
    for(int i=0;i<50;i++) StepPlayer(&fast,(Controls){.swim=true,.sprint=true},.04f);
    CHECK(fast.crawl<.01f);
    CHECK(fast.position.y>2.8f && fast.position.y<3.1f && fabsf(fast.verticalSpeed)<.05f);
    int bank=(int)(fast.position.z/BLOCK)-1;
    for(int y=0;y<8;y++){
        b.cells[18][bank][y]=f->id[STONE];
        b.water[18][bank][y]=0;
    }
    for(int i=0;i<22;i++) StepPlayer(&fast,(Controls){.swim=true,.movement={0,1}},.025f);
    CHECK(fast.position.y>=4 && fast.position.z<(bank+1)*BLOCK);
    session.player=slow;
    strcpy(session.chat.line,"!fly on");
    CHECK(SubmitChat(&session) && session.player.flying);
    StepPlayer(&session.player,(Controls){.swim=true},.05f);
    float altitude=session.player.position.y;
    StepPlayer(&session.player,(Controls){0},.05f);
    CHECK(altitude>slow.position.y && session.player.position.y==altitude);
    StepPlayer(&session.player,(Controls){.descend=true},.05f);
    CHECK(session.player.position.y<altitude);
    strcpy(session.chat.line,"!fly nope");
    CHECK(!SubmitChat(&session) && session.player.flying);
    strcpy(session.chat.line,"!fly off");
    CHECK(SubmitChat(&session) && !session.player.flying);

    strcpy(session.chat.line,"!mode 2");
    CHECK(!SubmitChat(&session) && !session.player.creative);
    strcpy(session.chat.line,"!mode 1");
    CHECK(SubmitChat(&session) && session.player.creative && !session.player.flying);
    Controls tap={.jump=true,.swim=true};
    float food=session.player.hunger;
    StepPlayer(&session.player,tap,.01f);
    StepPlayer(&session.player,(Controls){0},.10f);
    StepPlayer(&session.player,tap,.01f);
    CHECK(session.player.flying && session.player.hunger==food);
    StepPlayer(&session.player,tap,.04f);
    StepPlayer(&session.player,tap,.04f);
    CHECK(!session.player.flying);
    StepPlayer(&session.player,tap,.04f);
    for(int i=0;i<8;i++) StepPlayer(&session.player,(Controls){0},.05f);
    StepPlayer(&session.player,tap,.04f);
    CHECK(!session.player.flying);
    StepPlayer(&session.player,tap,.04f);
    CHECK(session.player.flying);
    strcpy(session.chat.line,"!mode 0");
    CHECK(SubmitChat(&session) && !session.player.creative && !session.player.flying);
    StepPlayer(&session.player,tap,.04f);
    StepPlayer(&session.player,tap,.04f);
    CHECK(!session.player.flying);
    int entries=0;
    for(int i=1;i<256;i++) if(CatalogItem(f,i)) entries++;
    CHECK(CatalogItem(f,f->id[IRON_BLOCK]) && CatalogItem(f,f->id[TITANIUM_BLOCK]));
    CHECK(CatalogItem(f,f->id[RAW_FISH]) && CatalogItem(f,f->id[COOKED_FISH]));
    CHECK(entries==187 && CatalogItem(f,f->id[FILTER_LIST]) && CatalogItem(f,f->id[DEPOT]) && CatalogItem(f,f->id[RABBIT_EGG]) && CatalogItem(f,f->id[HEATER]) && !CatalogItem(f,MachineId(f,HEATER,2)) && CatalogItem(f,f->id[BOILER]) && CatalogItem(f,f->id[STEAM_ENGINE]) && !CatalogItem(f,f->id[STEAM_HEAD]) && CatalogItem(f,f->id[GLOWCAP]) && CatalogItem(f,f->id[STALAGMITE]) && CatalogItem(f,f->id[PUMP]) && CatalogItem(f,f->id[IRON_PLATE]) && CatalogItem(f,47) && CatalogItem(f,f->id[WATER_BUCKET]));
    CHECK(!CatalogItem(f,0) && !CatalogItem(f,f->id[BED_HEAD]) && !CatalogItem(f,MachineId(f,SHAFT,1)));
    CHECK(UseBucketMode(&pail,pool,18,5,18,true) && pail.slots[0].id==f->id[BUCKET]);
    pail.slots[0].id=f->id[WATER_BUCKET];
    CHECK(UseBucketMode(&pail,pool,18,5,18,true) && pail.slots[0].id==f->id[WATER_BUCKET]);
    pail.slots[0].id=f->id[BUCKET];
    CHECK(UseBucket(&pail,pool,18,5,18) && pail.slots[0].id==f->id[WATER_BUCKET]);
    for(int i=0;i<20;i++) StepWater(pool,.1f);
    CHECK(!WaterAt(pool,18,2,18) && !WaterAt(pool,19,2,18));
    FreeTerrain(pool);
    // Identical grass, different connected surface areas.
    static Life wildlife;
    memset(b.cells,0,sizeof b.cells);
    memset(b.water,0,sizeof b.water);
    b.spawn=(Vector3){48,9,48};
    for(int x=52;x<140;x++) for(int z=52;z<140;z++)
        for(int y=0;y<SEA_LEVEL;y++) b.water[x][z][y]=WATER_SOURCE;
    for(int x=90;x<96;x++) for(int z=90;z<96;z++){
        b.cells[x][z][SEA_LEVEL]=f->id[GRASS];
        b.cells[x][z][SEA_LEVEL-1]=f->id[DIRT];
    }
    ResetLife(&wildlife,&b);
    for(int i=0;i<HERD;i++) CHECK(!wildlife.animals[i].hp);
    int fishCount=0;
    for(int i=0;i<SHOALS;i++){
        Shoal *s=wildlife.shoals+i;
        fishCount+=s->count;
        for(int j=0;j<s->count;j++) CHECK(Submerged(&b,s->fish[j].pos));
    }
    CHECK(fishCount>0);
    // A school swimming at the edge of open water must turn gradually:
    // per-step heading changes stay within a turn-rate bound (no yaw teleports).
    {
        Shoal *s=&wildlife.shoals[0];
        Player fisher={.terrain=&b,.position={35,4,35}};
        *s=(Shoal){.yaw=-PI/2,.turn=1e6f,.count=SCHOOL};
        for(int i=1;i<SHOALS;i++){ wildlife.shoals[i].count=0; wildlife.shoals[i].delay=1e7f; }
        for(int j=0;j<SCHOOL;j++)
            s->fish[j]=(Fish){{29,4,35+(j-2)*.3f},-PI/2,j*1.3f,.4f,{-.63f,0,0}};
        float travelled=0;
        for(int step=0;step<1200;step++){
            float dt=.008f+.006f*((step*7)%5)/4.f;
            float yawBefore[SCHOOL];
            Vector3 posBefore[SCHOOL];
            for(int j=0;j<s->count;j++){ yawBefore[j]=s->fish[j].yaw; posBefore[j]=s->fish[j].pos; }
            StepFish(&wildlife,&fisher,Vector3Zero(),dt);
            CHECK(s->count==SCHOOL);
            for(int j=0;j<s->count;j++){
                Fish *fish=&s->fish[j];
                float turned=atan2f(sinf(fish->yaw-yawBefore[j]),cosf(fish->yaw-yawBefore[j]));
                CHECK(fabsf(turned)<=4*dt+.001f);
                CHECK(isfinite(fish->pos.x) && isfinite(fish->pos.y) && isfinite(fish->pos.z) && isfinite(fish->yaw));
                CHECK(Submerged(&b,fish->pos));
                travelled+=Vector3Distance(fish->pos,posBefore[j]);
            }
        }
        CHECK(travelled>3);
    }
    for(int x=54;x<138;x++) for(int z=54;z<138;z++){
        b.cells[x][z][SEA_LEVEL]=f->id[GRASS];
        b.cells[x][z][SEA_LEVEL-1]=f->id[DIRT];
        memset(b.water[x][z],0,HEIGHT);
    }
    ResetLife(&wildlife,&b);
    int residents=0;
    for(int i=0;i<HERD;i++) residents+=wildlife.animals[i].hp>0;
    CHECK(residents>1 && residents<=1+42*42/195);
    CHECK(Smelt(f,f->id[COAL])==0 && Smelt(f,f->id[COPPER])==27 && Smelt(f,f->id[GOLD_ORE])==31);
    CHECK(Smelt(f,f->id[IRON])==28 && Smelt(f,f->id[TITANIUM])==29 && Smelt(f,f->id[DIAMOND])==30);
    int striker[9]={0,0,0,0,f->id[STONE],f->id[FLINT]};
    int recipe=MatchRecipe(striker,f);
    CHECK(recipe>=0 && Product(f,&recipes[recipe])==f->id[LIGHTER] && !recipes[recipe].bench);
    CHECK(f->byId[f->id[FLINT]].itemOnly && !f->byId[f->id[STONE]].flammable);
    for(int id=1;id<256;id++) if(CatalogItem(f,id)){
        int role=f->byId[id].role;
        bool covered=role==ZINC || role==WIRE || role==OIL_PAIL || role==KAPOK || role==CANOPY || role==JUNGLE || role==FERN || role==CORAL;
        for(int i=0;i<RECIPE_COUNT;i++) if(Product(f,recipes+i)==id) covered=true;
        if(!covered) fprintf(stderr,"No recipe for %s (%d)\n",ItemName(f,id),id);
        CHECK(covered);
    }
    for(int r=0;r<RECIPE_COUNT;r++){
        int shape[9];
        Items bag={0};
        for(int i=0;i<9;i++){
            shape[i]=Ingredient(f,recipes[r].pattern[i]);
            if(shape[i]) CHECK(Collect(&bag,shape[i],1)==0);
        }
        if(MatchRecipe(shape,f)!=r) fprintf(stderr,"Recipe %d overlaps %d (%s)\n",r,MatchRecipe(shape,f),recipes[r].pattern);
        CHECK(MatchRecipe(shape,f)==r);
        Inventory inv={0};
        for(int j=0;j<9;j++){
            inv.grid[j]=ItemStack(shape[j],!!shape[j]);
            if(Product(f,&recipes[r])>=32 && Product(f,&recipes[r])<=52 && shape[j] && shape[j]!=STICK)
                CHECK(shape[j]>=28 && shape[j]<=30);
        }
        if(recipes[r].bench) CHECK(!MakeResult(&inv,f,true));
        inv.near=true;
        CHECK(MakeResult(&inv,f,true) && inv.hand.id==Product(f,&recipes[r]));
        CHECK(inv.hand.count==recipes[r].amount && !MakeResult(&inv,f,true));
        if(recipes[r].bench) CHECK(!Craft(&bag,f,&recipes[r],false,true));
        CHECK(Craft(&bag,f,&recipes[r],true,true));
        CHECK(bag.slots[0].id==Product(f,&recipes[r]) && bag.slots[0].count==recipes[r].amount);
        CHECK(!Craft(&bag,f,&recipes[r],true,true));
        if(ArmorIndex(bag.slots[0].id)>=0){
            int armor=ArmorIndex(bag.slots[0].id);
            CHECK(Wear(&bag,0) && !bag.slots[0].count);
            CHECK(TakeOff(&bag,armor) && bag.slots[0].count==1);
        }
    }
    CHECK(MatchRecipe((int[9]){7,0,0,7,0,0,7,0,0},f)==2);
    Items smelter={0};
    Kiln *unit=OpenKiln(&smelter,&a,7,6,5);
    CHECK(unit!=NULL && unit==OpenKiln(&smelter,&a,7,6,5));
    unit->input=ItemStack(f->id[IRON],3);
    StepKilns(&smelter,f,2);
    CHECK(unit->output.count==0 && unit->input.count==3);
    unit->fuel=ItemStack(f->id[LUMP],1);
    StepKilns(&smelter,f,1.5f);
    CHECK(!unit->output.count);
    StepKilns(&smelter,f,.5f);
    CHECK(unit->output.id==28 && unit->output.count==1 && unit->input.count==2 && unit->heat==7);
    StepKilns(&smelter,f,2.f);
    CHECK(unit->output.count==2 && unit->heat==6);
    unit->output.count=128;
    StepKilns(&smelter,f,2.f);
    CHECK(unit->input.count==1);
    FreeKilns(&smelter);
    int oreCount[ROLE_COUNT]={0};
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++) for(int y=0;y<HEIGHT;y++)
        oreCount[f->byId[a.cells[x][z][y]].role]++;
    CHECK(oreCount[LAVA]>0 && f->byId[f->id[LAVA]].emission==15);
    CHECK(oreCount[STALAGMITE] && oreCount[STALACTITE] && oreCount[CALCITE] && oreCount[GLOWCAP]);
    CHECK(oreCount[DIAMOND]<oreCount[IRON] && oreCount[TITANIUM]<oreCount[COPPER]);
    for(int x=0;x<SIDE;x++) for(int z=0;z<SIDE;z++) for(int y=0;y<HEIGHT;y++){
        int role=a.blocks.byId[a.cells[x][z][y]].role;
        if(role==DIAMOND) CHECK(y>0 && y<=6);
        if(role==GOLD_ORE) CHECK(y<=13);
        if(role==TITANIUM) CHECK(y<=9);
        if(CavePart(role)) CHECK(a.cells[x][z][y+(role==STALACTITE?1:-1)] && !WaterAt(&a,x,y,z));
    }
    CHECK(oreCount[COAL] && oreCount[COPPER] && oreCount[IRON] && oreCount[TITANIUM] && oreCount[DIAMOND] && oreCount[GOLD_ORE]);
    FreeTerrain(&a);
    memset(&a,0,sizeof(a));
    for(int x=0;x<16;x++) for(int z=0;z<16;z++){
        a.cells[x][z][0]=STONE;
        if(z<8) a.cells[x][z][1]=STONE;
        if(z==5) for(int y=2;y<7;y++) a.cells[x][z][y]=STONE;
    }
    Player p=NewPlayer();
    p.terrain=&a;
    p.position=(Vector3){4,10,4.5f};
    for(int i=0;i<40;i++) StepPlayer(&p,(Controls){0},.05f);
    CHECK(p.grounded && p.position.y==.5f);
    StepPlayer(&p,(Controls){.jump=true},.05f);
    CHECK(!p.grounded && p.position.y>.5f);
    for(int i=0;i<20;i++) StepPlayer(&p,(Controls){0},.05f);
    CHECK(p.grounded && p.position.y==.5f);
    bool climbing=false;
    for(int i=0;i<40;i++){
        StepPlayer(&p,(Controls){.movement={0,1}},.05f);
        if(VisualFeet(&p).y>.5f && VisualFeet(&p).y<1) climbing=true;
    }
    CHECK(climbing && !p.climb);
    CHECK(p.grounded && p.position.y==1 && p.position.z>=3.20f && p.position.z<3.23f);
    Camera3D cam={.position={4,1.6f,2},.target={4,1.6f,4}};
    ClipCamera(&a,p.position,false,&cam);
    CHECK(cam.position.z>3 && cam.position.z<3.12f);
    Items it={0};
    CHECK(Collect(&it,STONE,CAPACITY*128+1)==1);
    for(int i=0;i<CAPACITY;i++) CHECK(it.slots[i].count==128);
    for(int i=0;i<256;i++) CHECK(SpawnDrop(&it,DIRT,(Vector3){4,3,4}));
    CHECK(it.used==2);
    for(int i=0;i<60;i++) StepDrops(&it,&p,.02f);
    CHECK(it.used==2 && it.drops[0].sleeping);
    // Centre the pickup on the player so random horizontal scatter cannot
    // push it out of reach before its pickup delay expires.
    CHECK(SpawnDrop(&it,WOOD,(Vector3){4,1.5f,p.position.z}));
    it.slots[0]=(Stack){0};
    for(int i=0;i<25;i++) StepDrops(&it,&p,.02f);
    CHECK(it.slots[0].count==1 && it.slots[0].id==WOOD);
    p.position=(Vector3){4,.5f,4};
    it.slots[0]=(Stack){0};
    StepDrops(&it,&p,.01f);
    CHECK(it.picked && it.slots[0].count==128);
    for(int z=9;z<16;z++) for(int h=1;h<5;h++)
        a.cells[7][z][h]=a.cells[9][z][h]=STONE;
    p.position=(Vector3){4.25f,.5f,7.7f};
    for(int i=0;i<60;i++) StepPlayer(&p,(Controls){.movement={0,1}},1.f/60);
    CHECK(fabsf(p.position.z-6.28f)<.01f && p.position.y==.5f);
    Player fist=NewPlayer();
    for(int i=0;i<180;i++){
        StepPlayer(&fist,(Controls){.held=true},1.f/60);
        CHECK(fist.punch>0 && fist.punch<=PUNCH_TIME);
    }
    return 0;
}
