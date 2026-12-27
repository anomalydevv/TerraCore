#include "render/horizon.h"
#include "raymath.h"
#include <stddef.h>

bool LoadHorizon(Horizon *s)
{
    *s = (Horizon){0};
    s->shader = LoadShader(NULL, "assets/shaders/horizon.fs");
    s->forward = GetShaderLocation(s->shader, "forwardRay");
    s->right = GetShaderLocation(s->shader, "rightRay");
    s->up = GetShaderLocation(s->shader, "upRay");
    s->size = GetShaderLocation(s->shader, "resolution");
    if (s->forward < 0 || s->right < 0 || s->up < 0 || s->size < 0) {
        FreeHorizon(s);
        return false;
    }
    return true;
}

void FreeHorizon(Horizon *s)
{
    if (s->shader.id) UnloadShader(s->shader);
    *s = (Horizon){0};
}

void DrawHorizon(const Horizon *s, Camera3D camera)
{
    Vector2 size = {(float)GetRenderWidth(), (float)GetRenderHeight()};
    float scale = tanf(camera.fovy*DEG2RAD*.5f);
    Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    Vector3 up = Vector3Scale(Vector3CrossProduct(right, forward), scale);
    right = Vector3Scale(right, scale*size.x/size.y);

    SetShaderValue(s->shader, s->size, &size, SHADER_UNIFORM_VEC2);
    SetShaderValue(s->shader, s->forward, &forward, SHADER_UNIFORM_VEC3);
    SetShaderValue(s->shader, s->right, &right, SHADER_UNIFORM_VEC3);
    SetShaderValue(s->shader, s->up, &up, SHADER_UNIFORM_VEC3);
    BeginShaderMode(s->shader);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
    EndShaderMode();
}
