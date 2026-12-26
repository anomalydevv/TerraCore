#pragma once

#include "player/player.h"

typedef struct {
    float pitch;
    float distance;
    float roll;
    Vector2 inertia;
} ViewRig;

ViewRig NewViewRig(void);
void StepView(ViewRig *rig, const Player *player, Controls input, float dt);
Camera3D PlayerCamera(const ViewRig *rig, const Player *player);
