#include "smoke.h"
#include "workshop/electric.h"
#include "world/home.h"
#include "workshop/machine_parts.h"
#include "ui/inventory.h"
#include "raymath.h"
#include "rlgl.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
__declspec(dllimport) void __stdcall glFinish(void);
#endif

// Wait for GPU completion in benchmark mode only. Hidden windows can
// otherwise report just the cost of submitting commands to the driver.
static void FinishBenchFrame(void)
{
#ifdef _WIN32
    glFinish();
#endif
}

static int CompareMs(const void *a,const void *b)
{
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}

#define CHECK(condition) do { if (!(condition)) { \
    TraceLog(LOG_WARNING, "Failed at %s:%d: %s", __FILE__, __LINE__, #condition); return 2; \
} } while (0)

// All four corners must reach the rim, even with the small bevel.
// A round bowl of the same width fails this check.
static bool HasSquareRim(Model model, float halfWidth)
{
    if(model.meshCount!=1 || !model.meshes[0].vertices) return false;
    Mesh mesh=model.meshes[0];
    unsigned corners=0;
    for(int i=0;i<mesh.vertexCount;i++){
        const float *v=mesh.vertices+3*i;
        if(fabsf(v[0])>.9f*halfWidth && fabsf(v[2])>.9f*halfWidth)
            corners|=1u<<((v[0]>0)+2*(v[2]>0));
    }
    return corners==15;
}

// Check the rendered white silhouette as well as successful file export.
// Exclude bright blue sky and distant haze from the white silhouette.
static bool HasAvatar(Image frame, float left, float right, float top, float bottom)
{
    int count = 0;
    for (int y = (int)(top*frame.height); y < bottom*frame.height; y += 3) {
        for (int x = (int)(left*frame.width); x < right*frame.width; x += 3) {
            Color color = GetImageColor(frame, x, y);
            if (color.r > 229 && color.g > 229 && color.b > 229) count++;
        }
    }
    return count > 80;
}

static bool Capture(RelayGame *game, const char *file)
{
    BeginDrawing();
    RelayDraw(game);
    rlDrawRenderBatchActive();
    Image frame = LoadImageFromScreen();
    EndDrawing();
    bool ok = IsImageValid(frame) && ExportImage(frame, TextFormat("build/%s.png", file));
    if (ok && !game->inventory.open && !game->player.firstPerson){
        if(game->player.swimWeight>.9f) ok=HasAvatar(frame,.32f,.68f,.31f,.65f);
        else ok=HasAvatar(frame, .42f, .58f, .27f, .45f);
    }
    // Flame cores and blast flashes are intentionally white in the aiming area.
    bool hot=!strcmp(file,"fuse") || !strcmp(file,"blast");
    if(ok && hot){
        int warm=0;
        for(int y=0;y<frame.height;y+=3) for(int x=0;x<frame.width;x+=3){
            Color c=GetImageColor(frame,x,y);
            if(c.r>210 && c.g>55 && c.r>c.b+55) warm++;
        }
        ok=warm>120;
    }
    if (ok && !hot && game->player.firstPerson && !game->player.punch) {
        // The placement outline intentionally overlaps the central sky/terrain sample.
        if(game->mining.preview) ok=!HasAvatar(frame,.4f,.6f,.12f,.27f);
        // The waterfall next to the quenched block can reflect a white sky.
        // Sample inside the stone, excluding the adjacent moving water.
        else if(!strcmp(file,"quench")) ok=!HasAvatar(frame,.45f,.55f,.42f,.59f);
        else ok = !HasAvatar(frame, .4f, .6f, .32f, .59f);
        if (ok && !strcmp(file, "eyes")) {
            ok = HasAvatar(frame, .05f, .44f, .79f, .99f) && HasAvatar(frame, .56f, .95f, .79f, .99f);
        }
        if (ok && !strcmp(file, "feet")) ok = HasAvatar(frame, .4f, .6f, .73f, .82f);
    }
    // Same sealed room and camera. Sample the forearm and the floor in
    // shadow, away from flame sprites, the hotbar and the crosshair.
    if(ok && !strncmp(file,"room-",5)){
        bool lit=!strcmp(file,"room-lit");
        Color arm=GetImageColor(frame,frame.width*.32f,frame.height*.89f);
        Color floorShade=GetImageColor(frame,frame.width*.24f,frame.height*.71f);
        ok=lit ? arm.r>70 && arm.r>arm.b+30 && floorShade.r>40
               : arm.r<35 && floorShade.r<30;
    }
    UnloadImage(frame);
    return ok;
}

// Replay the same 8 x 8 field close to the camera. Wait for the GPU to
// finish, so reducing shader work is reflected in the measured frame time.
static int FireBench(RelayGame *g)
{
    FireSystem *s=&g->mining.fire;
    Terrain *t=&g->terrain;
    Camera3D cam={{48,19.5f,51.6f},{48,18,48},{0,1,0},58,CAMERA_PERSPECTIVE};
    for(int i=0;i<FIRE_LIMIT;i++){
        int x=92+i%8,z=92+i/8;
        s->slots[i]=(Fire){x+t->ox,35,z+t->oz,FLAME,1.6f,1,t->blocks.id[STONE],true,{0,1,0}};
    }
    double times[48];
    for(int k=-8;k<48;k++){
        double start=GetTime();
        for(int i=0;i<FIRE_LIMIT;i++) s->slots[i].age+=.016f;
        BeginDrawing();
        ClearBackground((Color){28,39,45,255});
        LightFire(s,&g->landscape,cam.position,cam.target,false);
        BeginMode3D(cam);
        DrawFire(s,t,cam);
        EndMode3D();
        if(k==-1){
            rlDrawRenderBatchActive();
            Image frame=LoadImageFromScreen();
            CHECK(ExportImage(frame,"build/fire-bench.png"));
            UnloadImage(frame);
        }
        EndDrawing();
        FinishBenchFrame();
        if(k>=0) times[k]=(GetTime()-start)*1000;
    }
    qsort(times,48,sizeof *times,CompareMs);
    TraceLog(LOG_INFO,"FIRE BENCH 64 flames median %.3f ms p95 %.3f ms",times[24],times[45]);
    return 0;
}

static int ShoreBench(RelayGame *game)
{
    if(getenv("RELAY_FULLHD")) SetWindowSize(1920,1080);
    TraceLog(LOG_INFO,"SHORE frame %d x %d",GetRenderWidth(),GetRenderHeight());
    Terrain *t=&game->terrain;
    int lake=0,lx=0,lz=0;
    for(int a=12;a<SIDE-12;a+=2) for(int b=12;b<SIDE-12;b+=2){
        int score=0;
        for(int i=-6;i<=6;i++) for(int j=-9;j<2;j++)
            score+=WaterAt(t,a+i,SEA_LEVEL-1,b+j)==WATER_SOURCE;
        if(score>lake){ lake=score; lx=a; lz=b; }
    }
    CHECK(lake>0);
    game->player.position=(Vector3){(lx+.5f)*BLOCK,(SEA_LEVEL+2)*BLOCK,(lz+.5f)*BLOCK};
    game->life.daylight=1;
    game->life.clock=.31f;
    game->view.pitch=-.37f;

    game->player.firstPerson=true;
    game->view.pitch=-.73f;
    Camera3D cam=PlayerCamera(&game->view,&game->player);
    for(int i=0;i<4;i++) StepFish(&game->life,&game->player,Vector3Zero(),.01f);
    for(int pass=0;pass<3;pass++){
        double ms[72];
        for(int k=-12;k<72;k++){
            double start=GetTime();
            BeginDrawing();
            ClearBackground(BLACK);
            if(pass==2) RelayDraw(game);
            else {
                BeginMode3D(cam);
                if(!pass) DrawWater(&game->landscape,t,cam,1,.31f);
                else DrawLandscape(&game->landscape,cam,game->player.position);
                EndMode3D();
            }
            if(k==-1 && pass==2){
                rlDrawRenderBatchActive();
                Image frame=LoadImageFromScreen();
                CHECK(ExportImage(frame,"build/shore.png"));
                UnloadImage(frame);
            }
            EndDrawing();
            FinishBenchFrame();
            if(k==-12 && !pass) TraceLog(LOG_INFO,"SHORE first look %.3f ms",(GetTime()-start)*1000);
            if(k>=0) ms[k]=(GetTime()-start)*1000;
        }
        qsort(ms,72,sizeof(double),CompareMs);
        TraceLog(LOG_INFO,"SHORE %d median %.3f ms p95 %.3f ms",pass,ms[36],ms[68]);
    }
    return 0;
}

// A freestanding test platform, far above the generated terrain. Never save it.
static bool Exhibit(RelayGame *g,Camera3D cam,const char *name)
{
    Landscape *s=&g->landscape;
    BeginDrawing();
    ClearBackground((Color){68,88,102,255});
    Shader sh=s->material.shader;
    SetShaderValue(sh,GetShaderLocation(sh,"daylight"),&g->life.daylight,SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh,GetShaderLocation(sh,"clockTime"),&g->life.clock,SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh,GetShaderLocation(sh,"flame"),(float[]){1},SHADER_UNIFORM_FLOAT);
    s->light.day=g->life.daylight;
    s->light.flicker=1;
    LightFire(&g->mining.fire,s,cam.position,g->player.position,false);
    UpdateShadows(s,g->life.clock);
    Shader sky=g->horizon.shader;
    SetShaderValue(sky,GetShaderLocation(sky,"daylight"),&g->life.daylight,SHADER_UNIFORM_FLOAT);
    SetShaderValue(sky,GetShaderLocation(sky,"clockTime"),&g->life.clock,SHADER_UNIFORM_FLOAT);
    DrawHorizon(&g->horizon,cam);
    BeginMode3D(cam);
    DrawLandscape(s,cam,g->player.position);
    DrawMachines(&g->machines,s,NULL,cam,NULL);
    DrawCircuit(g,cam);
    DrawHabitat(g,cam);
    DrawNight(&g->life.night,s,cam);
    DrawDrops(&g->items,&g->terrain,s,cam.position);
    DrawChips(&g->mining,&g->landscape);
    if(g->player.burning){
        Vector3 tint={1.35f,.62f,.26f};
        Shader av=g->avatar.asset.shader;
        SetShaderValue(av,GetShaderLocation(av,"localTint"),&tint,SHADER_UNIFORM_VEC3);
        SetShaderValue(av,GetShaderLocation(av,"lowTint"),&tint,SHADER_UNIFORM_VEC3);
        DrawAvatar(&g->avatar,&g->player,&g->view,s);
    }
    DrawBurning(g,cam);
    DrawWater(s,&g->terrain,cam,g->life.daylight,g->life.clock);
    DrawRain(g,cam);
    EndMode3D();
    rlDrawRenderBatchActive();
    Image frame=LoadImageFromScreen();
    EndDrawing();
    bool result=IsImageValid(frame) && ExportImage(frame,TextFormat("build/%s.png",name));
    UnloadImage(frame);
    return result;
}

