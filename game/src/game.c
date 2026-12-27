#include "game_state.h"
#include "workshop/electric.h"
#include "persistence/session.h"
#include "engine/runtime.h"
#include "ui/hud.h"
#include "ui/inventory.h"
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include "raymath.h"
#include <string.h>

void SpawnPlayer(RelayGame *game)
{
    game->player=NewPlayer();
    game->player.terrain=&game->terrain;
    game->player.position=game->terrain.spawn;
    game->player.grounded=true;
}

RelayGame *RelayCreate(bool resume)
{
    RelayGame *game = MemAlloc(sizeof(*game));
    if (!game) return NULL;
    memset(game,0,sizeof(*game));
    game->persistent=resume;
    game->view=NewViewRig();
    const char *slot=getenv("RELAY_VALLEY");
    game->valley=resume && slot && !strcmp(slot,"1");
    const char *world=game->valley?"valley.dat":"world.dat";
    bool saved=resume && FileExists(world);
    if(!saved || !RestoreWorld(game,world)){
        if(saved){
            game->worldBlocked=true;
            TraceLog(LOG_WARNING,"Invalid %s, preserving original",world);
        }
        struct timespec now={0};
        timespec_get(&now,TIME_UTC);
        // The optional valley slot starts in the same watershed as the gallery.
        unsigned seed=resume && !game->valley?((unsigned)now.tv_sec ^ (unsigned)now.tv_nsec):63u;
        if(!GenerateTerrain(&game->terrain,seed)){
            TraceLog(LOG_ERROR,"Invalid assets/blocks.json");
            MemFree(game);
            return NULL;
        }
        SpawnPlayer(game);
        game->life.clock=.25f;
    }
    if (!LoadLandscape(&game->landscape,&game->terrain) || !LoadAvatar(&game->avatar) || !LoadHorizon(&game->horizon) || !InitInventory(game)) {
        TraceLog(LOG_WARNING, "Cannot load avatar or scene shaders. Check the assets folder.");
        RelayDestroy(game);
        return NULL;
    }
    game->mining.fire.flame=LoadShader("assets/shaders/fire.vs","assets/shaders/fire.fs");
    if(GetShaderLocation(game->mining.fire.flame,"rootAge")<0){
        RelayDestroy(game);
        return NULL;
    }
    game->mining.fire.noise=FlameNoise();
    if(!game->mining.fire.noise.id){ RelayDestroy(game);return NULL; }
    Image puff=GenImageGradientRadial(64,64,0,WHITE,(Color){255,255,255,0});
    game->mining.fire.sprite=LoadTextureFromImage(puff);
    game->landscape.waveNoise=game->mining.fire.noise;
    game->landscape.mistSprite=game->mining.fire.sprite;
    UnloadImage(puff);
    if(!game->mining.fire.sprite.id){ RelayDestroy(game);return NULL; }
    SetTextureFilter(game->mining.fire.sprite,TEXTURE_FILTER_BILINEAR);
    // Hidden tests must never acquire an output device or start sound streams.
    if(resume){
        InitAudioDevice();
        if(IsAudioDeviceReady()){
            SetMasterVolume(.54f);
            Music rain=LoadMusicStream("assets/audio/rain.wav");
            if(IsMusicValid(rain)){
                rain.looping=true;
                SetMusicVolume(rain,0);
                PlayMusicStream(rain);
                game->weather.rain=rain;
            }
        }
    }
    if(!LoadLife(&game->life,&game->terrain,game->landscape.gearShader)){
        RelayDestroy(game);
        return NULL;
    }
    return game;
}

void RelayDestroy(RelayGame *game)
{
    if (!game) return;
    if(game->mining.fire.flame.id) UnloadShader(game->mining.fire.flame);
    if(game->mining.fire.noise.id) UnloadTexture(game->mining.fire.noise);
    if(game->mining.fire.sprite.id) UnloadTexture(game->mining.fire.sprite);
    FreeMachines(&game->machines);
    if(IsMusicValid(game->weather.rain)) UnloadMusicStream(game->weather.rain);
    FreeLife(&game->life);
    FreeKilns(&game->items);
    if(IsAudioDeviceReady()) CloseAudioDevice();
    FreeInventory(game);
    FreeTerrain(&game->terrain);
    FreeLandscape(&game->landscape);
    FreeHorizon(&game->horizon);
    FreeAvatar(&game->avatar);
    MemFree(game);
}

