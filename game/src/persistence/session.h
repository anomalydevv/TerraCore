#pragma once
#include "game_state.h"
bool SaveWorld(const RelayGame *g,const char *path);
bool RestoreWorld(RelayGame *g,const char *path);