static int Wilderness(RelayGame *g)
{
    Terrain *t=&g->terrain;
    Landscape *s=&g->landscape;
    g->life.daylight=1;g->life.clock=.33f;
    const unsigned char *id=t->blocks.id;
    Camera3D cam={{48,29,67},{48,10,42},{0,1,0},55,CAMERA_PERSPECTIVE};
    // The seed-63 headwater is located by its elevated source boundary.
    int rx=-1,rz=-1;
    for(int z=4;z<SIDE-4;z++) for(int x=4;x<SIDE-4;x++)
        if(WaterAt(t,x,22,z)==WATER_SOURCE && WaterAt(t,x,22,z+1)!=WATER_SOURCE && WaterAt(t,x,17,z+1) &&
           !BlockAt(t,x,22,z+1) && WaterAt(t,x+1,22,z)==WATER_SOURCE){
            rx=x;rz=z;
        }
    TraceLog(LOG_INFO,"WILDERNESS falls %d %d",rx,rz);
    CHECK(rx>=0);
    CHECK(WaterAt(t,rx,20,rz+1));
    for(int i=0;i<20;i++) StepWater(t,.10f);
    CHECK(WaterAt(t,rx,20,rz+1));
    PrepareLiquids(s,t);
    cam.position=(Vector3){(rx+.5f)*BLOCK+1,12.9f,rz*BLOCK+6};
    cam.target=(Vector3){rx*BLOCK,10,rz*BLOCK};
    g->player.position=cam.position;
    CHECK(Exhibit(g,cam,"waterfall"));
    cam.position=(Vector3){rx*BLOCK+7,26,rz*BLOCK+29};
    cam.target=(Vector3){rx*BLOCK,10,rz*BLOCK+9};
    g->player.position=cam.position;
    CHECK(Exhibit(g,cam,"valley"));
    // Sample distant real chunks, then reload the surrounding world at the site.
    for(int biome=0;biome<2;biome++){
        int best=0,bx=0,bz=0;
        for(int i=-13;i<=13;i++) for(int j=-13;j<=13;j++){
            t->ox=i*128;t->oz=j*128;
            GenerateChunk(t,96,96);
            int score=0;
            for(int x=96;x<112;x++) for(int z=96;z<112;z++){
                int y=HEIGHT-1;
                while(y && !BlockAt(t,x,y,z)) y--;
                if(!biome && BlockAt(t,x,y,z)==id[SNOW]) score+=y;
                if(biome && BlockAt(t,x,y,z)==id[SAND] && y>=22) score++;
                if(biome && BlockAt(t,x,y,z)==id[CACTUS]) score+=3;
            }
            if(score>best){best=score;bx=t->ox;bz=t->oz;}
        }
        CHECK(best>0);
        TraceLog(LOG_INFO,"WILDERNESS biome %d offset %d %d score %d",biome,bx,bz,best);
        t->ox=bx;t->oz=bz;
        memset(t->flowing,0,sizeof t->flowing);
        GenerateRegion(t);
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++) s->dirty[x][z]=true;
        s->light.dirty=true;t->revision++;
        SyncLighting(s,NULL,0);
        FlushEdits(s,t);PrepareLiquids(s,t);
        cam.position=biome?(Vector3){50,19,62}:(Vector3){21,37,71};
        cam.target=biome?(Vector3){51,12,45}:(Vector3){52,27,52};
        g->player.position=cam.position;
        CHECK(Exhibit(g,cam,biome?"desert":"peaks"));
    }
    return 0;
}

static int Gallery(RelayGame *g)
{
    Terrain *t=&g->terrain;
    Landscape *s=&g->landscape;
    const unsigned char *id=t->blocks.id;
    Player *p=&g->player;
    p->position=(Vector3){48.5f,32,52};
    g->life.daylight=1;g->life.clock=.32f;
    g->inventory.open=true;
    for(int j=0;j<4;j++) g->inventory.grid[(int[]){0,1,3,4}[j]]=ItemStack(id[PLANK],1);
    CHECK(Capture(g,"hand-four"));
    CHECK(MakeResult(&g->inventory,&t->blocks,true) && g->inventory.hand.id==id[BENCH]);
    g->inventory.hand=(Stack){0};g->inventory.open=false;
    for(int x=83;x<=110;x++) for(int z=85;z<=108;z++)
        CHECK(EditBlock(s,t,x,63,z,id[PLANK]));
    for(int x=83;x<=110;x++) for(int y=64;y<=69;y++)
        CHECK(EditBlock(s,t,x,y,86,id[MASONRY]));
    int row[]={STONE,MASONRY,ASHLAR,PLINTH,ROSETTE,STONE_STAIRS,BALUSTRADE,IRON_BLOCK,TITANIUM_BLOCK};
    for(int i=0;i<9;i++) CHECK(EditBlock(s,t,92+i,64,92,id[row[i]]));
    for(int i=0;i<10;i++){
        CHECK(EditBlock(s,t,92+i,64,89,id[PILLAR0+i]));
        CHECK(EditBlock(s,t,92+i,64,95,id[JOINERY0+i]));
    }
    CHECK(EditBlock(s,t,96,64,99,id[BUILDER]));
    CHECK(EditBlock(s,t,95,64,99,id[JOINERY2]));
    CHECK(EditBlock(s,t,97,64,99,id[CHEST]));
    CHECK(EditBlock(s,t,98,64,99,OrientedId(&t->blocks,FUNNEL,1)));
    CHECK(EditBlock(s,t,99,64,99,MachineId(&t->blocks,SHAFT,2)));
    CHECK(EditBlock(s,t,102,64,99,MachineId(&t->blocks,SHAFT,2)));
    g->items.slots[0]=ItemStack(id[BELT],1);
    CHECK(StartOrJoin(&g->machines,s,t,p,&g->items,(BlockPos){99,64,99}));
    CHECK(StartOrJoin(&g->machines,s,t,p,&g->items,(BlockPos){102,64,99}));
    CellEdit(t,97,64,92)->state=2;
    CellEdit(t,98,64,95)->state=2;
    FlushEdits(s,t);
    StepMachines(&g->machines,t,p,&g->items,&g->life.audio,NULL,.016f);
    Camera3D cam={{48.25f,33.66f,48.54f},{48.25f,32.16f,46.25f},{0,1,0},54,CAMERA_PERSPECTIVE};
    CHECK(Exhibit(g,cam,"materials-day"));
    cam.position=(Vector3){48.5f,33.44f,47.35f};cam.target=(Vector3){48.5f,32.21f,44.75f};
    CHECK(Exhibit(g,cam,"pillars"));
    cam.position.z=50.35f;cam.target.z=47.75f;
    CHECK(Exhibit(g,cam,"woodwork"));
    cam.position=(Vector3){50.25f,33.65f,51.66f};cam.target=(Vector3){49.45f,32.2f,49.75f};
    CHECK(Exhibit(g,cam,"workshop"));
    cam.position=(Vector3){48.76f,33.06f,50.56f};cam.target=(Vector3){48.25f,32.31f,49.75f};
    CHECK(Exhibit(g,cam,"tools"));
    cam.position=(Vector3){50.45f,32.86f,50.67f};cam.target=(Vector3){49.2f,32.23f,49.75f};
    CHECK(Exhibit(g,cam,"intake"));
    g->items.slots[0]=ItemStack(id[FILTER_LIST],1);
    g->items.slots[0].allow[0]=28;
    g->items.slots[0].allow[1]=id[FLEECE1];
    g->items.slots[1]=ItemStack(28,5);
    g->items.slots[2]=ItemStack(id[FLEECE1],3);
    g->items.selected=0;
    g->inventory.open=g->items.editingFilter=true;
    CHECK(Capture(g,"filter-list"));
    g->inventory.open=g->items.editingFilter=false;
    CHECK(UseFunnelFilter(CellEdit(t,98,64,99),&g->items,false));
    CHECK(Exhibit(g,cam,"filtered-intake"));
    g->life.daylight=0;g->life.clock=.75f;
    CHECK(EditBlock(s,t,96,64,93,id[TORCH]));
    StepMachines(&g->machines,t,p,&g->items,&g->life.audio,NULL,.016f);
    cam.position=(Vector3){48.25f,33.66f,48.54f};cam.target=(Vector3){48.25f,32.16f,46.25f};
    CHECK(Exhibit(g,cam,"materials-night"));
    for(int i=0;i<2;i++){
        g->life.night.enemies[i]=(Hunter){.kind=i,.hp=1.1f,.fade=1,.pos={48.5f+i*.85f,32,48.36f},.yaw=i?-.32f:.23f};
    }
    cam.position=(Vector3){48.93f,32.82f,49.64f};cam.target=(Vector3){48.93f,32.5f,48.36f};
    CHECK(Exhibit(g,cam,"nightwatch"));
    g->life.daylight=1;g->life.clock=.27f;
    StepNight(&g->life,p,Vector3Zero(),.12f);
    CHECK(g->life.night.enemies[0].burning && g->life.night.enemies[1].burning);
    CHECK(Exhibit(g,cam,"sunburn"));
    g->life.daylight=0;g->life.clock=.75f;
    for(int i=0;i<2;i++) g->life.night.enemies[i].burning=false;
    for(int i=0;i<2;i++){
        Hunter *a=&g->life.night.enemies[i];
        a->yaw=i?-.64f:.68f;
        a->windup=i?.13f:.35f;
        a->stride=i?-.9f:.9f;
    }
    cam.position=(Vector3){48.93f,32.69f,49.95f};
    CHECK(Exhibit(g,cam,"nightwatch-strike"));
    for(int i=0;i<2;i++){
        Hunter *a=&g->life.night.enemies[i];
        a->yaw=PI+(i?.48f:-.46f);
        a->windup=0;
    }
    CHECK(Exhibit(g,cam,"nightwatch-back"));
    g->life.night.enemies[0].hp=g->life.night.enemies[1].hp=0;
    for(int x=95;x<98;x++) for(int z=103;z<106;z++) CHECK(EditBlock(s,t,x,64,z,id[LAVA]));
    FlushEdits(s,t);
    p->position=(Vector3){48.25f,32,52.25f};p->heading=PI;p->firstPerson=false;
    StepHeat(p,.12f);
    CHECK(p->burning>0 && p->heat>.5f);
    cam.position=(Vector3){48.78f,33.27f,53.96f};cam.target=(Vector3){48.25f,32.5f,52.25f};
    CHECK(Exhibit(g,cam,"body-fire"));
    p->position.z=53.4f;
    StepHeat(p,.15f);
    cam.position=(Vector3){48.78f,32.93f,54.83f};
    cam.target=(Vector3){48.25f,32.5f,53.4f};
    CHECK(Exhibit(g,cam,"embers"));
    p->burning=0;
    g->life.daylight=1;g->life.clock=.32f;
    CHECK(EditBlock(s,t,101,64,105,id[MOTOR]));
    CHECK(EditBlock(s,t,102,64,105,id[SAW]));
    CHECK(EditBlock(s,t,102,63,106,AIR));
    CHECK(EditBlock(s,t,102,63,106,id[GRASS]));
    CHECK(EditBlock(s,t,102,64,106,id[SAPLING]));
    CHECK(EditBlock(s,t,104,64,105,MachineId(&t->blocks,SAW,6)));
    CHECK(EditBlock(s,t,105,64,105,id[MOTOR]));
    for(int y=64;y<68;y++) CHECK(EditBlock(s,t,106,y,105,id[CACTUS]));
    for(int y=64;y<67;y++){
        t->water[107][105][y]=WATER_SOURCE;
        CHECK(EditBlock(s,t,107,y,105,id[KELP]));
    }
    FlushEdits(s,t);
    StepMachines(&g->machines,t,p,&g->items,&g->life.audio,NULL,.09f);
    cam.position=(Vector3){51.21f,33.83f,55.76f};cam.target=(Vector3){52.12f,32.56f,52.95f};
    CHECK(Exhibit(g,cam,"tree-farm"));
    cam.position=(Vector3){51.93f,33,53.71f};cam.target=(Vector3){51.57f,32.29f,52.9f};
    CHECK(Exhibit(g,cam,"sawmill"));
    StepForestry(&g->machines,t,s,p,&g->items,&g->life,44);
    StepForestry(&g->machines,t,s,p,&g->items,&g->life,1);
    CHECK(IsRoot(t,102,64,106));
    FlushEdits(s,t);SyncLighting(s,NULL,0);
    cam.position=(Vector3){48.7f,34.32f,56.74f};cam.target=(Vector3){51.4f,33.83f,53};
    CHECK(Exhibit(g,cam,"pine-farm"));
    CHECK(EditBlock(s,t,88,67,103,id[STONE]));
    CHECK(EditBlock(s,t,88,68,103,id[SAND]));
    CHECK(EditBlock(s,t,88,69,103,id[GRAVEL]));
    cam.position=(Vector3){45.3f,33.37f,54.75f};cam.target=(Vector3){44.25f,33.38f,51.75f};
    FlushEdits(s,t);SyncLighting(s,NULL,0);
    CHECK(Exhibit(g,cam,"sand-supported"));
    CHECK(EditBlock(s,t,88,67,103,AIR));
    for(int i=0;i<47;i++){
        StepLoose(&g->mining,t,s,p,&g->items,&g->life.audio,1.f/60);
        if(i==25 || i==46){
            if(i==46) CHECK(!t->fallCount && BlockAt(t,88,64,103)==id[SAND] && BlockAt(t,88,65,103)==id[GRAVEL]);
            FlushEdits(s,t);SyncLighting(s,NULL,0);
            CHECK(Exhibit(g,cam,i==25?"sand-air":"sand-landed"));
        }
    }
    return 0;
}

