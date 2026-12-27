#pragma once
#include "world/voxel.h"
#include "relay/game.h"

enum { FIRE_LIMIT=64 };
typedef enum { COLD, FLAME, FUSE, BLAST } FireStage;
typedef struct { int x,y,z; FireStage stage; float age; int depth,base; bool spread; Vector3 normal; } Fire;
typedef struct {
    Fire slots[FIRE_LIMIT];
    struct { Vector3 pos,velocity; float life; int ox,oz; } rounds[8];
    float reload;
    Texture2D sprite,noise;
    Shader flame;
    float flash,shake;
} FireSystem;

Texture2D FlameNoise(void);
bool IgniteFace(FireSystem *s,const Terrain *t,int x,int y,int z,Vector3 normal);
bool Ignite(FireSystem *s,const Terrain *t,int x,int y,int z);
bool IsBurning(const FireSystem *s,const Terrain *t,int x,int y,int z);
void DrawBurning(const RelayGame *g,Camera3D camera);
void StepFire(RelayGame *g,float dt);
void DrawFire(const FireSystem *s,const Terrain *t,Camera3D camera);
void LightFire(const FireSystem *s,Landscape *scene,Vector3 eye,Vector3 hand,bool held);
