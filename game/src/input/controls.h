#pragma once

#include "raylib.h"

typedef struct {
    Vector2 movement;         // Right, forward in camera space
    Vector2 look;
    float zoom;
    bool sprint, jump, click, held;
    bool swapHands,toggleView,place,useHeld,swim,descend,debug,drop,dropAll;
    int slot;
} Controls;

Controls ReadControls(void);
