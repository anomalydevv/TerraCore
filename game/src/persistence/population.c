#include "persistence/population.h"
#include <math.h>
#include <string.h>

// Explicit scalar records keep model handles, pointers and struct padding out of saves.
bool WritePopulation(FILE *file,const Life *life)
{
    unsigned char header[]={1,NIGHT_LIMIT,HERD,SHOALS,SCHOOL};
    if(fwrite(header,sizeof header,1,file)!=1 || fwrite(&life->night.arrival,sizeof(float),1,file)!=1) return false;
    for(int i=0;i<NIGHT_LIMIT;i++){
        const Hunter *a=life->night.enemies+i;
        float v[]={a->pos.x,a->pos.y,a->pos.z,a->hp,a->yaw,a->stride,a->windup,a->cooldown,
            a->stun,a->hurt,a->fade,a->kind,a->summoned,a->tracking,a->patrol,a->memory,
            a->lastSeen.x,a->lastSeen.y,a->lastSeen.z,a->burning};
        if(fwrite(v,sizeof v,1,file)!=1) return false;
    }
    for(int i=0;i<HERD;i++){
        const Animal *a=life->animals+i;
        float v[]={a->pos.x,a->pos.y,a->pos.z,a->yaw,a->wait,a->stride,a->startle,a->rest,a->hp,a->hurt,a->type,a->moving};
        if(fwrite(v,sizeof v,1,file)!=1) return false;
    }
    for(int i=0;i<SHOALS;i++){
        const Shoal *s=life->shoals+i;
        float v[]={s->yaw,s->turn,s->delay,s->count};
        if(fwrite(v,sizeof v,1,file)!=1) return false;
        for(int j=0;j<s->count;j++){
            const Fish *a=s->fish+j;
            float fish[]={a->pos.x,a->pos.y,a->pos.z,a->yaw,a->phase,a->size,a->vel.x,a->vel.y,a->vel.z};
            if(fwrite(fish,sizeof fish,1,file)!=1) return false;
        }
    }
    return true;
}

static bool Values(FILE *file,float *v,int count)
{
    if(fread(v,sizeof(float),count,file)!=(size_t)count) return false;
    for(int i=0;i<count;i++) if(!isfinite(v[i]) || fabsf(v[i])>1e8f) return false;
    return true;
}

static bool IndexValue(float x,int limit){ return x>=0 && x<limit && floorf(x)==x; }

bool ReadPopulation(FILE *file,Population *p)
{
    unsigned char header[5],expected[]={1,NIGHT_LIMIT,HERD,SHOALS,SCHOOL};
    if(fread(header,sizeof header,1,file)!=1 || memcmp(header,expected,sizeof header) ||
       !Values(file,&p->arrival,1)) return false;
    for(int i=0;i<NIGHT_LIMIT;i++){
        float v[20];
        if(!Values(file,v,20) || !IndexValue(v[11],2) || !IndexValue(v[12],2) ||
           !IndexValue(v[13],2) || !IndexValue(v[19],2) || v[10]<0 || v[10]>1 || v[6]>.7f) return false;
        p->enemies[i]=(Hunter){.pos={v[0],v[1],v[2]},.hp=v[3],.yaw=v[4],.stride=v[5],.windup=v[6],
            .cooldown=v[7],.stun=v[8],.hurt=v[9],.fade=v[10],.kind=(int)v[11],.summoned=v[12],
            .tracking=v[13],.patrol=v[14],.memory=v[15],.lastSeen={v[16],v[17],v[18]},.burning=v[19]};
    }
    for(int i=0;i<HERD;i++){
        float v[12];
        if(!Values(file,v,12) || !IndexValue(v[10],4) || !IndexValue(v[11],2)) return false;
        p->animals[i]=(Animal){{v[0],v[1],v[2]},v[3],v[4],v[5],v[6],v[7],v[8],v[9],(int)v[10],v[11]};
    }
    for(int i=0;i<SHOALS;i++){
        Shoal *s=p->shoals+i;
        float v[4];
        if(!Values(file,v,4) || !IndexValue(v[3],SCHOOL+1)) return false;
        s->yaw=v[0]; s->turn=v[1]; s->delay=v[2]; s->count=(int)v[3];
        for(int j=0;j<s->count;j++){
            float a[9];
            if(!Values(file,a,9) || a[5]<=0 || a[5]>2) return false;
            s->fish[j]=(Fish){{a[0],a[1],a[2]},a[3],a[4],a[5],{a[6],a[7],a[8]}};
        }
    }
    return true;
}

void ApplyPopulation(Life *life,const Population *p)
{
    memcpy(life->night.enemies,p->enemies,sizeof p->enemies);
    memcpy(life->animals,p->animals,sizeof p->animals);
    memcpy(life->shoals,p->shoals,sizeof p->shoals);
    life->night.arrival=p->arrival;
    life->pasture.stale=true;
}
