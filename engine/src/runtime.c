#include "engine/runtime.h"
#include "raylib.h"
#include <stdlib.h>

bool EngineOpen(EngineWindow window)
{
    const char *msaa=getenv("RELAY_MSAA");
    SetConfigFlags((msaa && atoi(msaa)==4 ? FLAG_MSAA_4X_HINT : 0) | (window.hidden ? FLAG_WINDOW_HIDDEN : (FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_ALWAYS_RUN)));
    InitWindow(window.width, window.height, window.title);
    if (!IsWindowReady()) return false;
    if (!window.hidden) {
        SetWindowMinSize(window.minimumWidth, window.minimumHeight);
        if (window.captureMouse) DisableCursor();
        SetTargetFPS(window.targetFps);
    }
    return true;
}

void EngineRun(void *context, void (*update)(void *, float), void (*draw)(void *))
{
    // raylib normally waits inside EndDrawing when minimized. Poll ourselves
    // so we can mute before waiting and still handle a close or restore event.
    bool suspended = false;
    float volume = 0;
    while (!WindowShouldClose()) {
        bool inactive = !IsWindowFocused() || IsWindowMinimized();
        if (inactive != suspended) {
            if (IsAudioDeviceReady()) {
                if (inactive) volume = GetMasterVolume();
                SetMasterVolume(inactive ? 0 : volume);
            }
            suspended = inactive;
        }
        if (suspended) {
            WaitTime(.05);
            PollInputEvents();
            continue;
        }
        float dt = GetFrameTime();
        // Bound the simulation step after a breakpoint or a window move.
        if (dt > .05f) dt = .05f;
        update(context, dt);
        BeginDrawing();
        draw(context);
        EndDrawing();
    }
}

void EngineClose(void)
{
    CloseWindow();
}
