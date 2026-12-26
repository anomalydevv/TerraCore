#pragma once

#include "avatar/pose.h"

typedef struct {
    EngineSkinnedModel asset;
    AvatarRig rig;
    Vector3 scale;
    Vector3 heatPoints[5];
    bool *hideInFirstPerson;
} Avatar;

bool LoadAvatar(Avatar *avatar);
void DrawAvatar(Avatar *avatar, const Player *player, const ViewRig *view,const Landscape *scene);
void FreeAvatar(Avatar *avatar);
