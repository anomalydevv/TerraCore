#pragma once
#include "interaction/mining.h"

void Notice(Mining *m,const char *message);
bool WireClick(Mining *m,Terrain *t,Items *items,Player *p,bool found);
void StepCircuit(RelayGame *g,float dt);
void DrawCircuit(const RelayGame *g,Camera3D cam);
