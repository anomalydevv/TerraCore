#pragma once
#include "player/player.h"

enum { CALL_COW, CALL_PIG, CALL_SHEEP, CALL_RABBIT, PICKUP, CONTACT, TREAD, EXPLOSION, PRESS_BONK,
       STEP_SOIL,STEP_GRASS,STEP_GRAVEL,STEP_SAND,STEP_SNOW,STEP_WOOD,STEP_METAL,STEP_GLASS,
       STEP_CLOTH,STEP_BELT,STEP_STONE,STEP_SPLASH,SWISH,IMPACT,SECOND_STEP,STEP_MATERIALS=STEP_SPLASH-STEP_SOIL+1,
       STEP_TAKES=4,CLIP_COUNT=SECOND_STEP+(STEP_TAKES-1)*STEP_MATERIALS };
enum { MIX_RATE=48000, MIX_FRAMES=1536, VOICES=32 };
typedef struct { float sky,space,echo,delay,underwater; } Room;
typedef struct { float *samples; int frames; } Clip;
typedef struct {
    const Clip *clip;
    int delay;
    float cursor,speed,left,right,filter,previous;
} Voice;
typedef struct {
    AudioStream stream;
    Clip clips[CLIP_COUNT];
    Voice voices[VOICES];
    Room room;
    float probeTime,elapsed,volume[4],footTime;
    int lastTake;
    bool measured;
} Acoustics;

int Footstep(int role);
Room ProbeRoom(const Terrain *t,Vector3 ear);
float Transmission(const Terrain *t,Vector3 from,Vector3 to);
void LoadAcoustics(Acoustics *s);
void FreeAcoustics(Acoustics *s);
void ResetAcoustics(Acoustics *s);
void Emit(Acoustics *s,const Player *p,int clip,Vector3 source,float gain,float pitch);
void MixVoices(Acoustics *s,float *out,int frames);
void StepAcoustics(Acoustics *s,Music ambience[4],const Player *p,float daylight,float dt);
