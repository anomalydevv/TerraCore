#include "engine/animation.h"
#include "raymath.h"

static Matrix PoseMatrix(Transform pose)
{
    Matrix m = MatrixMultiply(MatrixScale(pose.scale.x, pose.scale.y, pose.scale.z),
                              QuaternionToMatrix(pose.rotation));
    m.m12 = pose.translation.x;
    m.m13 = pose.translation.y;
    m.m14 = pose.translation.z;
    return m;
}

static Transform RelativeTo(Transform child, Transform parent)
{
    Quaternion inverse = QuaternionInvert(parent.rotation);
    Vector3 offset = Vector3RotateByQuaternion(Vector3Subtract(child.translation, parent.translation), inverse);
    return (Transform){
        Vector3Divide(offset, parent.scale),
        QuaternionMultiply(inverse, child.rotation),
        Vector3Divide(child.scale, parent.scale)
    };
}

bool EnginePrepareSkeleton(EngineSkeleton *skeleton, Model model, ModelAnimation *clips, int count)
{
    if (!model.bones || !model.bindPose || model.boneCount < 1 || model.boneCount > ENGINE_MAX_BONES ||
        !clips || count < 1) return false;
    for (int b = 0; b < model.boneCount; b++) {
        int parent = model.bones[b].parent;
        if (parent < -1 || parent >= b) return false;
        skeleton->inverseBind[b] = MatrixInvert(PoseMatrix(model.bindPose[b]));
    }
    // Validate the whole set before mutating any borrowed clip.
    for (int i = 0; i < count; i++) {
        const ModelAnimation *clip = &clips[i];
        if (!clip->bones || !clip->framePoses || clip->frameCount < 1 ||
            !IsModelAnimationValid(model, *clip)) return false;
        for (int f = 0; f < clip->frameCount; f++) {
            if (!clip->framePoses[f]) return false;
        }
    }
    for (int i = 0; i < count; i++) {
        for (int f = 0; f < clips[i].frameCount; f++) {
            Transform *pose = clips[i].framePoses[f];
            // Resolve children while their parents are still in model space.
            for (int b = model.boneCount - 1; b >= 0; b--) {
                int parent = model.bones[b].parent;
                if (parent >= 0) pose[b] = RelativeTo(pose[b], pose[parent]);
            }
        }
    }
    return true;
}

Transform EngineBlend(Transform a, Transform b, float weight)
{
    return (Transform){
        Vector3Lerp(a.translation, b.translation, weight),
        QuaternionSlerp(a.rotation, b.rotation, weight),
        Vector3Lerp(a.scale, b.scale, weight)
    };
}

Transform EngineSample(const ModelAnimation *clip, int bone, float phase)
{
    float frame = Wrap(phase, 0, 1)*clip->frameCount;
    int base = (int)frame % clip->frameCount;
    int next = (base + 1) % clip->frameCount;
    return EngineBlend(clip->framePoses[base][bone], clip->framePoses[next][bone], frame - floorf(frame));
}

void EngineApplyPose(const EngineSkeleton *skeleton, Model model, const Transform *localPose)
{
    Matrix global[ENGINE_MAX_BONES];
    for (int b = 0; b < model.boneCount; b++) {
        int parent = model.bones[b].parent;
        global[b] = PoseMatrix(localPose[b]);
        if (parent >= 0) global[b] = MatrixMultiply(global[b], global[parent]);
        Matrix skin = MatrixMultiply(skeleton->inverseBind[b], global[b]);
        for (int m = 0; m < model.meshCount; m++) model.meshes[m].boneMatrices[b] = skin;
    }
}
