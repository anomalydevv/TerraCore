#pragma once
#include "world/items.h"
#include "world/acoustics.h"
enum { NIGHT_BODY, NIGHT_LEFT_ARM, NIGHT_LEG, NIGHT_RIGHT_ARM, NIGHT_PARTS };
enum { NIGHT_LIMIT=18, NATURAL_HERD=21, HERD=37, HAB=SIDE/2, SHOALS=6, SCHOOL=5 };
typedef struct {
    unsigned short region[HAB*HAB],area[HAB*HAB+1];
    bool stale;
    float refresh;
} Pasture;
typedef struct {
    Vector3 pos;
    float yaw,phase,size;
    Vector3 vel; // Smoothed swimming velocity; yaw follows it, never jumps directly.
} Fish;
typedef struct {
    Fish fish[SCHOOL];
    float yaw,turn,delay;
    int count;
} Shoal;
typedef struct {
    Vector3 pos;
    float yaw,wait,stride,startle,rest,hp,hurt;
    int type;
    bool moving;
} Animal;
typedef struct {
    Vector3 pos;
    float hp,yaw,stride,windup,cooldown,stun,hurt,fade;
    int kind;
    bool summoned,tracking;
    float patrol,memory;
    Vector3 lastSeen;
} Hunter;
typedef struct {
    Hunter enemies[NIGHT_LIMIT];
    float arrival;
    Model models[2][NIGHT_PARTS];
} Night;
typedef struct {
    Night night;
    Animal animals[HERD];
    Pasture pasture;
    Shoal shoals[SHOALS];
    Model perch;
    Shader fishShader;
    Model body[4],leg[4],hind[4];
    Music ambience[4];
    Acoustics audio;
    float clock,daylight,voice,attack,sleep,notice;
    Vector3 impact;
} Life;
void ResetLife(Life *l,const Terrain *t);
bool LoadLife(Life *life,const Terrain *t,Shader shader);
void FreeLife(Life *life);
void StepLife(Life *life,const Player *p,Vector3 shift,float dt);
void ContactShadow(Vector3 pos,Matrix turn,float scale,float hop);
void DrawLife(const Life *life,const Landscape *scene,Camera3D camera);
void StepFish(Life *l,const Player *player,Vector3 shift,float dt);
void DrawFish(const Life *l,const Landscape *scene,Camera3D camera);
bool HitAnimal(Life *life,Items *it,const Player *p,Vector3 start,Vector3 dir,float limit,bool strike);

bool LoadNight(Night *night,Shader shader);
void FreeNight(Night *night);
void SawContact(Life *l,Items *it,const Terrain *t,Vector3 edge);
void StepNight(Life *life,Player *player,Vector3 shift,float dt);
void DrawNight(const Night *night,const Landscape *scene,Camera3D camera);
bool Hatch(Life *life,Player *p,int x,int y,int z,int egg);
bool OpenStrike(const Terrain *terrain,Vector3 from,Vector3 target);
bool HitCreature(Life *life,Items *items,Player *p,Vector3 start,Vector3 dir,float limit,bool strike);
