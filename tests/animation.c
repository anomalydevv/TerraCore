#include "engine/skinned_model.h"
#include "raymath.h"
#include <stdio.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 1; \
} } while (0)

static Transform Pose(float x, float y)
{
    return (Transform){.translation = {x, y, 0}, .rotation = {0, 0, 0, 1}, .scale = {1, 1, 1}};
}

// A synthetic two-link rig exercises the engine without a window or game assets.
int main(void)
{
    BoneInfo bones[] = {{.name = "Pivot", .parent = -1}, {.name = "Tip", .parent = 0}};
    Transform rest[] = {Pose(1, 0), Pose(3, 0)};
    Transform start[] = {Pose(1, 0), Pose(3, 0)};
    Transform finish[] = {Pose(5, 0), Pose(5, 2)};
    finish[0].rotation = finish[1].rotation = QuaternionFromAxisAngle((Vector3){0, 0, 1}, PI/2);
    Transform *frames[] = {start, finish};
    ModelAnimation clip = {
        .name = "Swing", .bones = bones, .boneCount = 2, .framePoses = frames, .frameCount = 2
    };
    Matrix skin[2];
    Mesh mesh = {.boneMatrices = skin, .boneCount = 2};
    Model model = {.bones = bones, .boneCount = 2, .bindPose = rest, .meshes = &mesh, .meshCount = 1};
    EngineSkinnedModel asset = {.model = model, .clips = &clip, .clipCount = 1};

    CHECK(EngineFindClip(&asset, "Swing") == &clip);
    CHECK(EngineFindClip(&asset, "Missing") == NULL);
    bones[0].parent = 1;
    CHECK(!EnginePrepareSkeleton(&asset.skeleton, model, &clip, 1));
    bones[0].parent = -1;
    ModelAnimation invalid[] = {clip, {.frameCount = 0}};
    CHECK(!EnginePrepareSkeleton(&asset.skeleton, model, invalid, 2));
    CHECK(start[1].translation.x == 3);
    CHECK(EnginePrepareSkeleton(&asset.skeleton, model, &clip, 1));

    CHECK(Vector3Distance(finish[1].translation, (Vector3){2, 0, 0}) < .0001f);
    CHECK(FloatEquals(EngineSample(&clip, 0, -.25f).translation.x, 3));
    CHECK(FloatEquals(EngineSample(&clip, 0, 1).translation.x, 1));
    EngineApplyPose(&asset.skeleton, model, finish);
    Vector3 tip = Vector3Transform(rest[1].translation, skin[1]);
    CHECK(Vector3Distance(tip, (Vector3){5, 2, 0}) < .0001f);

    Transform halfway[] = {EngineBlend(start[0], finish[0], .5f), EngineSample(&clip, 1, .25f)};
    EngineApplyPose(&asset.skeleton, model, halfway);
    tip = Vector3Transform(rest[1].translation, skin[1]);
    CHECK(fabsf(Vector3Distance(tip, halfway[0].translation) - 2) < .0001f);
    return 0;
}
