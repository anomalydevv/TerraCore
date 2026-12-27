#pragma once
#include "relay/game.h"
#include "raylib.h"

typedef struct { Vector3 p; int role; unsigned seed; } Habitat;
typedef struct {
    Music rain;
    float clock,intensity,duration,scan,oilTick;
    int level,manual,cx,cz,ox,oz,count;
    bool jungle;
    unsigned char roof[65][65];
    Habitat nearby[1100];
} Weather;
void StepWeather(RelayGame *g,float dt);
void DrawHabitat(const RelayGame *g,Camera3D cam);
void DrawRain(const RelayGame *g,Camera3D cam);
