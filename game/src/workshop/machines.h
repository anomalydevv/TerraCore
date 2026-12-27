#pragma once
#include "inventory/items.h"
#include "ecology/life.h"

// Values 0..4 encode the five presets in saved games through version 20.
enum { MOTOR_OFFSET=5, MAX_MOTOR_RPM=512, BURST_BAR=8 };
// More contact area heats the water in parallel. The steam outlet has
// a smaller allowance so an array still drives only light machinery.
enum { HEATER_RATED_RPM=32, HEATER_LOAD=7 };
#define HEATER_LIMIT .28f
#define HEATER_WALL_LOSS .024f
#define HEATER_CONTACT .80f
#define HEATER_ASSIST .15f
#define HEATER_MAX_ASSIST .45f
static inline int MotorRPM(float state){
    return state<MOTOR_OFFSET ? 16<<(int)state : (int)state-MOTOR_OFFSET;
}

typedef struct {
    int x,y,z;
} BlockPos;

typedef struct {
    BlockPos pos;
    int id;
    bool valid;
} MachinePlan;

typedef struct {
    BlockPos pos;
    int role,axis;
    double angle;
    float rpm,ratio,load,capacity;
    bool stalled;
    Change *edit;
    int group,links,outlet;
    bool source;
    float total,limit;
    int strikes;
    float motion, pulse;
    int discharge, intake, ports;
    bool flowing;
    float drive,torque;
    int vents,activeHeaters;
} Machine;

typedef struct {
    Machine *parts;
    int count,*queue,ox,oz,driver;
    uint32_t revision,waterRevision,seed;
    bool ready;
    float tick,thermalTick,growthTick;
    bool speedChanged;
    bool selecting;
    BlockPos first;  // absolute, survives streaming
} Machines;

MachinePlan PlanMachine(const Items *it,const Terrain *t,const Player *player,BlockPos anchor,
                        BlockPos adjacent,Vector3 hit,Vector3 look);
const Machine *MachineAt(const Machines *m,BlockPos pos);
float PressStroke(const Machine *press);
bool PressBed(const Terrain *t,BlockPos pos);
bool UsePress(const Terrain *t,BlockPos pos,Items *items,bool creative);
static inline bool Conveyor(const Machine *a){
    return a && (a->role==BELT || (a->role==SHAFT && a->edit->state>0));
}
bool StartOrJoin(Machines *m,Landscape *s,Terrain *t,const Player *p,Items *it,BlockPos pos);
bool DetachBelt(Landscape *s,Terrain *t,BlockPos pos);
bool FeedBelt(const Machine *a,Items *it,bool creative);
bool OpenChest(Change *e);
float HeaterOutput(float rpm);
void StepForestry(Machines *m,Terrain *t,Landscape *s,Player *p,Items *items,Life *life,float dt);
void StepMachines(Machines *m,Terrain *t,Player *player,Items *items,Acoustics *audio,
                  const BlockPos *crank,float dt);
enum { BOWL_DYE, BOWL_WOOL, BOWL_RESULT, BOWL_SLOTS };
bool FeedBasin(Change *bowl,const BlockFactory *f,Stack *item,bool creative);
bool UseFunnelFilter(Change *funnel,Items *it,bool creative);
bool BasinBucket(Terrain *t,BlockPos pos,Items *it);
bool TankBucket(Machines *m,const Terrain *t,BlockPos pos,Items *it,bool creative);
void FreeMachines(Machines *m);
void SolveDrives(Machines *m,const Terrain *t,int driver);
void DistributeWater(Machines *m,int group,float volume);
bool LoadMachineModels(Landscape *s);
void FreeMachineModels(Landscape *s);
void DrawShears(const Landscape *s,Vector3 pos,Quaternion q,float size,float cut);
void DrawMachineItem(const Landscape *s,int role,Vector3 center,Quaternion turn,float half);
void DrawTorchGlow(const Machines *m,Camera3D cam,Texture2D sprite);
void DrawMachines(const Machines *m,const Landscape *s,const Kiln *kilns,Camera3D cam,const MachinePlan *preview);
void DrawMachineHud(Font font,const Machines *m,const Terrain *t,const BlockPos *target,const MachinePlan *preview);
