#include "input/controls.h"

Controls ReadControls(void)
{
    int slot=0;
    for(int i=0;i<7;i++) if(IsKeyPressed(KEY_ONE+i)) slot=i+1;
    return (Controls){
        .slot=slot,
        .swapHands=IsKeyPressed(KEY_E),
        .useHeld=IsMouseButtonDown(MOUSE_BUTTON_RIGHT),
        .place=IsMouseButtonPressed(MOUSE_BUTTON_RIGHT),
        .movement = {IsKeyDown(KEY_D) - IsKeyDown(KEY_A), IsKeyDown(KEY_W) - IsKeyDown(KEY_S)},
        .look = GetMouseDelta(),
        .zoom = GetMouseWheelMove(),
        .sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT),
        .click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT),
        .held = IsMouseButtonDown(MOUSE_BUTTON_LEFT),
        .debug = IsKeyPressed(KEY_F3),
        .drop = IsKeyPressed(KEY_G),
        .dropAll = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL),
        .descend = !IsKeyDown(KEY_G) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)),
        .swim = IsKeyDown(KEY_SPACE),
        .jump = IsKeyPressed(KEY_SPACE),
        .toggleView = IsKeyPressed(KEY_V)
    };
}