static int Muson(RelayGame *g)
{
    Terrain *t=&g->terrain;
    const unsigned char *ids=t->blocks.id;
    g->life.daylight=1;g->life.clock=.31f;
    BlockPos door;
    CHECK(BuildHome(g,&door));
    StepMachines(&g->machines,t,&g->player,&g->items,&g->life.audio,NULL,.016f);
    Vector3 target={(door.x+.5f)*BLOCK,(door.y+3)*BLOCK,(door.z+.5f)*BLOCK};
    float direction=g->player.position.z>target.z?1:-1;
    Camera3D cam={Vector3Add(target,(Vector3){3,1.75f,10*direction}),target,{0,1,0},46,CAMERA_PERSPECTIVE};
    CHECK(Exhibit(g,cam,"home1"));
    for(int x=85;x<=108;x++) for(int z=88;z<103;z++)
        CHECK(EditBlock(&g->landscape,t,x,63,z,ids[PLANK]));
    int roles[]={MOTOR,COIL,NANO,BREAKER,BULB};
    int at[]={91,92,95,98,101};
    for(int i=0;i<5;i++){
        CHECK(EditBlock(&g->landscape,t,at[i],64,96,ids[roles[i]]));
        g->items.slots[0]=ItemStack(ids[CABLE],4);
        if(i>1){
            g->mining.target=(BlockPos){at[i-1],64,96};
            CHECK(WireClick(&g->mining,t,&g->items,&g->player,true));
            g->mining.target.x=at[i];
            CHECK(WireClick(&g->mining,t,&g->items,&g->player,true));
        }
    }
    CellEdit(t,98,64,96)->state=1;
    FlushEdits(&g->landscape,t);
    g->player.position=(Vector3){48,32,51};
    StepMachines(&g->machines,t,&g->player,&g->items,&g->life.audio,NULL,.016f);
    StepCircuit(g,.1f);
    CHECK(CellEdit(t,101,64,96)->powered);
    cam=(Camera3D){{49.68f,34.12f,53.52f},{48.17f,32.45f,48.25f},{0,1,0},39,CAMERA_PERSPECTIVE};
    CHECK(Exhibit(g,cam,"current"));
    g->player.firstPerson=true;
    g->player.position=(Vector3){48.25f,32,51.25f};
    g->items.slots[0]=ItemStack(27,2);
    RelayStep(g,(Controls){.swapHands=true},.016f);
    CHECK(g->items.offhand.id==27 && !g->items.slots[0].count);
    g->items.slots[0]=ItemStack(SWORD,1);
    RelayStep(g,(Controls){0},.016f);
    CHECK(g->player.toss>0);
    RelayStep(g,(Controls){.swapHands=true},.016f);
    CHECK(g->items.offhand.id==SWORD && g->items.slots[0].id==27);
    CHECK(EditBlock(&g->landscape,t,96,65,99,ids[STONE]));
    CHECK(EditBlock(&g->landscape,t,96,65,98,ids[PLANK]));
    Camera3D reach={{48.25f,32.707f,51.25f},{48.25f,32.707f,49},{0,1,0},50,CAMERA_PERSPECTIVE};
    Mine(&g->mining,&g->machines,t,&g->landscape,&g->player,reach,&g->items,&g->life,(Controls){.dropAll=true,.place=true},.016f);
    CHECK(g->items.lifted.id==ids[STONE] && !BlockAt(t,96,65,99));
    Mine(&g->mining,&g->machines,t,&g->landscape,&g->player,reach,&g->items,&g->life,(Controls){.place=true},.016f);
    CHECK(!g->items.lifted.count && BlockAt(t,96,65,99)==ids[STONE]);
    for(int x=20;x<SIDE-20;x++) for(int z=20;z<SIDE-20;z++) for(int y=SEA_LEVEL;y<HEIGHT-4;y++){
        if(BlockAt(t,x,y,z)!=ids[JUNGLE] || BlockAt(t,x,y+2,z)) continue;
        g->player.position=(Vector3){x*BLOCK,(y+1)*BLOCK,z*BLOCK};
        g->weather.manual=4;
        for(int i=0;i<40;i++) StepWeather(g,.1f);
        CHECK(g->weather.jungle && g->weather.intensity==3);
        g->life.daylight=.41f;
        SetShaderValue(g->horizon.shader,GetShaderLocation(g->horizon.shader,"rain"),&g->weather.intensity,SHADER_UNIFORM_FLOAT);
        cam.position=Vector3Add(g->player.position,(Vector3){0,1.4f,0});
        cam.target=Vector3Add(cam.position,(Vector3){4,1,3});
        CHECK(Exhibit(g,cam,"muson"));
        return 0;
    }
    CHECK(false);
    return 0;
}

