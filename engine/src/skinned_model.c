#include "engine/skinned_model.h"
#include <string.h>

static bool ValidMeshes(Model model)
{
    if (!IsModelValid(model) || model.boneCount < 1) return false;
    for (int m = 0; m < model.meshCount; m++) {
        Mesh mesh = model.meshes[m];
        if (!mesh.normals || !mesh.boneWeights || !mesh.boneIds || !mesh.boneMatrices ||
            mesh.boneCount != model.boneCount) return false;
        for (int i = 0; i < mesh.vertexCount*4; i++) {
            if (mesh.boneIds[i] >= mesh.boneCount) return false;
        }
    }
    return true;
}

bool EngineLoadSkinnedModel(EngineSkinnedModel *asset, const char *file,
                            const char *vertexShader, const char *fragmentShader)
{
    *asset = (EngineSkinnedModel){0};
    if (!FileExists(file) || !FileExists(vertexShader) || !FileExists(fragmentShader)) return false;
    asset->model = LoadModel(file);
    if (!ValidMeshes(asset->model)) goto fail;
    asset->clips = LoadModelAnimations(file, &asset->clipCount);
    if (!EnginePrepareSkeleton(&asset->skeleton, asset->model, asset->clips, asset->clipCount)) goto fail;
    asset->shader = LoadShader(vertexShader, fragmentShader);
    if (!IsShaderValid(asset->shader) || asset->shader.locs[SHADER_LOC_BONE_MATRICES] < 0 ||
        asset->shader.locs[SHADER_LOC_VERTEX_BONEIDS] < 0 ||
        asset->shader.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] < 0) goto fail;
    for (int i = 0; i < asset->model.materialCount; i++) asset->model.materials[i].shader = asset->shader;
    return true;

fail:
    EngineUnloadSkinnedModel(asset);
    return false;
}

const ModelAnimation *EngineFindClip(const EngineSkinnedModel *asset, const char *name)
{
    for (int i = 0; i < asset->clipCount; i++) {
        if (!strcmp(asset->clips[i].name, name)) return &asset->clips[i];
    }
    return NULL;
}

void EngineDrawSkinnedModel(const EngineSkinnedModel *asset, Matrix transform, const bool *hiddenMeshes)
{
    const Model *model = &asset->model;
    for (int i = 0; i < model->meshCount; i++) {
        if (hiddenMeshes && hiddenMeshes[i]) continue;
        Material material = model->materials[model->meshMaterial[i]];
        DrawMesh(model->meshes[i], material, transform);
    }
}

void EngineUnloadSkinnedModel(EngineSkinnedModel *asset)
{
    if (asset->shader.id) UnloadShader(asset->shader);
    if (asset->clips) UnloadModelAnimations(asset->clips, asset->clipCount);
    if (asset->model.meshes || asset->model.materials) UnloadModel(asset->model);
    *asset = (EngineSkinnedModel){0};
}
