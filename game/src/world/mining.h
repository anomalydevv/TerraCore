#pragma once
#include "world/life.h"
#include "world/fire.h"
#include "world/machines.h"

typedef struct {
    Vector3 pos,velocity;
    float life,size;
    Color color;
} Chip;
typedef struct {
    int x,y,z,next;
    float elapsed,repeatDelay;
    bool preview,aimed,turning,motorPanel,dragging,openTable;
    int inspected;
    BlockPos target;
    MachinePlan machine;
    Vector3 tableCenter;
    Footprint plan;
    Chip chips[96];
    FireSystem fire;
} Mining;

void StepLoose(Mining *m,Terrain *t,Landscape *s,Player *p,Items *it,Acoustics *audio,float dt);
void Mine(Mining *m,Machines *machines,Terrain *t,Landscape *s,Player *p,Camera3D cam,Items *items,Life *life,Controls input,float dt);
void DrawChips(const Mining *m);
