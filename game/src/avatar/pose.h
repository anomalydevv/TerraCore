#pragma once

#include "camera/view.h"
#include "engine/skinned_model.h"

typedef struct {
    const ModelAnimation *idle, *walk, *run, *reach;
    bool head[ENGINE_MAX_BONES];
    bool arm[ENGINE_MAX_BONES];
    bool shoulder[ENGINE_MAX_BONES];
    bool hip[ENGINE_MAX_BONES];
    int headJoint,chest, thigh[2], shin[2], foot[2], upper[2], elbow[2], hand[2];
} AvatarRig;

bool BindAvatarRig(AvatarRig *rig, const EngineSkinnedModel *asset);
Quaternion GripRotation(const Player *p,const ViewRig *view);
void BuildAvatarPose(const AvatarRig *rig, int boneCount, const Player *player,
                     const ViewRig *view, Transform *localPose);
