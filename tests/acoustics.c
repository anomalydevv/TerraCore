#include "audio/acoustics.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if(!(test)){fprintf(stderr,"line %d: %s\n",__LINE__,#test);return 1;} } while(0)

static Terrain terrain;
static float stereo[2*MIX_RATE];

static void Chamber(int radius,int role)
{
    memset(terrain.cells,0,sizeof terrain.cells);
    for(int x=-radius;x<=radius;x++) for(int y=-radius;y<=radius;y++) for(int z=-radius;z<=radius;z++)
        if(x==-radius || x==radius || y==-radius || y==radius || z==-radius || z==radius)
            terrain.cells[96+x][96+z][40+y]=terrain.blocks.id[role];
}

static float Energy(int channel,int begin,int end)
{
    float energy=0;
    for(int i=begin;i<end;i++) energy+=stereo[i*2+channel]*stereo[i*2+channel];
    return energy;
}

int main(void)
{
    CHECK(LoadBlocks(&terrain.blocks,"assets/blocks.json"));
    Vector3 ear={48.25f,20.25f,48.25f};
    Player player={.terrain=&terrain,.position={48.25f,19.55f,48.25f}};
    Room outside=ProbeRoom(&terrain,ear);
    CHECK(outside.sky>.98f && outside.echo>.08f);
    Acoustics audio={0};
    LoadAcoustics(&audio);
    Music ambience[4]={0};
    StepAcoustics(&audio,ambience,&player,1,.15f);
    CHECK(audio.volume[0]>0 && audio.volume[0]<.1f && audio.volume[3]<.001f);
    // Validate the source files without sending any sound to the speakers.
    CHECK(!IsAudioDeviceReady());
    for(int i=0;i<EXPLOSION;i++) CHECK(audio.clips[i].samples);
    for(int i=STEP_SOIL;i<CLIP_COUNT;i++) CHECK(audio.clips[i].samples && audio.clips[i].frames>0);
    for(int r=1;r<ROLE_COUNT;r++) CHECK(Footstep(r)>=STEP_SOIL && Footstep(r)<=STEP_STONE);
    CHECK(Footstep(IRON_BLOCK)!=Footstep(PLANK) && Footstep(WOOL)!=Footstep(SNOW));
    CHECK(audio.clips[PRESS_BONK].samples && audio.clips[PRESS_BONK].frames>0);
    const char *ambient[]={"wind","birds","night","shelter"};
    for(int i=0;i<4;i++){
        Wave wave=LoadWave(TextFormat("assets/audio/%s.wav",ambient[i]));
        CHECK(IsWaveValid(wave));
        UnloadWave(wave);
    }
    Vector3 right={52.25f,20.25f,48.25f};
    Emit(&audio,&player,CONTACT,right,.5f,1);
    CHECK(audio.voices[0].delay>550 && audio.voices[0].delay<570);
    MixVoices(&audio,stereo,MIX_RATE);
    float direct=Energy(1,0,5000),late=Energy(1,6000,MIX_RATE);
    CHECK(Energy(1,0,550)==0 && direct>Energy(0,0,5000)*4 && late>0 && late<direct);
    CHECK(Transmission(&terrain,ear,right)==1);
    terrain.cells[100][96][40]=terrain.blocks.id[STONE];
    CHECK(Transmission(&terrain,ear,right)<.4f);
    Emit(&audio,&player,CONTACT,right,.5f,1);
    MixVoices(&audio,stereo,MIX_RATE);
    CHECK(Energy(1,0,5000)<direct*.16f);
    Chamber(12,STONE);
    Room cave=ProbeRoom(&terrain,ear);
    CHECK(cave.sky==0 && cave.echo>outside.echo && cave.delay<outside.delay);
    Chamber(12,WOOL);
    CHECK(ProbeRoom(&terrain,ear).echo<cave.echo*.5f);
    Chamber(2,STONE);
    for(int i=0;i<60;i++) StepAcoustics(&audio,ambience,&player,.8f,.05f);
    CHECK(audio.volume[0]<.0005f && audio.volume[1]<.0005f && audio.volume[3]>.05f);
    CHECK(audio.room.echo==0);
    Emit(&audio,&player,CONTACT,ear,.5f,1);
    MixVoices(&audio,stereo,MIX_RATE);
    CHECK(Energy(0,0,5000)>0 && Energy(0,5000,MIX_RATE)==0);
    Chamber(12,STONE);
    terrain.water[96][96][40]=WATER_SOURCE;
    CHECK(ProbeRoom(&terrain,ear).echo<cave.echo*.1f);
    FreeAcoustics(&audio);
    return 0;
}
