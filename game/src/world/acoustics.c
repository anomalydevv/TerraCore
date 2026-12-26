#include "world/acoustics.h"
#include "raymath.h"
#include <math.h>
#include <string.h>

static Vector3 Ear(const Player *p){ return Vector3Add(p->position,(Vector3){0,.70f,0}); }

static int Surface(const Terrain *t,Vector3 p)
{
    int id=BlockAt(t,floorf(p.x/BLOCK),floorf(p.y/BLOCK),floorf(p.z/BLOCK));
    int r=t->blocks.byId[id].role;
    return r==TORCH || IsMachine(r)?AIR:r;
}

// Estimate sky exposure separately from usable volume. A high stone vault
// shelters the listener but still has room for long reflections.
Room ProbeRoom(const Terrain *t,Vector3 ear)
{
    float sky=0,space=0,hard=0,range=0;
    for(int ring=0;ring<3;ring++) for(int i=0;i<12;i++){
        float a=(i+.37f*ring)*PI/6;
        Vector3 dir=Vector3Normalize((Vector3){cosf(a),ring==0?0:ring==1?.45f:2.2f,sinf(a)});
        int role=AIR;
        float dist=.25f;
        for(;dist<20;dist+=.25f){
            role=Surface(t,Vector3Add(ear,Vector3Scale(dir,dist)));
            if(role) break;
        }
        if(ring==2 && !role) sky+=1.f/12;
        space+=Clamp((dist-1.25f)/6,0,1)/36;
        float reflect=role==WOOL || role==NEEDLES?.07f:
                      role==WOOD || role==PLANK || role==GRASS || role==DIRT?.42f:role?.96f:.35f;
        hard+=reflect/36;
        range+=dist/36;
    }
    // Narrow rooms suppress repeats. Open ground has a faint distant return.
    float wet=Clamp((space-.14f)/.58f,0,1);
    float water=Submerged(t,ear)?1:0;
    return (Room){Clamp(sky,0,1),space,wet*(.055f+.25f*hard)*(1-.92f*water),
                  .026f+2*range/343.f,water};
}

