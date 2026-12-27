#pragma once
#include "player/player.h"

enum { SLOTS=7, STORAGE=23, CAPACITY=SLOTS+STORAGE, STACK=128, DROP_LIMIT=512 };
typedef struct {
    Stack stack;
    Vector3 pos,velocity;
    float age,pickupDelay,processing;
    bool sleeping,onBelt,onDepot;
} Drop;
typedef struct { Vector3 offset; int id; } TreePart;
typedef struct {
    Vector3 pivot,axis;
    float speed,angle,length,down,settle;
    bool harvested;
    int count;
    TreePart part[640];
} FallingTree;
typedef struct Kiln {
    int x,y,z;
    Stack fuel,input,output;
    float progress;
    int heat;
    struct Kiln *next;
} Kiln;
typedef struct {
    Kiln *kilns,*active;
    Change *chest;
    FallingTree trees[4];
    Stack slots[CAPACITY],offhand,lifted;
    int equipped[4];
    int selected,used;
    bool picked,builder,editingFilter;
    Drop drops[DROP_LIMIT];
} Items;

bool OilBucket(Items *it,Terrain *t,Landscape *s,int x,int y,int z,bool creative);
bool LavaBucket(Items *it,Terrain *t,Landscape *s,int x,int y,int z,bool creative);
bool UseBucketMode(Items *items,Terrain *t,int x,int y,int z,bool creative);
bool UseBucket(Items *items,Terrain *t,int x,int y,int z);
void DrawHandcraft(const Landscape *s,int role,Vector3 center,Quaternion rotation,float half);
void FellTree(Items *it,Terrain *t,Landscape *s,int x,int y,int z,Vector3 player);
void StepTrees(Items *it,const Terrain *t,float dt);
void DrawFragment(const Landscape *s,const BlockDef *b,Vector3 pos,float width,int seed,float life);
void DrawItemBlock(const Landscape *s,const BlockDef *b,Vector3 center,Quaternion rotation,float half,int batch);
bool SameStack(Stack a,Stack b);
int StoreStack(Stack *slots,Stack item);
int FillSlots(Stack *slots,int id,int count);
int Collect(Items *items,int id,int count);
bool ThrowSelected(Items *it,Player *p,Camera3D cam,bool all);
bool SpawnDrop(Items *items,int id,Vector3 pos);
void StepDrops(Items *items,const Player *p,float dt);
void DrawDrops(const Items *items,const Terrain *t,const Landscape *s,Vector3 eye);
bool CanPlace(const Items *it,const Terrain *t,const Player *p,int x,int y,int z);
typedef struct { int dx,dz,first,second; } Footprint;
Footprint FurnitureFootprint(int role,float yaw);
void FurnitureOutline(Vector3 center,Footprint plan);
bool PlaceOriented(Items *it,Landscape *s,Terrain *t,const Player *p,int x,int y,int z,int id);
bool Place(Items *items,Landscape *s,Terrain *t,const Player *p,int x,int y,int z);
