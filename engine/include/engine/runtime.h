#pragma once

#include <stdbool.h>

typedef struct {
    const char *title;
    int width, height;
    int minimumWidth, minimumHeight;
    int targetFps;
    bool hidden;
    bool captureMouse;
} EngineWindow;

bool EngineOpen(EngineWindow window);
void EngineRun(void *context, void (*update)(void *, float), void (*draw)(void *));
void EngineClose(void);
