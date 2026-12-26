#include "engine/runtime.h"
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>

// Simulate window events without taking focus, opening a window or playing sound.
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"focus.c line %d: %s\n",__LINE__,#c); exit(1); } } while(0)
static int tick,steps,draws,writes;
static float volume;
static bool device;
static unsigned config;

void SetConfigFlags(unsigned flags) { config=flags; }
void InitWindow(int w,int h,const char *title) { (void)w; (void)h; (void)title; }
bool IsWindowReady(void) { return true; }
void SetWindowMinSize(int w,int h) { (void)w; (void)h; }
void DisableCursor(void) {}
void SetTargetFPS(int fps) { (void)fps; }
void CloseWindow(void) {}
bool WindowShouldClose(void) { return tick>=7; }
bool IsWindowFocused(void) { return tick!=1 && tick!=2 && tick!=6; }
bool IsWindowMinimized(void) { return tick==4; }
bool IsAudioDeviceReady(void) { return device; }
float GetMasterVolume(void) { CHECK(device); return volume; }
void SetMasterVolume(float value) { CHECK(device); writes++; volume=value; }
void WaitTime(double dt) { CHECK(dt>0 && (!device || volume==0)); }
void PollInputEvents(void) { CHECK(!IsWindowFocused() || IsWindowMinimized()); tick++; }
float GetFrameTime(void) { return .01f; }
void BeginDrawing(void) {}
void EndDrawing(void) { tick++; }

static void Step(void *ctx,float dt)
{
    (void)ctx; (void)dt;
    CHECK(IsWindowFocused() && !IsWindowMinimized());
    CHECK(volume==.37f);
    steps++;
}
static void Draw(void *ctx) { (void)ctx; draws++; }
int main(void)
{
    CHECK(EngineOpen((EngineWindow){.title="focus",.targetFps=60}));
    CHECK(config & FLAG_WINDOW_ALWAYS_RUN);
    for(int i=0;i<2;i++){
        device=i!=0;
        volume=.37f;
        steps=draws=writes=tick=0;
        EngineRun(NULL,Step,Draw);
        CHECK(steps==3 && draws==3 && tick==7);
        CHECK(writes==(device?5:0));
    }
    EngineClose();
    return 0;
}