// Integrate material loss once per crossed cell, excluding source/listener.
float Transmission(const Terrain *t,Vector3 from,Vector3 to)
{
    float length=Vector3Distance(from,to),gain=1;
    int steps=ceilf(length/(BLOCK*.45f)),prev=-1;
    for(int i=1;i<steps;i++){
        Vector3 p=Vector3Lerp(from,to,(float)i/steps);
        int x=floorf(p.x/BLOCK),y=floorf(p.y/BLOCK),z=floorf(p.z/BLOCK);
        if((unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE) continue;
        int key=(x*SIDE+z)*HEIGHT+y;
        if(key==prev || (x==floorf(from.x/BLOCK) && y==floorf(from.y/BLOCK) && z==floorf(from.z/BLOCK)) ||
           (x==floorf(to.x/BLOCK) && y==floorf(to.y/BLOCK) && z==floorf(to.z/BLOCK))) continue;
        prev=key;
        int role=Surface(t,p);
        if(role) gain*=role==NEEDLES?.86f:role==WOOD || role==PLANK?.59f:role==WOOL?.19f:.36f;
        else if(WaterAt(t,x,y,z)) gain*=.88f;
        if(gain<.018f) break;
    }
    return gain;
}

int Footstep(int role)
{
    if(IsTable(role) || (role>=JOINERY0 && role<=JOINERY9) || IsDoor(role)) return STEP_WOOD;
    if(IsBed(role)) return STEP_CLOTH;
    if(role==GLASS || role==TANK || role==CALCITE || role==DIAMOND) return STEP_GLASS;
    if(IsMachine(role) || role==FUNNEL || role==IRON_BLOCK || role==TITANIUM_BLOCK) return STEP_METAL;
    switch(role){
        case GRASS:case SAPLING:case KELP:case CACTUS:case NEEDLES:case GLOWCAP:return STEP_GRASS;
        case DIRT:return STEP_SOIL;
        case GRAVEL:case COAL:return STEP_GRAVEL;
        case SAND:return STEP_SAND;
        case SNOW:return STEP_SNOW;
        case BELT:return STEP_BELT;
        case WOOL:return STEP_CLOTH;
        case WOOD:case PLANK:case CHEST:case BUILDER:case TNT:case TORCH:return STEP_WOOD;
        default:return STEP_STONE;
    }
}

void LoadAcoustics(Acoustics *s)
{
    const char *names[]={"cow","pig","sheep","rabbit","pickup","contact","tread","blast","press",
        "step_soil","step_grass","step_gravel","step_sand","step_snow","step_wood","step_metal","step_glass",
        "step_cloth","step_belt","step_stone","step_splash","swish","impact"};
    _Static_assert(sizeof names/sizeof *names==SECOND_STEP,"Missing sound");
    for(int i=0;i<CLIP_COUNT;i++){
        int take=i>=SECOND_STEP?1+(i-SECOND_STEP)/STEP_MATERIALS:0;
        int base=take?STEP_SOIL+(i-SECOND_STEP)%STEP_MATERIALS:i;
        const char *path=TextFormat("assets/audio/%s%s.wav",names[base],(const char*[]){"","_b","_c","_d"}[take]);
        if(!FileExists(path)) continue;
        Wave wave=LoadWave(path);
        if(!IsWaveValid(wave)) continue;
        WaveFormat(&wave,MIX_RATE,16,1);
        if(wave.channels==1 && wave.sampleRate==MIX_RATE)
            s->clips[i]=(Clip){LoadWaveSamples(wave),(int)wave.frameCount};
        UnloadWave(wave);
    }
    if(!IsAudioDeviceReady()) return;
    SetAudioStreamBufferSizeDefault(MIX_FRAMES);
    s->stream=LoadAudioStream(MIX_RATE,32,2);
    SetAudioStreamBufferSizeDefault(0);
    if(IsAudioStreamValid(s->stream)) PlayAudioStream(s->stream);
}

void FreeAcoustics(Acoustics *s)
{
    if(IsAudioStreamValid(s->stream)) UnloadAudioStream(s->stream);
    for(int i=0;i<CLIP_COUNT;i++) if(s->clips[i].samples) UnloadWaveSamples(s->clips[i].samples);
    *s=(Acoustics){0};
}

void ResetAcoustics(Acoustics *s)
{
    memset(s->voices,0,sizeof s->voices);
    s->measured=false;
    s->probeTime=s->footTime=0;
}

static void Start(Acoustics *s,int clip,float gain,float pan,float speed,float delay,float filter)
{
    if(gain<.001f || !s->clips[clip].samples) return;
    for(int i=0;i<VOICES;i++) if(!s->voices[i].clip){
        s->voices[i]=(Voice){.clip=s->clips+clip,.delay=(int)(delay*MIX_RATE),.speed=speed,
            .left=gain*sqrtf(.5f-.46f*pan),.right=gain*sqrtf(.5f+.46f*pan),.filter=filter};
        return;
    }
}

void Emit(Acoustics *s,const Player *p,int clip,Vector3 source,float gain,float pitch)
{
    if(!s->clips[clip].samples) return;
    Vector3 ear=Ear(p),d=Vector3Subtract(source,ear);
    float dist=Vector3Length(d);
    if(dist>42) return;
    float pan=Clamp((d.x*cosf(p->yaw)+d.z*sinf(p->yaw))/fmaxf(dist,.6f),-1,1);
    float pass=Transmission(p->terrain,ear,source);
    Room r=s->room;
    gain*=pass*(1-.54f*r.underwater)/(1+.078f*dist+.009f*dist*dist);
    float delay=dist/343.f;
    float clear=(.06f+.93f*pass*pass)*(1-.89f*r.underwater);
    Start(s,clip,gain,pan,pitch,delay,clear);
    if(r.echo>0){
        Start(s,clip,gain*r.echo,.42f*pan-.33f,pitch,delay+r.delay,clear*.48f);
        Start(s,clip,gain*r.echo*.51f,.3f*pan+.42f,pitch,delay+r.delay*1.72f,clear*.23f);
        Start(s,clip,gain*r.echo*.21f,-.26f*pan,pitch,delay+r.delay*2.46f,clear*.16f);
    }
}

// Mix only recorded PCM. Delays are in samples, independent of rendering FPS.
// The main thread owns all voices, the device reads completed stereo buffers.
void MixVoices(Acoustics *s,float *out,int frames)
{
    memset(out,0,2*frames*sizeof *out);
    for(int i=0;i<VOICES;i++){
        Voice *v=s->voices+i;
        if(!v->clip) continue;
        int start=v->delay<frames?v->delay:frames;
        v->delay-=start;
        for(int j=start;j<frames;j++){
            int k=(int)v->cursor;
            if(k+1>=v->clip->frames){ v->clip=NULL;break; }
            const float *pcm=v->clip->samples+k;
            float sample=Lerp(pcm[0],pcm[1],v->cursor-k);
            v->previous+=v->filter*(sample-v->previous);
            out[2*j]+=v->previous*v->left;
            out[2*j+1]+=v->previous*v->right;
            v->cursor+=v->speed;
        }
    }
    for(int i=0;i<2*frames;i++) out[i]=Clamp(out[i],-.98f,.98f);
}

void StepAcoustics(Acoustics *s,Music ambience[4],const Player *p,float daylight,float dt)
{
    if(!p->terrain) return;
    s->elapsed+=dt;
    s->footTime-=dt;
    s->probeTime-=dt;
    if(s->probeTime<=0){
        s->room=ProbeRoom(p->terrain,Ear(p));
        s->probeTime=.12f;
    }
    Room r=s->room;
    float outside=r.sky*(1-r.underwater);
    float breeze=.74f+.17f*sinf(s->elapsed*.41f)+.09f*sinf(s->elapsed*.93f);
    float target[]={.095f*breeze*outside,.19f*outside*daylight,.102f*outside*(1-daylight),
                    (.105f+.09f*r.space)*(1-outside)};
    for(int i=0;i<4;i++){
        s->volume[i]=Lerp(s->volume[i],target[i],s->measured?1-expf(-dt*2.75f):1);
        if(IsMusicValid(ambience[i])){
            SetMusicVolume(ambience[i],s->volume[i]);
            UpdateMusicStream(ambience[i]);
        }
    }
    s->measured=true;
    if(IsAudioStreamValid(s->stream)){
        float stereo[MIX_FRAMES*2];
        for(int i=0;i<2 && IsAudioStreamProcessed(s->stream);i++){
            MixVoices(s,stereo,MIX_FRAMES);
            UpdateAudioStream(s->stream,stereo,MIX_FRAMES);
        }
    }
}