// Prepare and save the replacement before releasing live world state.
// Test games have no backing files and use the same in-memory transition.
bool RegenerateWorld(RelayGame *g)
{
    if(g->worldBlocked) return false;
    RelayGame *next=MemAlloc(sizeof *next);
    if(!next) return false;
    memset(next,0,sizeof *next);
    struct timespec now={0};
    timespec_get(&now,TIME_UTC);
    unsigned seed=g->terrain.seed+((unsigned)now.tv_nsec|1u);
    if(!GenerateTerrain(&next->terrain,seed)){ MemFree(next); return false; }
    SpawnPlayer(next);
    next->player.creative=g->player.creative;
    next->life.clock=.25f;
    next->view=NewViewRig();
    if(g->persistent && (!SaveWorld(g,g->valley?"valley.previous.dat":"world.previous.dat") || !SaveWorld(next,g->valley?"valley.dat":"world.dat"))){
        FreeTerrain(&next->terrain);
        MemFree(next);
        return false;
    }
    FreeMachines(&g->machines);
    FreeTerrain(&g->terrain);
    FreeKilns(&g->items);
    g->terrain=next->terrain;
    g->view=next->view;
    g->life.clock=next->life.clock;
    MemFree(next);
    g->items.builder=false;
    g->items.chest=NULL;
    g->items.used=0;
    g->items.picked=false;
    memset(g->items.trees,0,sizeof g->items.trees);
    FireSystem *fire=&g->mining.fire;
    Mining clean={0};
    clean.fire.noise=fire->noise;
    clean.fire.sprite=fire->sprite;
    clean.fire.flame=fire->flame;
    g->mining=clean;
    g->steam=(SteamSystem){0};
    g->inventory.near=false;
    bool creative=g->player.creative;
    SpawnPlayer(g);
    g->player.creative=creative;
    g->player.carried=g->items.slots[g->items.selected].id;
    memcpy(g->player.armor,g->items.equipped,sizeof g->player.armor);
    ResetLife(&g->life,&g->terrain);
    Landscape *s=&g->landscape;
    s->target=(Vector4){0};
    s->light.dirty=true;
    if(s->material.maps){
        for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) s->dirty[i][j]=true;
        FlushEdits(s,&g->terrain);
        PrimeFalls(&g->terrain);
        PrepareLiquids(s,&g->terrain);
    }
    return true;
}

static Camera3D GameCamera(RelayGame *game)
{
    Camera3D camera=PlayerCamera(&game->view,&game->player);
    ClipCamera(&game->terrain,VisualFeet(&game->player),game->player.firstPerson,&camera);
    return camera;
}

static void StepEnvironment(RelayGame *game,float dt)
{
    StepWeather(game,dt);
    StepWater(&game->terrain,dt);
    StepLava(&game->terrain,&game->landscape,dt);
    StepFire(game,dt);
    StepLoose(&game->mining,&game->terrain,&game->landscape,&game->player,&game->items,&game->life.audio,dt);
}

static void StepWorkshop(RelayGame *g,const BlockPos *crank,float dt)
{
    StepMachines(&g->machines,&g->terrain,&g->player,&g->items,&g->life.audio,crank,dt);
    StepForestry(&g->machines,&g->terrain,&g->landscape,&g->player,&g->items,&g->life,dt);
    StepSteam(g,dt);
    StepCircuit(g,dt);
}

