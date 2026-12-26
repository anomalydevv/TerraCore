#pragma once
#include "relay/game.h"
typedef struct {
    bool open;
    char line[160],history[5][192],last[160];
    int selected;
    float ttl;
} Chat;
bool SubmitChat(RelayGame *g);
bool CompleteChat(RelayGame *g);
bool UpdateChat(RelayGame *g,float dt);
void DrawChat(const RelayGame *g);