int RunSmokeTests(RelayGame *game)
{
    if (!DirectoryExists("build")) CHECK(MakeDirectory("build") == 0);
    if(getenv("RELAY_MUSON")) return Muson(game);
    if(getenv("RELAY_WILDERNESS")) return Wilderness(game);
    if(getenv("RELAY_GALLERY")) return Gallery(game);
    if(getenv("RELAY_SHORE")) return ShoreBench(game);
    if(getenv("RELAY_FIRE_BENCH")) return FireBench(game);
    CHECK(Capture(game, "frame0"));
    if(getenv("RELAY_BENCH") && !strcmp(getenv("RELAY_BENCH"),"1")){
        game->landscape.fullFaces=getenv("RELAY_FULL_FACES")!=NULL;
        Camera3D cam=PlayerCamera(&game->view,&game->player);
        FinishBenchFrame();
        for(int pass=0;pass<3;pass++){
            double start=GetTime();
            for(int j=0;j<32;j++){
                BeginDrawing();
                if(pass==2) RelayDraw(game);
                else {
                    ClearBackground(BLACK);
                    BeginMode3D(cam);
                    if(pass==0) DrawWater(&game->landscape,&game->terrain,cam,1,.25f);
                    else DrawLandscape(&game->landscape,cam,game->player.position);
                    EndMode3D();
                }
                EndDrawing();
                FinishBenchFrame();
            }
            TraceLog(LOG_INFO,"BENCH %d %.3f ms",pass,(GetTime()-start)*1000/32);
        }
        game->player.flying=true;
        game->player.position.y=33;
        game->view.pitch=-.58f;
        double sum=0,peak=0,stream=0,times[180];
        int shifts=0;
        for(int i=0;i<180;i++){
            int z=game->terrain.oz;
            double start=GetTime();
            RelayStep(game,(Controls){.movement={0,1},.sprint=true},1.f/60);
            double stepCost=GetTime()-start;
            bool ready=!game->landscape.light.dirty && !game->landscape.light.upload;
            BeginDrawing();
            RelayDraw(game);
            EndDrawing();
            FinishBenchFrame();
            if(game->terrain.oz!=z) TraceLog(LOG_INFO,"BENCH stream ready %d update %.2f draw %.2f",ready,stepCost*1000,(GetTime()-start-stepCost)*1000);
            double ms=(GetTime()-start)*1000;
            if(game->terrain.oz!=z){ shifts++; stream+=ms; }
            if(ms>peak) peak=ms;
            times[i]=ms;
            sum+=ms;
        }
        qsort(times,180,sizeof *times,CompareMs);
        TraceLog(LOG_INFO,"BENCH p95 %.2f ms, p99 %.2f ms",times[170],times[178]);
        TraceLog(LOG_INFO,"BENCH flight %.2f ms, peak %.2f, %d shifts %.2f ms",sum/180,peak,shifts,stream/(shifts?shifts:1));
        return 0;
    }
    CHECK(!IsAudioDeviceReady());
    CHECK(!IsAudioStreamValid(game->life.audio.stream));
    for(int i=0;i<4;i++) CHECK(!IsMusicValid(game->life.ambience[i]));
    game->player.yaw = PI - .48f;
    game->view.pitch = .12f;
    CHECK(Capture(game, "front"));
    SpawnPlayer(game);
    game->view = NewViewRig();
    RelayStep(game, (Controls){.toggleView = true}, 1.0f/60);
    CHECK(Capture(game, "eyes"));
    game->view.pitch = -.72f;
    CHECK(Capture(game, "down"));
    game->view.pitch = -1.48f;
    CHECK(Capture(game, "feet"));
    game->view.pitch = .84f;
    CHECK(Capture(game, "up"));
    game->view.pitch = .1f;
    SpawnPlayer(game);
    game->player.movement=1;
    game->player.yaw=PI/2;
    for (int i = 0; i < 8; i++) {
        game->player.sprint = i >= 4;
        game->player.stepPhase = (i % 4)*.125f;
        char name[24];
        snprintf(name,sizeof name,"stride%d",i);
        CHECK(Capture(game,name));
    }
    SpawnPlayer(game);
    game->view = NewViewRig();
    for (int i = 1; i <= 740; i++) {
        Controls input = {.movement = {0, i < 430}, .sprint = i > 60, .toggleView = i == 100 || i == 200};
        RelayStep(game, input, 1.0f/60);
        if (i == 36) CHECK(Capture(game, "frame36"));
        if (i == 100) CHECK(game->player.firstPerson);
        if (i == 105) CHECK(Capture(game, "frame105"));
        if (i == 200) CHECK(!game->player.firstPerson);
        if (i == 260) CHECK(Capture(game, "frame260"));
        if (i == 425) CHECK(game->player.hunger<1);
        if (i == 740) CHECK(game->player.health>0);
    }
    SpawnPlayer(game);
    game->view=NewViewRig();
    RelayStep(game,(Controls){.click=true,.toggleView=true},.01f);
    for(int i=0;i<18;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(game->player.punch>0 && game->mining.elapsed==0);
    CHECK(Capture(game,"punch"));
    for(int i=0;i<30;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(!game->player.punch);
    game->view.pitch=-.76f;
    for(int i=0;i<12;i++) RelayStep(game,(Controls){.held=true},.01f);
    CHECK(game->mining.elapsed>.1f);
    RelayStep(game,(Controls){0},.01f);
    CHECK(!game->mining.elapsed);
    int x=game->mining.x,y=game->mining.y,z=game->mining.z;
    int id=BlockAt(&game->terrain,x,y,z);
    CHECK(id==game->terrain.blocks.id[GRASS]);
    float seconds=game->terrain.blocks.byId[id].seconds;
    int ticks=(int)ceilf(seconds*100);
    for(int i=0;i<ticks-1;i++) RelayStep(game,(Controls){.held=true},.01f);
    CHECK(BlockAt(&game->terrain,x,y,z)==id);
    CHECK(Capture(game,"cracks"));
    for(int i=0;i<2;i++) RelayStep(game,(Controls){.held=true},.01f);
    CHECK(!BlockAt(&game->terrain,x,y,z));
    CHECK(Capture(game,"broken"));
    CHECK(game->items.used==1);
    for(int i=0;i<55;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(game->items.used==1 && game->items.slots[0].count==0);
    Vector3 old=game->player.position;
    game->player.position=game->items.drops[0].pos;
    game->player.position.y-=.08f;
    RelayStep(game,(Controls){0},.01f);
    CHECK(game->items.picked);
    game->player.position=old;
    game->view.pitch=0;
    CHECK(game->items.used==0 && game->items.slots[0].count==1);
    CHECK(Capture(game,"collected"));
    game->view.pitch=-.76f;
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(BlockAt(&game->terrain,x,y,z)==id && game->items.slots[0].count==0);
    const BlockFactory *factory=&game->terrain.blocks;
    strcpy(game->chat.line,"!mode 1");
    CHECK(SubmitChat(game) && game->player.creative);
    game->inventory.open=true;
    game->items.builder=true;
    game->inventory.grid[0]=ItemStack(factory->id[STONE],1);
    CHECK(Capture(game,"stonework"));
    game->inventory.grid[0]=ItemStack(factory->id[PLANK],1);
    CHECK(Capture(game,"joinery"));
    game->inventory.grid[0]=(Stack){0};
    game->items.builder=false;
    CHECK(Capture(game,"creative"));
    game->inventory.category=6;
    CHECK(Capture(game,"mob-eggs"));
    game->inventory.category=3;
    game->inventory.filter=1;
    CHECK(Capture(game,"mechanical"));
    game->inventory.filter=3;
    CHECK(Capture(game,"production"));
    game->inventory.filter=0;
    CHECK(Capture(game,"technology"));
    game->inventory.category=game->inventory.filter=0;
    ClickCatalog(&game->inventory,factory->id[MOTOR],true);
    CHECK(Capture(game,"creative-carry"));
    ClickCatalog(&game->inventory,factory->id[PIPE],false);
    CHECK(!game->inventory.hand.count && game->inventory.origin==-1);
    game->inventory.open=false;
    RelayStep(game,(Controls){.click=true},.01f);
    CHECK(!BlockAt(&game->terrain,x,y,z) && !game->items.used);
    CHECK(SetBlock(&game->landscape,&game->terrain,x,y,z,factory->id[FURNACE]));
    Kiln *stored=OpenKiln(&game->items,&game->terrain,x,y,z);
    CHECK(stored);
    stored->fuel=ItemStack(factory->id[LUMP],3);
    RelayStep(game,(Controls){.click=true},.01f);
    CHECK(!BlockAt(&game->terrain,x,y,z) && !game->items.used && !stored->fuel.count);
    CHECK(game->items.slots[0].id==factory->id[LUMP] && game->items.slots[0].count==3);
    game->items.slots[0]=ItemStack(factory->id[COAL],1);
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(BlockAt(&game->terrain,x,y,z)==factory->id[COAL] && game->items.slots[0].count==1);
    strcpy(game->chat.line,"!mode 0");
    CHECK(SubmitChat(game) && !game->player.creative);
    CHECK(game->items.slots[0].id==factory->id[COAL] && game->items.slots[0].count==1);
    game->items.slots[0]=(Stack){0};
    for(int i=0;i<165 && BlockAt(&game->terrain,x,y,z);i++)
        RelayStep(game,(Controls){.held=true},.01f);
    CHECK(game->items.used==1 && game->items.drops[0].stack.id==factory->id[LUMP]);
    for(int i=0;i<40;i++) RelayStep(game,(Controls){0},.01f);
    game->player.position=game->items.drops[0].pos;
    game->player.position.y-=.08f;
    RelayStep(game,(Controls){0},.01f);
    CHECK(!game->items.used && game->items.slots[0].id==factory->id[LUMP]);
    game->player.position=old;
    CHECK(!CanPlace(&game->items,&game->terrain,&game->player,x,y,z));
    game->items.slots[0]=(Stack){0};
    CHECK(SetBlock(&game->landscape,&game->terrain,x,y,z,id));
    for(int role=1;role<=FURNACE;role++) CHECK(!Collect(&game->items,factory->id[role==COAL?LUMP:role],role*3));
    RelayStep(game,(Controls){.slot=4},.01f);
    CHECK(game->items.selected==3);
    CHECK(Capture(game,"hotbar"));
    game->view.pitch=0;
    RelayStep(game,(Controls){.slot=5},.01f);
    CHECK(Capture(game,"timber"));
    game->player.firstPerson=false;
    game->player.yaw=PI-.6f;
    CHECK(Capture(game,"carry"));
    for(int k=9;k<=19;k++) CHECK(Collect(&game->items,k,1)==0);
    game->inventory.open=true;
    game->inventory.near=true;
    for(int i=0;i<9;i++) { int id=Ingredient(&game->terrain.blocks,recipes[7].pattern[i]); game->inventory.grid[i]=ItemStack(id,!!id); }
    CHECK(Capture(game,"inventory"));
    game->inventory.gear=true;
    for(int k=0;k<CAPACITY;k++) if(game->items.slots[k].id>=16 && game->items.slots[k].id<=19)
        CHECK(Wear(&game->items,k));
    CHECK(Capture(game,"outfit"));
    CHECK(TakeOff(&game->items,1));
    CHECK(TakeOff(&game->items,2));
    CHECK(Capture(game,"wear"));
    game->inventory.open=false;
    game->player.carried=48;
    game->player.yaw=PI-.6f;
    game->player.punch=.53f*PUNCH_TIME;
    CHECK(Capture(game,"sword-front"));
    game->player.carried=ROCK_PICK;
    game->player.yaw=PI/2;
    game->player.punch=.69f*PUNCH_TIME;
    CHECK(Capture(game,"pick-side-lift"));
    game->player.punch=.415f*PUNCH_TIME;
    CHECK(Capture(game,"pick-side-hit"));
    game->player.punch=0;
    game->player.yaw=PI-.6f;
    CHECK(Capture(game,"pick"));
    game->player.firstPerson=true;
    game->player.yaw=0;
    CHECK(Capture(game,"pick-eye"));
    game->player.punch=.69f*PUNCH_TIME;
    CHECK(Capture(game,"pick-windup"));
    game->player.punch=.415f*PUNCH_TIME;
    CHECK(Capture(game,"pick-hit"));
    game->view.pitch=-.83f;
    CHECK(Capture(game,"pick-down-hit"));
    game->player.punch=0;
    CHECK(Capture(game,"pick-down"));
    game->view.pitch=-1.48f;
    CHECK(Capture(game,"pick-feet"));
    game->view.pitch=1.25f;
    CHECK(Capture(game,"pick-up"));
    game->view.pitch=0;
    game->player.carried=STICK;
    CHECK(Capture(game,"stick-eye"));
    game->view.pitch=0;
    game->player.carried=48;
    CHECK(Capture(game,"sword-eye"));
    for(int i=0;i<3;i++){
        game->player.punch=PUNCH_TIME*(.735f-.205f*i);
        CHECK(Capture(game,i==0?"slash-wind":i==1?"slash-contact":"slash-end"));
    }
    game->player.punch=0;
    game->player.carried=39;
    CHECK(Capture(game,"shovel-eye"));
    game->player.punch=.43f*PUNCH_TIME;
    game->player.carried=39;
    CHECK(Capture(game,"shovel-dig"));
    SpawnPlayer(game);
    game->view=NewViewRig();
    game->player.heading=PI/2;
    game->player.punch=PUNCH_TIME*.56f;
    CHECK(Capture(game,"strike-side"));
    game->player.punch=0;
    game->player.climb=.59f;
    game->player.position.y+=BLOCK;
    CHECK(Capture(game,"stair-side"));
    CHECK(SetBlock(&game->landscape,&game->terrain,x,y,z,AIR));
    int original=game->terrain.ox;
    for(int sign=-1;sign<=1;sign+=2) for(int k=0;k<15;k++)
        StreamTerrain(&game->terrain,&game->landscape,(Vector3){48+sign*7,10,48});
    CHECK(game->terrain.ox==original && BlockAt(&game->terrain,x,y,z)==AIR);
    CHECK(BlockAt(&game->terrain,x+1,y,z)==id);
    CHECK(SetBlock(&game->landscape,&game->terrain,x,y,z,id));
    SpawnPlayer(game);
    game->view=NewViewRig();
    game->player.firstPerson=true;
    game->view.pitch=-.28f;
    Animal originalAnimals[HERD];
    memcpy(originalAnimals,game->life.animals,sizeof originalAnimals);
    for(int i=4;i<HERD;i++) game->life.animals[i].rest=1;
    for(int i=0;i<4;i++){
        CHECK(game->life.body[i].meshes[0].colors && IsModelValid(game->life.hind[i]));
        Animal *a=&game->life.animals[i];
        a->rest=0; a->hp=1; a->type=i;
        a->pos=Vector3Add(game->player.position,(Vector3){-1.69f+1.16f*i,0,-2.65f});
        a->yaw=i%2?-.72f:1.08f; a->moving=false;
    }
    CHECK(Capture(game,"pasture"));
    for(int i=0;i<HERD;i++) game->life.animals[i].rest=8;
    Animal *sheep=&game->life.animals[2];
    *sheep=(Animal){.hp=1,.type=2,.wait=4,.pos=Vector3Add(game->player.position,(Vector3){0,0,-1.55f})};
    game->items.selected=0;
    game->items.slots[0]=ItemStack(SWORD,1);
    game->view.pitch=-.232f;
    RelayStep(game,(Controls){.click=true},.01f);
    CHECK(sheep->hp==1);
    for(int i=0;i<21;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(sheep->hurt>0 && sheep->hp>0 && sheep->hp<1);
    CHECK(Capture(game,"sheep-hit"));
    for(int i=0;i<8;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(Capture(game,"sheep-sparks"));
    for(int i=0;i<16;i++) RelayStep(game,(Controls){0},.01f);
    sheep->pos=Vector3Add(game->player.position,(Vector3){0,0,-1.55f});
    sheep->startle=0; sheep->moving=false; sheep->wait=2;
    RelayStep(game,(Controls){.click=true},.01f);
    for(int i=0;i<21;i++) RelayStep(game,(Controls){0},.01f);
    CHECK(sheep->rest>0 && game->items.used>=2);
    int meat=0,wool=0;
    for(int i=0;i<game->items.used;i++){
        Stack drop=game->items.drops[i].stack;
        if(drop.id==53) meat+=drop.count;
        if(drop.id==game->terrain.blocks.id[WOOL]) wool+=drop.count;
    }
    CHECK(meat==1 && wool>=1 && wool<=3);
    game->items.used=0;
    memset(game->mining.chips,0,sizeof game->mining.chips);
    game->player.punch=game->player.guard=0;
    memcpy(game->life.animals,originalAnimals,sizeof originalAnimals);
    int sx=game->player.position.x/BLOCK,sy=game->player.position.y/BLOCK,sz=game->player.position.z/BLOCK;
    game->items.selected=0;
    for(int i=0;i<4;i++){
        game->player.yaw=i*PI*.5f;
        Footprint fp=FurnitureFootprint(BENCH,game->player.yaw);
        game->items.slots[0]=ItemStack(game->terrain.blocks.id[BENCH],1);
        CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy,sz-3));
        CHECK(BlockAt(&game->terrain,sx+fp.dx,sy,sz-3+fp.dz)==game->terrain.blocks.id[fp.second]);
        CHECK(SetBlock(&game->landscape,&game->terrain,sx,sy,sz-3,AIR));
        CHECK(SetBlock(&game->landscape,&game->terrain,sx+fp.dx,sy,sz-3+fp.dz,AIR));
    }
    game->player.yaw=0;
    game->items.slots[0]=ItemStack(game->terrain.blocks.id[BED],1);
    game->view.pitch=-.43f;
    RelayStep(game,(Controls){0},.01f);
    CHECK(game->mining.preview && game->mining.plan.dz==-1);
    CHECK(Capture(game,"bed-preview"));
    CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy,sz-3));
    game->view.pitch=-.28f;
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->life.notice>0 && !game->life.sleep);
    game->life.clock=.74f;
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->life.sleep>0);
    for(int j=0;j<41;j++) RelayStep(game,(Controls){0},.05f);
    CHECK(game->life.daylight>.95f && !game->life.sleep);
    CHECK(Capture(game,"bed-morning"));
    for(int i=0;i<22;i++) RelayStep(game,(Controls){.held=true},.05f);
    CHECK(!BlockAt(&game->terrain,sx,sy,sz-3) && !BlockAt(&game->terrain,sx,sy,sz-4));
    game->player.punch=game->player.guard=0;
    game->items.slots[0]=ItemStack(game->terrain.blocks.id[BENCH],1);
    game->view.pitch=-.43f;
    RelayStep(game,(Controls){0},.01f);
    CHECK(game->mining.preview);
    CHECK(Capture(game,"table-preview"));
    game->view.pitch=-.28f;
    CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx-2,sy,sz-3));
    game->mining.preview=false;
    CHECK(BlockAt(&game->terrain,sx-1,sy,sz-3)==game->terrain.blocks.id[TABLE_END]);
    CHECK(NearbyBench(&game->player));
    game->items.slots[0]=ItemStack(game->terrain.blocks.id[FURNACE],1);
    CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy,sz-3));
    CHECK(Capture(game,"stations"));
    game->player.hunger=.5f;
    game->items.slots[0]=ItemStack(53,1);
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->items.active && game->inventory.open);
    CHECK(game->items.slots[0].count==1);
    game->items.slots[0]=(Stack){0};
    game->items.active->fuel=ItemStack(game->terrain.blocks.id[LUMP],5);
    game->items.active->input=ItemStack(game->terrain.blocks.id[TITANIUM],5);
    StepKilns(&game->items,&game->terrain.blocks,2);
    StepKilns(&game->items,&game->terrain.blocks,1);
    CHECK(game->items.active->output.id==29);
    CHECK(Capture(game,"furnace"));
    game->items.active->input=ItemStack(53,1);
    game->items.active->output=(Stack){0};
    game->items.active->progress=0;
    StepKilns(&game->items,&game->terrain.blocks,2);
    CHECK(game->items.active->output.id==54);
    game->items.slots[0]=game->items.active->output;
    game->items.active->output=(Stack){0};
    game->items.active=NULL;
    game->inventory.open=false;
    game->view.pitch=.25f;
    game->player.hunger=.4f;
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->player.hunger>.8f && !game->items.slots[0].count);
    game->life.clock=.75f;
    game->view.pitch=.08f;
    RelayStep(game,(Controls){0},.01f);
    CHECK(game->life.daylight<.05f);
    CHECK(Capture(game,"night"));
    game->items.slots[0]=ItemStack(game->terrain.blocks.id[TORCH],1);
    RelayStep(game,(Controls){0},.01f);
    CHECK(Capture(game,"torch-hand"));
    CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy+1,sz-3));
    RelayStep(game,(Controls){0},.01f);
    CHECK(Capture(game,"torch-placed"));
    CHECK(SetBlock(&game->landscape,&game->terrain,sx,sy+1,sz-3,AIR));
    for(int axis=1;axis<=4;axis++){
        int u=sx-TorchX(axis),w=sz-3-TorchZ(axis);
        int wall=WALL_TORCH+axis;
        game->items.slots[0]=ItemStack(game->terrain.blocks.id[TORCH],1);
        CHECK(!BlockAt(&game->terrain,u,sy+1,w));
        CHECK(!PlaceOriented(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy+1,sz-3,wall));
        CHECK(SetBlock(&game->landscape,&game->terrain,u,sy+1,w,game->terrain.blocks.id[GOLD_ORE]));
        CHECK(PlaceOriented(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy+1,sz-3,wall));
        CHECK(BlockAt(&game->terrain,sx,sy+1,sz-3)==wall);
        if(axis==3){
            StepMachines(&game->machines,&game->terrain,&game->player,&game->items,&game->life.audio,NULL,0);
            CHECK(Capture(game,"wall-torch"));
        }
        CHECK(SetBlock(&game->landscape,&game->terrain,sx,sy+1,sz-3,AIR));
        CHECK(SetBlock(&game->landscape,&game->terrain,u,sy+1,w,AIR));
    }
    game->inventory.open=game->inventory.gear=true;
    for(int i=0;i<4;i++) game->items.equipped[i]=49+i;
    game->life.daylight=1;
    game->player.firstPerson=false;
    CHECK(Capture(game,"diamond-armor"));
    game->inventory.open=game->inventory.gear=false;
    game->player.firstPerson=true;
    game->life.daylight=0;
    game->chat.open=true;
    memset(game->items.slots,0,sizeof game->items.slots);
    strcpy(game->chat.line,"!give");
    CHECK(Capture(game,"give-menu"));
    CHECK(CompleteChat(game) && !strcmp(game->chat.line,"!give tnt "));
    strcat(game->chat.line,"12");
    CHECK(SubmitChat(game) && game->items.slots[0].count==12);
    strcpy(game->chat.line,"!give lighter");
    CHECK(SubmitChat(game) && game->items.slots[1].id==factory->id[LIGHTER]);
    game->chat.open=false;
    game->items.selected=0;
    CHECK(Place(&game->items,&game->landscape,&game->terrain,&game->player,sx,sy+1,sz-3));
    game->view.pitch=0;
    RelayStep(game,(Controls){.slot=2,.place=true},.01f);
    CHECK(IsBurning(&game->mining.fire,&game->terrain,sx,sy+1,sz-3));
    CHECK(!Ignite(&game->mining.fire,&game->terrain,sx,sy+1,sz-3));
    for(int i=0;i<30;i++) StepFire(game,.05f);
    CHECK(Capture(game,"fuse"));
    for(int i=0;i<29;i++) StepFire(game,.05f);
    CHECK(BlockAt(&game->terrain,sx,sy+1,sz-3)==factory->id[TNT]);
    game->player.position.z+=2.1f;
    game->view.pitch=-.08f;
    StepFire(game,.05f);
    CHECK(!BlockAt(&game->terrain,sx,sy+1,sz-3));
    CHECK(!BlockAt(&game->terrain,sx,sy-1,sz-3));
    CHECK(BlockAt(&game->terrain,sx,sy,sz-3)==factory->id[FURNACE]);
    StepFire(game,.19f);
    CHECK(Capture(game,"blast"));
    StepFire(game,.64f);
    CHECK(Capture(game,"smoke"));
    CHECK(Ignite(&game->mining.fire,&game->terrain,sx,sy,sz-3));
    CHECK(IsBurning(&game->mining.fire,&game->terrain,sx,sy,sz-3));
    StepFire(game,6.f);
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx,sy,sz-3));
    CHECK(BlockAt(&game->terrain,sx,sy,sz-3)==factory->id[FURNACE]);
    int tnt=factory->id[TNT];
    CHECK(SetBlock(&game->landscape,&game->terrain,sx,sy+1,sz-3,tnt));
    CHECK(SetBlock(&game->landscape,&game->terrain,sx+1,sy+1,sz-3,tnt));
    CHECK(Ignite(&game->mining.fire,&game->terrain,sx,sy+1,sz-3));
    StepFire(game,3.f);
    CHECK(game->mining.fire.shake>0);
    CHECK(IsBurning(&game->mining.fire,&game->terrain,sx+1,sy+1,sz-3));
    StepFire(game,2.9f);
    CHECK(BlockAt(&game->terrain,sx+1,sy+1,sz-3)==tnt);
    StepFire(game,.1f);
    CHECK(!BlockAt(&game->terrain,sx+1,sy+1,sz-3));
    // Enclosed room with a raised step obstructing the line to the fire.
    StepFire(game,6);
    game->player.position=(Vector3){(sx+.5f)*BLOCK,sy*BLOCK,(sz+.5f)*BLOCK};
    game->player.yaw=game->player.heading=0;
    game->view.pitch=-.24f;
    game->items.used=0;
    game->chat.ttl=0;
    memset(game->player.armor,0,sizeof game->player.armor);
    memset(game->mining.chips,0,sizeof game->mining.chips);
    for(int a=-5;a<=5;a++) for(int b=-7;b<=3;b++) for(int c=-1;c<=4;c++){
        int block=(a==-5 || a==5 || b==-7 || b==3 || c==-1 || c==4 ||
                  (c==0 && a==-1 && b==-3))?factory->id[STONE]:AIR;
        game->terrain.cells[sx+a][sz+b][sy+c]=block;
        game->landscape.dirty[(sx+a)/CHUNK][(sz+b)/CHUNK]=true;
    }
    game->landscape.light.dirty=true;
    FlushEdits(&game->landscape,&game->terrain);
    for(int i=0;i<HERD;i++) game->life.animals[i].pos.x=0;
    CHECK(Capture(game,"room-dark"));
    CHECK(Ignite(&game->mining.fire,&game->terrain,sx,sy-1,sz-4));
    StepFire(game,.4f);
    CHECK(Capture(game,"room-lit"));
    StepFire(game,6.f);
    CHECK(Capture(game,"room-extinguished"));
    for(int a=1;a<=3;a++){
        CHECK(EditBlock(&game->landscape,&game->terrain,sx+a,sy-1,sz-4,AIR));
        CHECK(EditBlock(&game->landscape,&game->terrain,sx+a,sy-1,sz-4,factory->id[PLANK]));
    }
    FlushEdits(&game->landscape,&game->terrain);
    CHECK(Ignite(&game->mining.fire,&game->terrain,sx,sy-1,sz-4));
    StepFire(game,1);
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx+1,sy-1,sz-4));
    StepFire(game,.5f);
    CHECK(IsBurning(&game->mining.fire,&game->terrain,sx+1,sy-1,sz-4));
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx-1,sy-1,sz-4));
    StepFire(game,1.5f);
    StepFire(game,1.5f);
    CHECK(IsBurning(&game->mining.fire,&game->terrain,sx+2,sy-1,sz-4));
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx+3,sy-1,sz-4));
    CHECK(Capture(game,"ground-flames"));
    CHECK(EditBlock(&game->landscape,&game->terrain,sx+1,sy-1,sz-4,AIR));
    CHECK(EditBlock(&game->landscape,&game->terrain,sx+2,sy,sz-4,factory->id[STONE]));
    StepFire(game,.01f);
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx+1,sy-1,sz-4));
    CHECK(!IsBurning(&game->mining.fire,&game->terrain,sx+2,sy-1,sz-4));
    FlushEdits(&game->landscape,&game->terrain);
    game->items.slots[0]=ItemStack(factory->id[WATER_BUCKET],1);
    game->items.selected=0;
    game->view.pitch=-.72f;
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->items.slots[0].id==factory->id[BUCKET]);
    RelayStep(game,(Controls){.place=true},.01f);
    CHECK(game->items.slots[0].id==factory->id[WATER_BUCKET]);
    game->items.selected=1;
    game->player.carried=factory->id[LIGHTER];
    FireSystem *fires=&game->mining.fire;
    Terrain *t=&game->terrain;
    StepFire(game,7);
    for(int i=-1;i<=1;i++){
        CHECK(IgniteFace(fires,t,sx+i,sy+1,sz-7,(Vector3){0,0,1}));
        CHECK(IgniteFace(fires,t,sx+i,sy+4,sz-4,(Vector3){0,-1,0}));
    }
    game->view.pitch=.14f;
    StepFire(game,.95f);
    CHECK(Capture(game,"wall-ceiling"));
    game->items.slots[0]=ItemStack(factory->id[WATER_BUCKET],1);
    game->items.selected=0;
    CHECK(UseBucket(&game->items,t,sx,sy+3,sz-4));
    StepFire(game,.1f);
    CHECK(!IsBurning(fires,t,sx,sy+4,sz-4));
    for(int i=0;i<10;i++){ StepWater(t,.1f); StepFire(game,.1f); }
    game->player.carried=factory->id[BUCKET];
    game->view.pitch=-.18f;
    CHECK(Capture(game,"water-stream"));
    CHECK(UseBucket(&game->items,t,sx,sy+3,sz-4));
    StepFire(game,7);
    int lake=0,lx=0,lz=0;
    for(int a=12;a<SIDE-12;a+=2) for(int b=12;b<SIDE-12;b+=2){
        int score=0;
        for(int i=-6;i<=6;i++) for(int j=-9;j<2;j++)
            score+=WaterAt(t,a+i,SEA_LEVEL-1,b+j)==WATER_SOURCE;
        if(score>lake){ lake=score; lx=a; lz=b; }
    }
    CHECK(lake>0);
    game->player.position=(Vector3){(lx+.5f)*BLOCK,(SEA_LEVEL+2)*BLOCK,(lz+.5f)*BLOCK};
    game->life.daylight=1;
    game->life.clock=.31f;
    game->view.pitch=-.37f;
    game->player.carried=factory->id[WATER_BUCKET];
    CHECK(Capture(game,"lake"));
    int best=-1;
    for(int x=24;x<SIDE-24;x++) for(int z=24;z<SIDE-24;z++){
        if(!WaterAt(t,x,SEA_LEVEL-6,z)) continue;
        int score=0;
        for(int i=-2;i<=2;i++) for(int j=-8;j<5;j++)
            score+=WaterAt(t,x+i,SEA_LEVEL-6,z+j)!=0;
        if(score>best){ best=score; lx=x; lz=z; }
    }
    CHECK(best>0);
    game->player=NewPlayer();
    game->player.terrain=t;
    game->player.position=(Vector3){(lx+.5f)*BLOCK,SEA_LEVEL*BLOCK-1.5f,(lz+.5f)*BLOCK};
    game->player.firstPerson=true;
    game->view=NewViewRig();
    for(int i=0;i<14;i++) StepPlayer(&game->player,(Controls){.movement={0,1}},.025f);
    float worldX=t->ox+game->player.position.x/BLOCK;
    float worldZ=t->oz+game->player.position.z/BLOCK;
    for(int i=0;i<7;i++) RelayStep(game,(Controls){.debug=i==0},.01f);
    CHECK(game->debug && fabsf(t->ox+game->player.position.x/BLOCK-worldX)<.001f);
    CHECK(fabsf(t->oz+game->player.position.z/BLOCK-worldZ)<.001f);
    CHECK(Submerged(t,PlayerCamera(&game->view,&game->player).position));
    game->player.carried=0;
    CHECK(Capture(game,"underwater"));
    CHECK(IsModelValid(game->life.perch) && game->life.perch.meshes[0].colors);
    Shoal *school=game->life.shoals;
    school->count=SCHOOL;
    for(int i=0;i<SCHOOL;i++){
        Vector3 point=Vector3Add(game->player.position,(Vector3){(i-2)*.46f,.71f+.17f*cosf(i*3.f),-1.18f});
        school->fish[i]=(Fish){point,1.35f+i*.15f,(float)i,.41f,
            {sinf(1.35f+i*.15f)*.63f,0,cosf(1.35f+i*.15f)*.63f}};
    }
    CHECK(Capture(game,"perch"));
    game->player.position.y=SEA_LEVEL*BLOCK-.56f;
    game->view.pitch=-.29f;
    CHECK(Capture(game,"surface"));
    Player savedSwimmer=game->player;
    ViewRig savedView=game->view;
    game->player.firstPerson=false;
    game->player.position.y=SEA_LEVEL*BLOCK-.49f;
    game->player.heading=PI*.5f;
    game->player.swimWeight=game->player.crawl=game->player.movement=game->player.sprint=1;
    game->view.pitch=-.34f;
    game->view.distance=1.45f;
    CHECK(Capture(game,"crawl-armor"));
    memset(game->player.armor,0,sizeof game->player.armor);
    for(int i=0;i<8;i++){
        game->player.stroke=.125f*i;
        char name[20];
        snprintf(name,sizeof name,"crawl-%d",i);
        CHECK(Capture(game,name));
    }
    game->player=savedSwimmer;
    game->view=savedView;
    RelayStep(game,(Controls){.debug=true},.01f);
    CHECK(!game->debug && !game->persistent);
    unsigned beforeSeed=t->seed;
    game->items.equipped[3]=52;
    game->inventory.grid[4]=ItemStack(28,2);
    game->inventory.hand=ItemStack(28,3);
    strcpy(game->chat.line,"!reg");
    CHECK(CompleteChat(game) && !strcmp(game->chat.line,"!regen"));
    CHECK(SubmitChat(game) && t->seed!=beforeSeed && !t->legacy);
    CHECK(!game->items.kilns && !game->items.used);
    CHECK(game->items.slots[0].id==factory->id[WATER_BUCKET] && game->player.armor[3]==52);
    CHECK(!Submerged(t,game->player.position) && game->player.terrain==t);
    for(int i=0;i<1024;i++) CHECK(!t->changes[i]);
    beforeSeed=t->seed;
    CHECK(SetBlock(&game->landscape,t,96,30,96,factory->id[SAND]));
    strcpy(game->chat.line,"!clear extra");
    CHECK(!SubmitChat(game) && game->inventory.hand.count==3);
    strcpy(game->chat.line,"!cl");
    CHECK(CompleteChat(game) && !strcmp(game->chat.line,"!clear"));
    CHECK(SubmitChat(game) && t->seed==beforeSeed && BlockAt(t,96,30,96)==factory->id[SAND]);
    CHECK(!game->inventory.grid[4].count && !game->inventory.hand.count && !game->player.carried);
    CHECK(!game->items.equipped[3] && !game->player.armor[3]);
    for(int i=0;i<CAPACITY;i++) CHECK(!game->items.slots[i].count);
    CHECK(SetBlock(&game->landscape,t,96,30,96,AIR));
    CHECK(Capture(game,"regenerated"));
    strcpy(game->chat.line,"!give rotary_pump");
    CHECK(SubmitChat(game) && game->items.slots[0].id==factory->id[PUMP]);
    strcpy(game->chat.line,"!give pompa");
    CHECK(SubmitChat(game) && game->items.slots[0].count==2);
    strcpy(game->chat.line,"!clear");
    CHECK(SubmitChat(game));

    // An isolated work area above the terrain, independent of regenerated seed.
    game->player=NewPlayer();
    game->player.terrain=t;
    game->chat=(Chat){0};
    game->player.position=(Vector3){96.5f*BLOCK,65.1f*BLOCK,99.7f*BLOCK};
    game->player.firstPerson=true;
    game->player.flying=true;
    game->view=NewViewRig();
    game->life.clock=.31f;
    game->life.daylight=1;
    for(int x=92;x<=100;x++) for(int z=94;z<=100;z++)
        CHECK(EditBlock(&game->landscape,t,x,64,z,factory->id[PLANK]));
    FlushEdits(&game->landscape,t);
    CHECK(SetBlock(&game->landscape,t,96,66,96,MachineId(factory,COG,2)));
    CHECK(SetBlock(&game->landscape,t,96,66,95,MachineId(factory,SHAFT,2)));
    CHECK(SetBlock(&game->landscape,t,95,66,96,MachineId(factory,COG,2)));
    CHECK(SetBlock(&game->landscape,t,94,67,96,MachineId(factory,LARGE_COG,2)));
    CHECK(SetBlock(&game->landscape,t,99,66,96,MachineId(factory,WHEEL,2)));
    CHECK(SetBlock(&game->landscape,t,99,69,96,MachineId(factory,LARGE_WHEEL,2)));
    for(int i=0;i<=LARGE_WHEEL-SHAFT;i++) game->items.slots[i]=ItemStack(factory->id[SHAFT+i],2);
    game->items.selected=1;
    game->player.yaw=.114f;
    RelayStep(game,(Controls){0},.016f);
    CHECK(game->mining.machine.valid && game->mining.machine.pos.x==97 && game->mining.machine.pos.z==96);
    CHECK(Capture(game,"gear-guide"));
    RelayStep(game,(Controls){.place=true},.016f);
    CHECK(BlockAt(t,97,66,96)==MachineId(factory,COG,2) && game->items.slots[1].count==1);
    game->player.yaw=0;
    RelayStep(game,(Controls){.slot=4,.place=true},.016f);
    CHECK(BlockAt(t,96,66,97)==MachineId(factory,CRANK,2));
    float food=game->player.hunger;
    RelayStep(game,(Controls){.useHeld=true},1.f/60);
    const Machine *jammed=MachineAt(&game->machines,(BlockPos){96,66,97});
    CHECK(jammed && jammed->stalled && jammed->load==144 && !jammed->rpm);
    CHECK(Capture(game,"overload"));
    CHECK(SetBlock(&game->landscape,t,96,66,95,AIR));
    for(int i=0;i<30;i++) RelayStep(game,(Controls){.useHeld=true},1.f/60);
    const Machine *driven=MachineAt(&game->machines,(BlockPos){94,67,96});
    CHECK(driven && driven->rpm==8 && food-game->player.hunger>.0007f);
    CHECK(Capture(game,"hand-crank"));
    RelayStep(game,(Controls){0},.016f);
    CHECK(!driven->rpm);
    game->player.position.z+=1.25f;
    game->view.pitch=.14f;
    CHECK(Capture(game,"mechanisms"));
    game->player.position=(Vector3){96.5f*BLOCK,65.45f*BLOCK,91.4f*BLOCK};
    game->player.carried=0;
    game->view.pitch=-.11f;
    for(int x=90;x<=102;x++) for(int z=82;z<=91;z++)
        CHECK(EditBlock(&game->landscape,t,x,64,z,factory->id[PLANK]));
    int row[]={MOTOR,COG,PRESS,PUMP,PIPE,PIPE};
    for(int i=0;i<6;i++) CHECK(EditBlock(&game->landscape,t,93+i,65,86,factory->id[row[i]]));
    for(int x=99;x<=101;x++) for(int z=84;z<=86;z++)
        CHECK(EditBlock(&game->landscape,t,x,65,z,factory->id[TANK]));
    CHECK(EditBlock(&game->landscape,t,96,65,85,factory->id[PIPE]));
    t->water[96][84][65]=WATER_SOURCE;
    CHECK(EditBlock(&game->landscape,t,92,65,86,factory->id[FURNACE]));
    CHECK(EditBlock(&game->landscape,t,92,66,86,factory->id[GLASS]));
    int ores[]={STONE,IRON,STONE,COAL,STONE,GOLD_ORE,STONE,COPPER,STONE,DIAMOND,STONE,TITANIUM,STONE};
    for(int x=90;x<=102;x++) for(int y=65;y<=68;y++)
        CHECK(EditBlock(&game->landscape,t,x,y,82,factory->id[y==67?ores[x-90]:STONE]));
    CellEdit(t,93,65,86)->state=3;
    // The pump line is independent of the press test below.
    FlushEdits(&game->landscape,t);
    for(int i=0;i<112;i++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.1f);
    CHECK(MachineAt(&game->machines,(BlockPos){99,65,86})->total>5500);
    // Preserve loaded effect textures when resetting the aiming state.
    game->mining=(Mining){.fire={.sprite=game->mining.fire.sprite,
        .noise=game->mining.fire.noise,.flame=game->mining.fire.flame}};
    CHECK(Capture(game,"workshop"));
    game->player.position=(Vector3){98.75f*BLOCK,64.83f*BLOCK,88.7f*BLOCK};
    CHECK(Capture(game,"reservoir"));
    game->player.position=(Vector3){94.1f*BLOCK,64.83f*BLOCK,88.2f*BLOCK};
    CHECK(Capture(game,"dynamo"));
    game->player.position=(Vector3){96.5f*BLOCK,65.45f*BLOCK,91.4f*BLOCK};
    game->player.position.z=85.8f*BLOCK;
    game->view.pitch=0;
    CHECK(Capture(game,"ore-join"));

    // View the case alone and run an actual motor -> shaft -> press cycle.
    BlockPos die={99,66,89};
    CHECK(EditBlock(&game->landscape,t,die.x,die.y,die.z,factory->id[PRESS]));
    CHECK(EditBlock(&game->landscape,t,97,66,89,factory->id[MOTOR]));
    CHECK(EditBlock(&game->landscape,t,98,66,89,factory->id[SHAFT]));
    CellEdit(t,97,66,89)->state=2;
    FlushEdits(&game->landscape,t);
    game->items.used=0;
    game->items.slots[game->items.selected]=ItemStack(27,1);
    game->player.position=(Vector3){99.5f*BLOCK,65*BLOCK,92*BLOCK};
    game->player.firstPerson=true;
    game->player.creative=false;
    game->player.carried=27;
    game->player.yaw=0;
    game->view.pitch=0;
    Mine(&game->mining,&game->machines,t,&game->landscape,&game->player,
         PlayerCamera(&game->view,&game->player),&game->items,&game->life,(Controls){.place=true},.016f);
    CHECK(game->items.used==1 && !game->items.slots[game->items.selected].count);
    game->player.carried=0;
    game->mining.aimed=false;
    game->player.yaw=-PI/4;
    StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,0);
    const Machine *pressUnit=MachineAt(&game->machines,die);
    CHECK(pressUnit && pressUnit->rpm==64);
    // Inspect the same item mesh and lighting used by the creative inventory.
    BeginDrawing();
    ClearBackground((Color){39,43,47,255});
    BeginMode3D((Camera3D){{4,3.33f,4},{0,.056f,0},{0,1,0},1.84f,CAMERA_ORTHOGRAPHIC});
    float flicker=game->landscape.light.flicker;
    game->landscape.light.flicker=0;
    DrawMachineItem(&game->landscape,PRESS,Vector3Zero(),QuaternionFromEuler(0,PI/2,0),1.f/2.85f);
    game->landscape.light.flicker=flicker;
    EndMode3D();
    rlDrawRenderBatchActive();
    Image profile=LoadImageFromScreen();
    EndDrawing();
    Image square=ImageFromImage(profile,(Rectangle){(profile.width-profile.height)/2.f,0,profile.height,profile.height});
    CHECK(ExportImage(square,"build/press-profile.png"));
    UnloadImage(square);
    UnloadImage(profile);
    game->player.position=(Vector3){101.3f*BLOCK,65.51f*BLOCK,91.26f*BLOCK};
    game->view.pitch=-.24f;
    CHECK(Capture(game,"press-ready"));
    for(int i=0;i<30;i++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,1.f/64);
    CHECK(PressStroke(pressUnit)>.999f && game->items.used==1);
    CHECK(game->items.drops[0].stack.id==factory->id[COPPER_PLATE]);
    CHECK(Capture(game,"press-impact"));
    for(int i=0;i<32;i++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,1.f/64);
    CHECK(PressStroke(pressUnit)<.02f && !pressUnit->edit->state);
    CHECK(Capture(game,"press-sheet"));
    CHECK(UsePress(t,die,&game->items,false));
    CHECK(!game->items.used);
    for(int i=0;i<28;i++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,1.f/64);
    CHECK(PressStroke(pressUnit)>.999f && !game->items.used);
    CHECK(Capture(game,"press-empty"));
    for(int i=0;i<30;i++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,1.f/64);
    CHECK(PressStroke(pressUnit)<.001f && !game->items.used);

    // Same four meshes used in the bag, hand, preview and world.
    BeginDrawing();
    ClearBackground((Color){32,39,45,255});
    BeginMode3D((Camera3D){{0,0,5},{0,0,0},{0,1,0},3.38f,CAMERA_ORTHOGRAPHIC});
    game->landscape.light.flicker=0;
    DrawMachineItem(&game->landscape,SHAFT,(Vector3){-2.32f,0,0},QuaternionFromEuler(0,0,-.15f),.46f);
    Quaternion handleView=QuaternionMultiply(QuaternionFromEuler(.34f,0,0),QuaternionFromEuler(0,1.04f,0));
    handleView=QuaternionMultiply(handleView,QuaternionFromEuler(0,0,1.82f));
    DrawMachineItem(&game->landscape,CRANK,(Vector3){-.97f,-.22f,0},handleView,.48f);
    DrawMachineItem(&game->landscape,PRESS,(Vector3){.48f,-.08f,0},QuaternionFromEuler(.35f,.83f,.25f),.33f);
    DrawMachineItem(&game->landscape,TANK,(Vector3){2.04f,0,0},QuaternionFromEuler(.35f,.72f,.24f),.36f);
    game->landscape.light.flicker=flicker;
    EndMode3D();
    rlDrawRenderBatchActive();
    Image line=LoadImageFromScreen();
    EndDrawing();
    Image strip=ImageFromImage(line,(Rectangle){0,110,line.width,320});
    CHECK(ExportImage(strip,"build/workshop-items.png"));
    UnloadImage(strip);
    UnloadImage(line);

    // Exercise all additional Blender assemblies, including the smaller icons.
    BeginDrawing();
    ClearBackground((Color){32,39,45,255});
    BeginMode3D((Camera3D){{0,0,5},{0,0,0},{0,1,0},3.38f,CAMERA_ORTHOGRAPHIC});
    game->landscape.light.flicker=0;
    const int roles[]={MOTOR,COG,LARGE_COG,PIPE,PUMP,WHEEL,LARGE_WHEEL,GLASS};
    for(int i=0;i<8;i++){
        int role=roles[i];
        Quaternion pose=QuaternionMultiply(QuaternionFromEuler(.34f,0,0),QuaternionFromEuler(0,role==PIPE?1.07f:-.61f,0));
        float scale=role==PIPE?.48f:role==MOTOR || role==GLASS?.32f:role==PUMP?.46f:.38f;
        DrawMachineItem(&game->landscape,role,(Vector3){(i%4-1.5f)*1.46f,i<4?.8f:-.8f,0},pose,scale);
    }
    game->landscape.light.flicker=flicker;
    EndMode3D();
    rlDrawRenderBatchActive();
    Image assemblies=LoadImageFromScreen();
    EndDrawing();
    CHECK(ExportImage(assemblies,"build/workshop-drives.png"));
    UnloadImage(assemblies);
    BeginDrawing();
    ClearBackground((Color){32,39,45,255});
    BeginMode3D((Camera3D){{0,0,5},{0,0,0},{0,1,0},3.38f,CAMERA_ORTHOGRAPHIC});
    game->landscape.light.flicker=0;
    const int logistics[]={WRENCH,KELP,DRIED_KELP,BELT,FUNNEL,CHEST,DOOR,PUMP};
    for(int i=0;i<8;i++){
        Quaternion pose=QuaternionFromEuler(.31f,-.57f,0);
        DrawMachineItem(&game->landscape,logistics[i],(Vector3){(i%4-1.5f)*1.46f,i<4?.8f:-.8f,0},pose,.27f);
    }
    game->landscape.light.flicker=flicker;
    EndMode3D();
    rlDrawRenderBatchActive();
    Image gallery=LoadImageFromScreen();
    EndDrawing();
    CHECK(ExportImage(gallery,"build/logistics.png"));
    UnloadImage(gallery);
    BeginDrawing();
    ClearBackground((Color){32,39,45,255});
    BeginMode3D((Camera3D){{0,0,5},{0,0,0},{0,1,0},3.38f,CAMERA_ORTHOGRAPHIC});
    game->landscape.light.flicker=0;
    const int samples[]={DEPOT,SAW,ZOMBIE_EGG,VAMPIRE_EGG,COW_EGG,PIG_EGG,SHEEP_EGG,RABBIT_EGG};
    for(int i=0;i<8;i++){
        Quaternion pose=QuaternionFromEuler(i<2?.47f:.14f,i<2?-.57f:-.24f,0);
        DrawMachineItem(&game->landscape,samples[i],(Vector3){(i%4-1.5f)*1.46f,i<4?.8f:-.8f,0},pose,i<2?.30f:.34f);
    }
    game->landscape.light.flicker=flicker;
    EndMode3D();
    rlDrawRenderBatchActive();
    Image samplesImage=LoadImageFromScreen();
    EndDrawing();
    CHECK(ExportImage(samplesImage,"build/depot-eggs.png"));
    UnloadImage(samplesImage);
    game->player.creative=true;
    game->player.firstPerson=true;
    strcpy(game->chat.line,"!cave");
    CHECK(SubmitChat(game));
    CHECK(game->player.position.y<=14*BLOCK);
    CHECK(!Occupied(&game->terrain,game->player.position,BODY_RADIUS,BODY_HEIGHT));
    game->chat.ttl=0;
    game->mining.inspected=0;
    CHECK(Capture(game,"cavern"));
    CHECK(SampleLight(&game->landscape.light,Vector3Add(game->player.position,(Vector3){0,.25f,0})).y>.6f);
    for(int x=121;x<=129;x++) for(int z=121;z<=129;z++)
        CHECK(EditBlock(&game->landscape,t,x,63,z,factory->id[STONE]));
    CHECK(EditBlock(&game->landscape,t,125,67,125,factory->id[LAVA]));
    WakeWater(t,125,125);
    for(int k=0;k<8;k++) StepLava(t,&game->landscape,.24f);
    FlushEdits(&game->landscape,t);
    game->player.position=(Vector3){125.5f*BLOCK,65*BLOCK,129.f*BLOCK};
    game->player.yaw=0;
    game->view.pitch=-.35f;
    Mine(&game->mining,&game->machines,t,&game->landscape,&game->player,
         PlayerCamera(&game->view,&game->player),&game->items,&game->life,(Controls){0},.016f);
    CHECK(game->mining.inspected==factory->id[LAVA]);
    CHECK(Capture(game,"lava"));
    t->water[126][125][67]=WATER_SOURCE;
    WakeWater(t,126,125);
    StepLava(t,&game->landscape,.24f);
    FlushEdits(&game->landscape,t);
    StepLava(t,&game->landscape,.16f);
    game->player.position.y=66.5f*BLOCK;
    game->view.pitch=-.12f;
    Mine(&game->mining,&game->machines,t,&game->landscape,&game->player,
         PlayerCamera(&game->view,&game->player),&game->items,&game->life,(Controls){0},.016f);
    CHECK(game->mining.inspected==factory->id[STONE]);
    CHECK(Capture(game,"quench"));
    // Render a working engine, the shared vessel, a wall torch and an adjustable motor.
    CHECK(EditBlock(&game->landscape,t,152,65,150,factory->id[MOTOR]));
    game->mining.target=(BlockPos){152,65,150};
    game->inventory.open=game->mining.motorPanel=true;
    CHECK(SetMotorSpeed(game,320));
    CHECK(Capture(game,"motor-dial"));
    game->inventory.open=game->mining.motorPanel=false;
    CHECK(EditBlock(&game->landscape,t,152,65,150,0));
    for(int a=149;a<=150;a++){
        CHECK(EditBlock(&game->landscape,t,a,64,150,factory->id[LAVA]));
        CHECK(EditBlock(&game->landscape,t,a,65,150,factory->id[BOILER]));
        CellEdit(t,a,65,150)->state=1000;
    }
    CHECK(EditBlock(&game->landscape,t,150,66,150,MachineId(factory,STEAM_ENGINE,2)));
    CHECK(EditBlock(&game->landscape,t,150,67,150,MachineId(factory,STEAM_HEAD,2)));
    CHECK(EditBlock(&game->landscape,t,150,67,149,MachineId(factory,SHAFT,2)));
    CHECK(EditBlock(&game->landscape,t,150,67,148,MachineId(factory,COG,2)));
    CHECK(EditBlock(&game->landscape,t,152,65,150,factory->id[TORCH]));
    for(int a=0;a<220;a++){
        StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.05f);
        StepSteam(game,.05f);
    }
    CHECK(MachineAt(&game->machines,(BlockPos){150,67,149})->rpm>100);
    Camera3D closeup={{77.55f,34.4f,79.5f},{75.18f,33.17f,75.2f},{0,1,0},2.45f,CAMERA_ORTHOGRAPHIC};
    game->landscape.light.flicker=0;
    for(int pass=0;pass<2;pass++){
        if(pass){
            CHECK(EditBlock(&game->landscape,t,150,67,150,0));
            CHECK(EditBlock(&game->landscape,t,150,66,150,0));
            for(int i=0;i<340 && !game->steam.cursor;i++){
                StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.05f);
                StepSteam(game,.05f);
            }
            CHECK(game->steam.cursor && IsTextureValid(game->mining.fire.sprite));
            StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.05f);
            StepSteam(game,.21f);
        }
        BeginDrawing();
        ClearBackground((Color){33,43,49,255});
        BeginMode3D(closeup);
        DrawCube((Vector3){75,32.16f,75},3.8f,.68f,2.3f,(Color){75,86,91,255});
        DrawMachines(&game->machines,&game->landscape,NULL,closeup,NULL);
        DrawSteam(game,closeup);
        DrawTorchGlow(&game->machines,closeup,game->mining.fire.sprite);
        EndMode3D();
        rlDrawRenderBatchActive();
        Image scene=LoadImageFromScreen();
        EndDrawing();
        CHECK(ExportImage(scene,pass?"build/steam-burst.png":"build/steam-engine.png"));
        if(pass){
            int vapor=0;
            for(int y=0;y<scene.height;y+=3) for(int x=0;x<scene.width;x+=3){
                Color c=GetImageColor(scene,x,y);
                if(c.r>115 && c.g>c.r && c.b>=c.g) vapor++;
            }
            CHECK(vapor>900);
        }
        UnloadImage(scene);
    }
    // Show the same heater at rest and with its shaft driven.
    CHECK(EditBlock(&game->landscape,t,168,65,120,MachineId(factory,HEATER,2)));
    CHECK(EditBlock(&game->landscape,t,170,65,120,MachineId(factory,HEATER,2)));
    CHECK(EditBlock(&game->landscape,t,170,65,119,MachineId(factory,MOTOR,2)));
    CellEdit(t,170,65,119)->state=MOTOR_OFFSET+32;
    StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.13f);
    Machine pair[]={*MachineAt(&game->machines,(BlockPos){168,65,120}),
                    *MachineAt(&game->machines,(BlockPos){170,65,120})};
    CHECK(!pair[0].rpm && pair[1].rpm==32);
    Machines heaters={.count=2,.parts=pair};
    Camera3D detail={{87.6f,35.96f,65.5f},{84.75f,32.75f,60.25f},{0,1,0},1.07f,CAMERA_ORTHOGRAPHIC};
    BeginDrawing();
    ClearBackground((Color){26,34,39,255});
    BeginMode3D(detail);
    DrawMachines(&heaters,&game->landscape,NULL,detail,NULL);
    EndMode3D();
    rlDrawRenderBatchActive();
    Image profileHeat=LoadImageFromScreen();
    EndDrawing();
    CHECK(ExportImage(profileHeat,"build/heater.png"));
    UnloadImage(profileHeat);

    // A shaft perpendicular to a straight line. Check the actual port
    // colors on both sides of the housing before and after reversal.
    CHECK(EditBlock(&game->landscape,t,158,65,141,MachineId(factory,MOTOR,2)));
    CHECK(EditBlock(&game->landscape,t,158,65,142,MachineId(factory,PUMP,2)));
    CHECK(EditBlock(&game->landscape,t,157,65,142,factory->id[PIPE]));
    CHECK(EditBlock(&game->landscape,t,159,65,142,factory->id[PIPE]));
    CHECK(EditBlock(&game->landscape,t,160,65,142,factory->id[BOILER]));
    t->water[156][142][65]=WATER_SOURCE;
    Camera3D pumpView={{80.55f,34.9f,76.25f},{79.25f,32.72f,71.25f},{0,1,0},.98f,CAMERA_ORTHOGRAPHIC};
    for(int reverse=0;reverse<2;reverse++){
        CellEdit(t,158,65,142)->state=reverse;
        StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.1f);
        Machine lineParts[3];
        for(int i=0;i<3;i++){
            const Machine *part=MachineAt(&game->machines,(BlockPos){157+i,65,142});
            CHECK(part);
            lineParts[i]=*part;
        }
        CHECK(lineParts[1].discharge==reverse && lineParts[1].flowing==!reverse);
        Machines lineView={.parts=lineParts,.count=3};
        BeginDrawing();
        ClearBackground((Color){29,39,47,255});
        BeginMode3D(pumpView);
        DrawMachines(&lineView,&game->landscape,NULL,pumpView,NULL);
        EndMode3D();
        rlDrawRenderBatchActive();
        Image pump=LoadImageFromScreen();
        EndDrawing();
        CHECK(ExportImage(pump,reverse?"build/pump-reversed.png":"build/pump.png"));
        int blue[2]={0},orange[2]={0};
        for(int y=0;y<pump.height;y+=2) for(int x=0;x<pump.width;x+=2){
            Color c=GetImageColor(pump,x,y);
            int side=x>=pump.width/2;
            if(c.b>120 && c.b>c.g+35 && c.r<65) blue[side]++;
            if(c.r>155 && c.g>95 && c.b<50) orange[side]++;
        }
        UnloadImage(pump);
        CHECK(blue[reverse]>100 && blue[!reverse]<10);
        CHECK(orange[!reverse]>orange[reverse]+100);
    }

    // Fixed camera, completely enclosed tunnel. Beyond 18 m a static fog
    // would hide even illuminated stone. Exclude the torch itself from the sample.
    for(int x=20;x<=34;x++) for(int z=18;z<=64;z++) for(int y=55;y<=65;y++){
        if(x!=20 && x!=34 && z!=18 && z!=64 && y!=55 && y<64) continue;
        CHECK(EditBlock(&game->landscape,t,x,y,z,factory->id[STONE]));
    }
    SpawnPlayer(game);
    game->player.position=(Vector3){27.5f*BLOCK,58.1f*BLOCK,58.5f*BLOCK};
    game->player.firstPerson=game->player.creative=true;
    game->view=NewViewRig();
    game->mining.inspected=0;
    game->mining.aimed=false;
    game->steam=(SteamSystem){0};
    int brightness[2]={0};
    for(int lit=0;lit<2;lit++){
        if(lit) CHECK(EditBlock(&game->landscape,t,27,59,19,WALL_TORCH+3));
        FlushEdits(&game->landscape,t);
        StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,0);
        BeginDrawing();
        RelayDraw(game);
        rlDrawRenderBatchActive();
        Image tunnel=LoadImageFromScreen();
        EndDrawing();
        CHECK(game->landscape.caveFog>.95f);
        CHECK(ExportImage(tunnel,lit?"build/fog-lit.png":"build/fog-dark.png"));
        for(int dx=11;dx<=25;dx++) for(int dy=-8;dy<8;dy++)
            brightness[lit]+=GetImageColor(tunnel,tunnel.width/2+dx,tunnel.height/2+dy).r;
        UnloadImage(tunnel);
    }
    TraceLog(LOG_INFO,"Tunnel red channel, 224 wall pixels: dark %d lit %d",brightness[0],brightness[1]);
    CHECK(brightness[1]>brightness[0]+224*5);
    // Isolated build platform above the terrain. Hold a click across panel close.
    game->player.position=(Vector3){48.25f,37,48.25f};
    game->player.firstPerson=game->player.creative=true;
    game->player.yaw=0;
    game->view=NewViewRig();
    game->view.pitch=0;
    SetFlight(&game->player,true);
    game->items.selected=0;
    game->items.slots[0]=ItemStack(factory->id[LAUNCHER],1);
    CHECK(EditBlock(&game->landscape,t,96,75,93,factory->id[STONE]));
    game->mining.awaitRelease=true;
    RelayStep(game,(Controls){.click=true,.held=true},.016f);
    RelayStep(game,(Controls){.held=true},.016f);
    CHECK(game->mining.awaitRelease && BlockAt(t,96,75,93)==factory->id[STONE]);
    RelayStep(game,(Controls){0},.016f);
    CHECK(!game->mining.awaitRelease);
    RelayStep(game,(Controls){.place=true},.016f);
    CHECK(game->mining.fire.rounds[0].life>0);
    StepFire(game,.15f);
    CHECK(!BlockAt(t,96,75,93) && game->mining.fire.rounds[0].life<=0);
    StepFire(game,3);
    game->mining.inspected=0;
    for(int a=90;a<=102;a++) for(int c=86;c<=99;c++)
        CHECK(EditBlock(&game->landscape,t,a,73,c,factory->id[GRASS]));
    game->items.slots[0]=ItemStack(factory->id[QUILT3],1);
    CHECK(Place(&game->items,&game->landscape,t,&game->player,96,74,93));
    CHECK(CellEdit(t,96,74,93)->state==4 && CellEdit(t,96,74,92)->state==4);
    for(int j=0;j<12;j++){
        game->items.slots[0]=ItemStack(factory->id[BLOOM0+j],1);
        CHECK(Place(&game->items,&game->landscape,t,&game->player,93+j%6+(j%6>=3?1:0),74,91+j/6*2));
    }
    game->items.slots[0]=ItemStack(factory->id[LAUNCHER],1);
    game->player.carried=factory->id[LAUNCHER];
    game->view.pitch=-.32f;
    game->life.clock=.25f;
    FlushEdits(&game->landscape,t);
    CHECK(Capture(game,"garden"));
    game->inventory.open=true;
    game->inventory.category=game->inventory.filter=game->inventory.page=0;
    CHECK(Capture(game,"catalog-groups"));
    game->inventory.family=WOOL;
    CHECK(Capture(game,"catalog-wool"));
    game->inventory.family=0;
    game->inventory.open=false;
    CHECK(HasSquareRim(game->landscape.foundry[BOWL_MODEL],15.f/32));
    CHECK(HasSquareRim(game->landscape.foundry[BOWL_SURFACE],12.66f/32));
    CHECK(EditBlock(&game->landscape,t,96,74,96,factory->id[BASIN]));
    game->player.position=(Vector3){48.25f,37,49.5f};
    Camera3D bowlView={{48.25f,37.707f,49.5f},{48.25f,37.49f,48.25f},{0,1,0},50,CAMERA_PERSPECTIVE};
    for(int i=0;i<2;i++){
        game->player.carried=factory->id[i?MIXER:WATER_BUCKET];
        game->items.slots[0]=ItemStack(game->player.carried,1);
        Mine(&game->mining,&game->machines,t,&game->landscape,&game->player,bowlView,&game->items,&game->life,(Controls){.place=true},.016f);
        if(!i) CHECK(game->items.slots[0].id==factory->id[BUCKET] && CellEdit(t,96,74,96)->state==1);
    }
    CHECK(BlockAt(t,96,76,96)==MachineId(factory,MIXER,2));
    CHECK(EditBlock(&game->landscape,t,97,76,96,MachineId(factory,COG,2)));
    CHECK(EditBlock(&game->landscape,t,97,76,95,MachineId(factory,MOTOR,2)));
    CellEdit(t,97,76,95)->state=MOTOR_OFFSET+32;
    for(int tick=0;tick<8;tick++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.1f);
    const Machine *basin=MachineAt(&game->machines,(BlockPos){96,74,96});
    CHECK(basin && fabsf(basin->motion)>.001f);
    Stack blueDye=ItemStack(factory->id[DYE1],1);
    CHECK(FeedBasin(basin->edit,factory,&blueDye,false) && !blueDye.count);
    game->items.drops[game->items.used++]=(Drop){.stack=ItemStack(factory->id[FLEECE0],1),
        .pos={48.25f,37.58f,48.25f},.sleeping=true};
    CHECK(EditBlock(&game->landscape,t,96,74,97,factory->id[FUNNEL]));
    CellEdit(t,96,74,97)->state=1;
    CHECK(EditBlock(&game->landscape,t,96,74,98,factory->id[CHEST]));
    for(int tick=0;tick<18;tick++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.1f);
    Change *recipient=CellEdit(t,96,74,98);
    CHECK(recipient->storage && recipient->storage[0].id==factory->id[FLEECE1] && recipient->storage[0].count==1);
    CHECK(CellEdit(t,96,74,96)->state==1);
    CHECK(EditBlock(&game->landscape,t,96,74,98,AIR));
    Stack white=ItemStack(factory->id[WOOL],1);
    blueDye=ItemStack(factory->id[DYE1],1);
    CHECK(FeedBasin(CellEdit(t,96,74,96),factory,&white,false));
    CHECK(FeedBasin(CellEdit(t,96,74,96),factory,&blueDye,false));
    int priorDrops=game->items.used;
    for(int tick=0;tick<12;tick++) StepMachines(&game->machines,t,&game->player,&game->items,&game->life.audio,NULL,.1f);
    CHECK(game->items.used==priorDrops+1 && game->items.drops[priorDrops].stack.id==factory->id[FLEECE1]);
    CHECK(game->items.drops[priorDrops].velocity.z>0);
    StepDrops(&game->items,&game->player,.09f);
    FlushEdits(&game->landscape,t);
    CHECK(Exhibit(game,((Camera3D){{46.88f,38.5f,50.48f},{48.43f,37.65f,48.52f},{0,1,0},47,CAMERA_PERSPECTIVE}),"mixer"));
    BeginDrawing();
    ClearBackground((Color){23,31,39,255});
    BeginMode3D((Camera3D){{0,1.9f,4.2f},{0,0,0},{0,1,0},1.88f,CAMERA_ORTHOGRAPHIC});
    game->landscape.light.flicker=0;
    for(int row=0;row<2;row++) for(int col=0;col<3;col++){
        int index=3*row+col;
        DrawItemBlock(&game->landscape,&factory->byId[factory->id[DYE0+index]],
          (Vector3){(col-1)*1.06f,(.5f-row)*.84f,0},QuaternionFromEuler(0,index*.64f,0),.282f,-1);
    }
    EndMode3D();
    rlDrawRenderBatchActive();
    Image powder=LoadImageFromScreen();
    EndDrawing();
    CHECK(ExportImage(powder,"build/pigment-game.png"));
    UnloadImage(powder);
    return 0;
}