void RelayStep(RelayGame *game, Controls input, float dt)
{
    if(game->mining.awaitRelease){
        game->mining.awaitRelease=input.held || input.useHeld;
        input.click=input.held=input.place=input.useHeld=false;
        input.look=(Vector2){0};
    }
    if(input.debug) game->debug=!game->debug;
    StepEnvironment(game,dt);
    if(game->life.sleep>0){
        StepWorkshop(game,NULL,dt);
        StepLife(&game->life,&game->player,Vector3Zero(),dt);
        StepKilns(&game->items,&game->terrain.blocks,dt);
        return;
    }
    Vector3 shift=StreamTerrain(&game->terrain,&game->landscape,game->player.position);
    if(shift.x || shift.z){
        game->player.position=Vector3Subtract(game->player.position,shift);
        game->mining.x-=(int)(shift.x/BLOCK);
        game->mining.z-=(int)(shift.z/BLOCK);
        for(int i=0;i<96;i++) game->mining.chips[i].pos=Vector3Subtract(game->mining.chips[i].pos,shift);
        for(int i=0;i<4;i++){
            FallingTree *tree=&game->items.trees[i];
            tree->pivot=Vector3Subtract(tree->pivot,shift);
        }
        for(int i=0;i<game->items.used;i++){
            Drop *d=&game->items.drops[i];
            d->pos=Vector3Subtract(d->pos,shift);
        }
    }
    if(input.slot>=1 && input.slot<=SLOTS) game->items.selected=input.slot-1;
    Stack *slot=&game->items.slots[game->items.selected];
    Player *hands=&game->player;
    if(input.swapHands && !game->items.lifted.id){
        Stack old=*slot;
        *slot=game->items.offhand; game->items.offhand=old;
        hands->punch=hands->guard=hands->snipping=game->mining.cutTime=0;
        Emit(&game->life.audio,hands,SWISH,hands->position,.24f,1.3f);
    }
    hands->leftItem=game->items.offhand.id;
    hands->lifted=game->items.lifted.id;
    if(hands->lifted){input.drop=input.click=input.held=input.useHeld=input.sprint=false;}
    if(input.place && input.dropAll) input.descend=false;
    if(hands->previousGrip!=slot->id){
        hands->toss=ToolKind(slot->id)==3?.62f:0;
        hands->previousGrip=slot->id;
        hands->chain=0;hands->chainTime=0;
    }
    if(input.held || input.useHeld) hands->toss=0;
    if(hands->toss>0){
        hands->toss=fmaxf(0,hands->toss-dt);
        if(!hands->toss) Emit(&game->life.audio,hands,SWISH,hands->position,.35f,1.15f);
    }
    game->player.carried=slot->id;
    float phase=game->player.stepPhase;
    bool grounded=game->player.grounded;
    Vector3 start=hands->position;
    StepPlayer(&game->player, input, dt);
    if(!hands->flying && BlockAt(&game->terrain,start.x/BLOCK,start.y/BLOCK,start.z/BLOCK)==game->terrain.blocks.id[OIL]){
        hands->position.x=Lerp(start.x,hands->position.x,.42f);
        hands->position.z=Lerp(start.z,hands->position.z,.42f);
        hands->verticalSpeed=fmaxf(-1.5f,hands->verticalSpeed);
    }
    float before=game->player.burning;
    StepHeat(&game->player,dt);
    if((before>0)!=(game->player.burning>0))
        Emit(&game->life.audio,&game->player,STEP_SPLASH,game->player.position,.31f,before?1.15f:.55f);
    if(game->player.health<=0){
        int x=SIDE/2,z=SIDE/2,y=HEIGHT;
        while(y>0 && !BlockAt(&game->terrain,x,y-1,z)) y--;
        game->player.position=(Vector3){(x+.5f)*BLOCK,y*BLOCK,(z+.5f)*BLOCK};
        game->player.health=1; game->player.hunger=.65f; game->player.verticalSpeed=0;
        game->player.burning=game->player.heat=game->player.chainTime=0;
        game->player.hurtTime=2.5f;
    }
    StepKilns(&game->items,&game->terrain.blocks,dt);
    StepLife(&game->life,&game->player,shift,dt);
    StepNight(&game->life,&game->player,shift,dt);
    Player *p=&game->player;
    Acoustics *audio=&game->life.audio;
    bool step=(phase<.5f)!=(p->stepPhase<.5f);
    if(p->grounded && !p->flying && p->swimWeight<.25f && (step || !grounded) && audio->footTime<=0){
        Vector3 foot=p->position;
        foot.y-=.02f;
        int id=BlockAt(p->terrain,floorf(foot.x/BLOCK),floorf(foot.y/BLOCK),floorf(foot.z/BLOCK));
        int role=p->terrain->blocks.byId[id].role;
        int clip=Submerged(p->terrain,p->position)?STEP_SPLASH:Footstep(role);
        int take=(audio->lastTake+GetRandomValue(1,STEP_TAKES-1))%STEP_TAKES;
        audio->lastTake=take;
        int other=take?SECOND_STEP+(take-1)*STEP_MATERIALS+clip-STEP_SOIL:clip;
        if(audio->clips[other].samples) clip=other;
        if(!audio->clips[clip].samples) clip=TREAD;
        float pitch=(role==TITANIUM_BLOCK?1.1f:role==IRON_BLOCK?.91f:1);
        pitch+=(role%7-3)*.012f+GetRandomValue(-3,3)*.01f+.042f*p->sprint;
        float lateral=p->stepPhase<.5f?.078f:-.078f;
        foot.x+=cosf(p->yaw)*lateral;
        foot.z+=sinf(p->yaw)*lateral;
        foot.y+=.048f;
        float gain=(grounded?.185f+.09f*p->sprint:.38f)*(1+GetRandomValue(-6,6)*.01f);
        Emit(audio,p,clip,foot,gain,grounded?pitch:pitch*.9f);
        audio->footTime=.135f;
    }
    StepTrees(&game->items,&game->terrain,dt);
    StepDrops(&game->items,&game->player,dt);
    game->soundDelay-=dt;
    if(game->items.picked && game->soundDelay<=0){
        Emit(audio,p,PICKUP,Vector3Add(p->position,(Vector3){0,.5f,0}),.52f,1);
        game->soundDelay=.085f;
    }
    StepView(&game->view, &game->player, input, dt);
    if(input.drop) ThrowSelected(&game->items,p,GameCamera(game),input.dropAll);
    Mine(&game->mining,&game->machines,&game->terrain,&game->landscape,&game->player,GameCamera(game),&game->items,&game->life,input,dt);
    StepWorkshop(game,game->mining.turning?&game->mining.target:NULL,dt);
    if(game->mining.openTable){
        game->inventory.near=true;
        game->inventory.crafting=true;
    }
    if(game->items.editingFilter || game->mining.openTable || game->mining.motorPanel || game->items.builder || game->items.active || game->items.chest){
        if(game->mining.motorPanel) SetExitKey(KEY_NULL);
        game->player.flightTap=0;
        game->inventory.open=true; game->inventory.gear=false;
        EnableCursor();
    }
    game->player.carried=game->items.slots[game->items.selected].id;
    memcpy(game->player.armor,game->items.equipped,sizeof game->player.armor);
}

