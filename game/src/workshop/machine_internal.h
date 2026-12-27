#pragma once
#include "workshop/machines.h"

static inline BlockPos Offset(BlockPos p,int axis,int amount)
{
    if(axis==0) p.x+=amount;
    if(axis==1) p.y+=amount;
    if(axis==2) p.z+=amount;
    return p;
}

static inline int Coord(BlockPos p,int axis){ return axis==0?p.x:axis==1?p.y:p.z; }

static inline const BlockDef *At(const Terrain *t,BlockPos p)
{
    return &t->blocks.byId[BlockAt(t,p.x,p.y,p.z)];
}

static inline int Key(BlockPos p){ return (p.x*SIDE+p.z)*HEIGHT+p.y; }

static inline int Level(const Terrain *t,BlockPos p){ return WaterAt(t,p.x,p.y,p.z); }

static inline BlockPos Neighbour(BlockPos p,int d){ return Offset(p,d/2,d%2?-1:1); }

int MachineIndex(const Machines *m,BlockPos p);
void StepPlumbing(Machines *m,Terrain *t,float dt);
void StepPresses(Machines *m,const Terrain *t,Player *player,Items *items,Acoustics *audio);
void RideBelt(const Machines *m,const Terrain *t,Player *p,float dt);
void StepConveyors(Machines *m,const Terrain *t,Items *it,float dt);
void EjectFunnel(Machines *m,const Terrain *t,Machine *f,Items *it);
void MixWool(Machine *bowl,const BlockFactory *f,float dt);
bool TryFunnelIntake(Machines *m,BlockPos q,Drop *d);
Vector3 BeltTop(BlockPos p);
