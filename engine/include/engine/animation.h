#pragma once

#include "raylib.h"

// The skinning shader must provide at least this many matrix slots.
#define ENGINE_MAX_BONES 48

typedef struct {
    Matrix inverseBind[ENGINE_MAX_BONES];
} EngineSkeleton;

// Call once on freshly loaded clips. Converts absolute poses to parent space
// in place. The model and animations remain owned by the caller.
bool EnginePrepareSkeleton(EngineSkeleton *skeleton, Model model, ModelAnimation *clips, int count);
Transform EngineBlend(Transform a, Transform b, float weight);
Transform EngineSample(const ModelAnimation *clip, int bone, float phase);
void EngineApplyPose(const EngineSkeleton *skeleton, Model model, const Transform *localPose);
