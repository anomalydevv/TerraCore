#pragma once
#include "raylib.h"
#include "relay/game.h"
#include <stdint.h>

enum { STEAM_BURSTS=8 };
typedef struct { Vector3 world; float age,size; } SteamBlast;
typedef struct {
    SteamBlast blasts[STEAM_BURSTS];
    unsigned cursor;
    uint32_t revision;
    int ox,oz;
    float flash,warning;
} SteamSystem;
void StepSteam(RelayGame *game,float dt);
void DrawSteam(const RelayGame *game,Camera3D camera);
