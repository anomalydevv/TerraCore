#pragma once

#include "input/controls.h"
#include "world/voxel.h"

#define BODY_HEIGHT (1.8f*BLOCK)
#define BODY_RADIUS (.40f*BLOCK)
#define AIM_OFFSET .21f
#define PUNCH_TIME .42f
typedef struct {
    Vector3 position;
    const Terrain *terrain;
    float verticalSpeed;
    Vector2 knockback;
    float climb, punch, guard;
    bool leftLead;
    int carried,armor[4],leftItem,lifted,previousGrip;
    float toss,snipping,precision;
    bool grounded,flying,creative;
    float flightTap;
    float swimWeight,stroke,crawl;
    float yaw, heading;
    float health,hunger;
    float burning,heat,hurtTime,blockTime,parryLock;
    bool blocking;
    int chain;
    float chainTime,hitTime,parryTime;
    bool firstPerson;
    float stepPhase, idlePhase;
    float movement, sprint;   // Continuous pose weights
    float legYaw;
    float lean,leanSpeed,compression,rebound,edgeBias,attention;
} Player;

Vector3 VisualFeet(const Player *p);
float Defense(const Player *p);
Player NewPlayer(void);
void SetFlight(Player *p,bool flying);
void StepHeat(Player *p,float dt);
void StepPlayer(Player *player, Controls input, float dt);
