#pragma once

#include "relay/game.h"
#include "avatar/avatar.h"
#include "camera/view.h"
#include "input/controls.h"
#include "player/player.h"
#include "render/horizon.h"
#include "interaction/mining.h"
#include "workshop/steam.h"
#include "inventory/craft.h"
#include "ecology/life.h"
#include "ui/chat.h"
#include "world/weather.h"

struct RelayGame {
    Player player;
    ViewRig view;
    Avatar avatar;
    Horizon horizon;
    Terrain terrain;
    Landscape landscape;
    Mining mining;
    Machines machines;
    SteamSystem steam;
    Items items;
    Life life;
    Inventory inventory;
    Chat chat;
    Weather weather;
    float soundDelay;
    double playSeconds;
    uint64_t frames;
    bool saveBlocked,worldBlocked,persistent,debug,valley;
};

// Simulation and rendering are separate so tests can supply deterministic inputs.
bool RegenerateWorld(RelayGame *g);
void SpawnPlayer(RelayGame *game);
void RelayStep(RelayGame *game, Controls input, float dt);
void RelayDraw(RelayGame *game);