void RelayDraw(RelayGame *game)
{
    float rain=game->weather.intensity;
    float storm=Clamp(rain-2,0,1);
    float day=game->life.daylight*(1-.038f*rain-.49f*storm);
    Shader shaders[]={game->landscape.material.shader,game->horizon.shader,game->landscape.gearShader,game->avatar.asset.shader};
    SetShaderValue(shaders[1],GetShaderLocation(shaders[1],"rain"),&rain,SHADER_UNIFORM_FLOAT);
    for(int i=0;i<2;i++) SetShaderValue(shaders[i],GetShaderLocation(shaders[i],"daylight"),&day,SHADER_UNIFORM_FLOAT);
    for(int i=0;i<2;i++) SetShaderValue(shaders[i],GetShaderLocation(shaders[i],"clockTime"),&game->life.clock,SHADER_UNIFORM_FLOAT);
    float flame=1+.045f*sinf(GetTime()*11)+.032f*sinf(GetTime()*23);
    SetShaderValue(shaders[0],GetShaderLocation(shaders[0],"flame"),&flame,SHADER_UNIFORM_FLOAT);
    float held=game->terrain.blocks.byId[game->player.carried].emission/15.f;
    if(game->player.burning>0) held=fmaxf(held,.83f);
    SetShaderValue(shaders[0],GetShaderLocation(shaders[0],"heldLight"),&held,SHADER_UNIFORM_FLOAT);
    int tintLoc=GetShaderLocation(shaders[3],"localTint");
    int lowLoc=GetShaderLocation(shaders[3],"lowTint");
    int gearLoc=GetShaderLocation(shaders[2],"objectTint");
    Vector3 tint={1,1,1};
    if(game->inventory.open && game->inventory.gear){
        SetShaderValue(shaders[3],tintLoc,&tint,SHADER_UNIFORM_VEC3);
        SetShaderValue(shaders[3],lowLoc,&tint,SHADER_UNIFORM_VEC3);
        SetShaderValue(shaders[2],gearLoc,&tint,SHADER_UNIFORM_VEC3);
        RenderPodium(game);
    }
    ClearBackground((Color){40, 45, 67, 255});
    Camera3D camera=GameCamera(game);
    float shake=game->mining.fire.shake;
    if(shake>0){
        float phase=(float)fmod(GetTime(),100);
        camera.target=Vector3Add(camera.target,Vector3Scale((Vector3){sinf(87*phase),cosf(113*phase),sinf(59*phase)},
            .043f*shake*shake*Vector3Distance(camera.position,camera.target)));
    }
    bool underwater=Submerged(&game->terrain,camera.position);
    float immersion=underwater?1.f:0.f;
    Shader powder=game->landscape.powderShader;
    float azimuth=2*PI*game->life.clock;
    Vector3 key={cosf(azimuth),fmaxf(.29f,sinf(azimuth)),-.38f};
    SetShaderValue(powder,GetShaderLocation(powder,"keyLight"),&key,SHADER_UNIFORM_VEC3);
    float seconds=fmod(GetTime(),4096);
    SetShaderValue(shaders[0],GetShaderLocation(shaders[0],"immersion"),&immersion,SHADER_UNIFORM_FLOAT);
    SetShaderValue(shaders[0],GetShaderLocation(shaders[0],"waterTime"),&seconds,SHADER_UNIFORM_FLOAT);
    LightField *field=&game->landscape.light;
    field->day=day;
    field->flicker=flame;
    Vector3 chest=game->player.position;
    chest.y+=.64f;
    LightFire(&game->mining.fire,&game->landscape,camera.position,chest,held>0);
    float skyLight=SampleLight(field,camera.position).x;
    int cx=floorf(camera.position.x/BLOCK),cz=floorf(camera.position.z/BLOCK);
    int ceiling=0;
    for(int y=(int)floorf(camera.position.y/BLOCK)+1;y<HEIGHT && ceiling<3;y++){
        int id=BlockAt(&game->terrain,cx,y,cz);
        if(id && !HasParts(game->terrain.blocks.byId[id].role)) ceiling++;
    }
    float cave=Clamp((.62f-skyLight)*2.2f,0,1)*Clamp(ceiling*.5f,0,1);
    if(camera.position.y<SEA_LEVEL*BLOCK && skyLight<.15f) cave=1;
    game->landscape.caveFog=cave;
    SetShaderValue(shaders[0],GetShaderLocation(shaders[0],"caveFog"),&cave,SHADER_UNIFORM_FLOAT);
    UpdateShadows(&game->landscape,game->life.clock);
    if(underwater) ClearBackground((Color){3,10+61*day,14+75*day,255});
    else if(cave>.72f)
        ClearBackground((Color){6,9,15,255});
    else DrawHorizon(&game->horizon, camera);
    BeginMode3D(camera);
    DrawLandscape(&game->landscape,camera,game->player.position);
    bool guide=!game->inventory.open && !game->chat.open && !game->life.sleep;
    DrawMachines(&game->machines,&game->landscape,game->items.kilns,camera,guide?&game->mining.machine:NULL);
    DrawCircuit(game,camera);
    DrawLife(&game->life,&game->landscape,camera);
    tint=ObjectTint(field,chest);
    SetShaderValue(shaders[2],gearLoc,&tint,SHADER_UNIFORM_VEC3);
    DrawDrops(&game->items,&game->terrain,&game->landscape,camera.position);
    DrawChips(&game->mining,&game->landscape);
    const FireSystem *fire=&game->mining.fire;
    for(int i=0;i<8;i++) if(fire->rounds[i].life>0){
        float t=fire->rounds[i].life;
        DrawItemBlock(&game->landscape,game->terrain.blocks.byId+game->terrain.blocks.id[TNT],
            fire->rounds[i].pos,QuaternionFromEuler(8*t,5*t,0),.12f,-1);
    }
    DrawFire(&game->mining.fire,&game->terrain,camera);
    DrawSteam(game,camera);
    DrawTorchGlow(&game->machines,camera,game->mining.fire.sprite);
    if(!game->inventory.open && game->mining.preview) FurnitureOutline(game->mining.tableCenter,game->mining.plan);
    Vector3 lower=game->player.position;
    lower.y+=.13f;
    Vector3 low=ObjectTint(field,lower);
    if(game->player.burning){
        float heat=Clamp(game->player.burning,0,1);
        tint=Vector3Lerp(tint,(Vector3){1.45f*flame,.59f,.21f},heat);
        low=Vector3Lerp(low,(Vector3){1.6f*flame,.39f,.08f},heat);
    }
    SetShaderValue(shaders[2],gearLoc,&tint,SHADER_UNIFORM_VEC3);
    SetShaderValue(shaders[3],lowLoc,&low,SHADER_UNIFORM_VEC3);
    SetShaderValue(shaders[3],tintLoc,&tint,SHADER_UNIFORM_VEC3);
    DrawAvatar(&game->avatar, &game->player, &game->view,&game->landscape);
    DrawBurning(game,camera);
    DrawHabitat(game,camera);
    DrawWater(&game->landscape,&game->terrain,camera,day,game->life.clock);
    if(!underwater) DrawRain(game,camera);
    EndMode3D();
    if(storm>0) DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade((Color){45,37,99,255},.24f*storm));
    if(underwater) DrawRectangleGradientV(0,0,GetScreenWidth(),GetScreenHeight(),
        (Color){5,106,128,54},(Color){1,36,65,94});
    if(game->player.burning || game->player.hurtTime>.65f){
        float fire=Clamp(game->player.burning,0,1);
        float alpha=fire?fire*(.41f+.08f*sinf(12*seconds)):Clamp(game->player.hurtTime-.65f,0,.26f);
        Color hot=Fade(fire?ORANGE:RED,alpha);
        int w=GetScreenWidth(),h=GetScreenHeight();
        DrawRectangleGradientH(0,0,w/9,h,hot,BLANK);
        DrawRectangleGradientH(w-w/9,0,w/9,h,BLANK,hot);
        DrawRectangleGradientV(0,h-h/6,w,h/6,BLANK,hot);
    }
    if(game->mining.fire.flash>0)
        DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade((Color){255,222,156,255},game->mining.fire.flash*.56f));
    if(game->steam.flash>0)
        DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade((Color){223,241,249,255},game->steam.flash*.62f));
    if(game->mining.motorPanel) DrawMotorPanel(game);
    else if(game->inventory.open) DrawInventory(game);
    else DrawHud(&game->player,&game->items,&game->landscape);
    if(guide && game->mining.noticeTime>0){
        Font font=game->inventory.font;
        float size=Clamp(GetScreenWidth()*.017f,14,21);
        float w=MeasureTextEx(font,game->mining.notice,size,.3f).x;
        float x=.5f*(GetScreenWidth()-w),y=GetScreenHeight()*.66f;
        DrawRectangle(x-10,y-4,w+20,size+10,Fade(BLACK,.78f));
        DrawTextEx(font,game->mining.notice,(Vector2){x,y},size,.3f,RAYWHITE);
    }
    if(guide) DrawInspection(game);
    if(guide) DrawMachineHud(game->inventory.font,&game->machines,&game->terrain,
         game->mining.aimed?&game->mining.target:NULL,&game->mining.machine);
    if(!game->inventory.open) DrawChat(game);
    if(game->debug && !game->inventory.open){
        Vector3 p=game->player.position;
        const char *mode=game->player.flying?"FLY":game->player.swimWeight>.5f?"SWIM":"";
        DrawRectangle(12,12,408,58,(Color){6,13,22,190});
        double mean=game->playSeconds>0?game->frames/game->playSeconds:GetFPS();
        DrawText(TextFormat("%d FPS   ORT %.1f FPS   %.1f ms   %s",GetFPS(),mean,1000*GetFrameTime(),mode),22,19,18,(Color){146,241,208,255});
        DrawText(TextFormat("XYZ   %.1f   %.1f   %.1f",game->terrain.ox+p.x/BLOCK,p.y/BLOCK,game->terrain.oz+p.z/BLOCK),22,44,18,WHITE);
    }
    if(game->steam.warning>0){
        const char *msg=TextFormat("Kazan %.1f / %d bar   |   Buhar motoru tak veya ısıyı kes",game->steam.warning,BURST_BAR);
        Font font=game->inventory.font;
        float width=MeasureTextEx(font,msg,17,.35f).x;
        float x=(GetScreenWidth()-width)*.5f;
        float y=game->inventory.open?3:76;
        DrawRectangle(x-12,y,width+24,26,(Color){111,39,23,250});
        DrawTextEx(font,msg,(Vector2){x,y+2},17,.35f,(Color){255,234,171,255});
    }
    if(game->life.sleep>0 || game->life.notice>0){
        float fade=game->life.sleep>0?Clamp((1-fabsf(game->life.sleep-1))*1.5f,0,1):0;
        if(fade>0) DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade(BLACK,fade));
        const char *msg=fade>0?"Sleeping...":"You can only sleep at night";
        DrawText(msg,(GetScreenWidth()-MeasureText(msg,18))/2,GetScreenHeight()/2+42,18,Fade(WHITE,game->life.sleep>0?fade:1));
    }
}

