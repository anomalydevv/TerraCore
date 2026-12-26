#pragma once
#include <stdbool.h>

typedef struct RelayGame RelayGame;

// The graphics context must remain active for the lifetime of the game.
RelayGame *RelayCreate(bool resume);
void RelayPlay(RelayGame *game);
void RelayDestroy(RelayGame *game);
