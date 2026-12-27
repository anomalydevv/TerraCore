#pragma once

#include "raylib.h"

typedef struct {
    Shader shader;
    int forward, right, up, size;
} Horizon;

bool LoadHorizon(Horizon *horizon);
void DrawHorizon(const Horizon *horizon, Camera3D camera);
void FreeHorizon(Horizon *horizon);