static void SaveSession(RelayGame *g)
{
    AutosavePockets(g);
    if(!g->worldBlocked && !SaveWorld(g,g->valley?"valley.dat":"world.dat")) TraceLog(LOG_WARNING,"World save failed");
}

static void UpdateFrame(void *context, float dt)
{
    RelayGame *g=context;
    float frame=GetFrameTime();
    if(frame>0 && !IsWindowMinimized()){
        g->playSeconds+=frame;
        g->frames++;
    }
    static float saveTime;
    saveTime+=dt;
    if(saveTime>=5){ SaveSession(g); saveTime=0; }
    if(UpdateChat(g,dt)){
        RelayStep(g,(Controls){0},dt);
        return;
    }
    if(!g->life.sleep && !g->mining.motorPanel && IsKeyPressed(KEY_TAB)){
        StepEnvironment(g,dt);
        StepWorkshop(g,NULL,dt);
        g->player.flightTap=0;
        g->inventory.open=!g->inventory.open;
        if(g->inventory.open) g->inventory.gear=false;
        if(g->inventory.open) g->inventory.crafting=false;
        g->items.active=NULL;
        g->items.editingFilter=false;
        g->items.builder=false;
        g->items.chest=NULL;
        if(!g->inventory.open) StowInventory(g);
        g->inventory.near=NearbyBench(&g->player);
        g->mining.elapsed=0;
        g->landscape.target=(Vector4){0};
        if(g->inventory.open) EnableCursor();
        else DisableCursor();
        return;
    }
    if(g->inventory.open){
        StepEnvironment(g,dt);
        StepWorkshop(g,NULL,dt);
        StepKilns(&g->items,&g->terrain.blocks,dt);
        StepLife(&g->life,&g->player,(Vector3){0},dt);
        if(g->mining.motorPanel) UpdateMotorPanel(g);
        else UpdateInventory(g);
        return;
    }
    Controls controls=ReadControls();
    RelayStep(context,controls,dt);
}

static void DrawFrame(void *context)
{
    RelayDraw(context);
}

void RelayPlay(RelayGame *game)
{
    const char *pockets=game->valley?"valley-items.dat":"inventory.dat";
    if(FileExists(pockets) && !ReadPockets(game,pockets)){
        TraceLog(LOG_WARNING,"Invalid %s, preserving original",pockets);
        const char *backup=TextFormat("inventory-%lld.invalid",(long long)time(NULL));
        game->saveBlocked=FileExists(backup) || rename(pockets,backup)!=0;
    }
    EngineRun(game, UpdateFrame, DrawFrame);
    StowInventory(game);
    SaveSession(game);
}

