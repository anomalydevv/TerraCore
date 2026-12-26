#pragma once

#include "engine/animation.h"

// Owns one GPU model, its shader and all imported clips. Do not copy.
typedef struct {
    Model model;
    Shader shader;
    EngineSkeleton skeleton;
    ModelAnimation *clips;
    int clipCount;
} EngineSkinnedModel;

bool EngineLoadSkinnedModel(EngineSkinnedModel *asset, const char *file,
                            const char *vertexShader, const char *fragmentShader);
void EngineUnloadSkinnedModel(EngineSkinnedModel *asset);

// Borrowed until EngineUnloadSkinnedModel.
const ModelAnimation *EngineFindClip(const EngineSkinnedModel *asset, const char *name);

// hiddenMeshes is optional. When supplied, it has one entry per mesh.
void EngineDrawSkinnedModel(const EngineSkinnedModel *asset, Matrix transform, const bool *hiddenMeshes);
