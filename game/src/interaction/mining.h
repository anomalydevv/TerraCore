#pragma once
#include "ecology/life.h"
#include "interaction/fire.h"
#include "workshop/machines.h"

typedef struct {
    Vector3 pos,velocity;
    float life,size;
    Color color;
    int block;
} Chip;
typedef struct {
    int x,y,z,next;
    float elapsed,repeatDelay;
    bool awaitRelease,preview,aimed,turning,motorPanel,dragging,openTable;
    int inspected;
    BlockPos target,wireStart;
    bool wiring;
    float noticeTime,cutTime;
    char notice[128];
    MachinePlan machine;
    Vector3 tableCenter;
    Footprint plan;
    Chip chips[96];
    FireSystem fire;
} Mining;

void StepLoose(Mining *m,Terrain *t,Landscape *s,Player *p,Items *it,Acoustics *audio,float dt);
void Mine(Mining *m,Machines *machines,Terrain *t,Landscape *s,Player *p,Camera3D cam,Items *items,Life *life,Controls input,float dt);
void DrawChips(const Mining *m,const Landscape *s);
