#include "engine/runtime.h"
#include "relay/game.h"
#include "raylib.h"
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
int AcquireSession(const char *title);
#endif

static const char title[] = "TerraCore";

#ifdef RELAY_ENABLE_SMOKE
#include "smoke.h"
#endif

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        puts(title);
        return 0;
    }
    bool test = argc > 1 && !strcmp(argv[1], "--test");
#ifdef _WIN32
    if (!test) {
        int result = AcquireSession(title);
        if (result <= 0) return result < 0 ? 1 : 0;
    }
#endif
#ifndef RELAY_ENABLE_SMOKE
    if (test) {
        TraceLog(LOG_WARNING, "Build with BUILD_TESTING=ON to enable --test.");
        return 1;
    }
#endif
    EngineWindow window = {
        .title = test ? "TerraCore tests" : title, .width = 960, .height = 540,
        .minimumWidth = 640, .minimumHeight = 360,
        .targetFps = 120, .hidden = test, .captureMouse = true
    };
    if (!EngineOpen(window)) return 1;
    if (!ChangeDirectory(GetApplicationDirectory())) {
        TraceLog(LOG_WARNING, "Could not open the TerraCore game directory.");
        EngineClose();
        return 1;
    }
    RelayGame *game = RelayCreate(!test);
    if (!game) {
        EngineClose();
        return 1;
    }

    int status = 0;
#ifdef RELAY_ENABLE_SMOKE
    if (test) status = RunSmokeTests(game);
#endif
    if (!test) RelayPlay(game);
    RelayDestroy(game);
    EngineClose();
    return status;
}
