#pragma once
#include "world/voxel.h"

void PreparePlan(Landscape *scene,const Terrain *t,float x,float z);
const Terrain *ConsumePlan(Landscape *scene,const Terrain *t,int dx,int dz);
void FreePlan(struct StreamPlan *plan);
