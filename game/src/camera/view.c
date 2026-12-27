#include "camera/view.h"
#include "raymath.h"

static const float focusHeight = .492f, orbitBias = .215f;

ViewRig NewViewRig(void)
{
    return (ViewRig){.distance = 1.71f};
}

void StepView(ViewRig *rig, const Player *p, Controls input, float dt)
{
    rig->pitch -= input.look.y*.00185f;
    if (p->firstPerson) {
        rig->pitch = Clamp(rig->pitch, -1.51f, 1.46f);
    } else {
        rig->distance = Clamp(rig->distance - .22f*input.zoom, 1.40f, 4.8f);
        float groundLimit = asinf((focusHeight - .1f)/rig->distance);
        rig->pitch = Clamp(rig->pitch, -1.41f + orbitBias, groundLimit + orbitBias);
    }
    float decay = expf(-10*dt);
    rig->inertia.x = Clamp(rig->inertia.x*decay + input.look.x*.0014f, -.155f, .155f);
    rig->inertia.y = Clamp(rig->inertia.y*decay + input.look.y*.0014f, -.12f, .12f);
    rig->roll = Lerp(rig->roll, -.014f*input.movement.x - .065f*rig->inertia.x, 1 - decay);
}

static Camera3D EyeCamera(const ViewRig *rig, const Player *p, Vector3 front, Vector3 look)
{
    const float phase = 2*PI*p->stepPhase;
    const float breath = 2*PI*p->idlePhase;
    float strength = (1-p->swimWeight)*p->movement*(.006f + p->sprint*.007f);
    Vector3 right = {-front.z, 0, front.x};
    // Move the eye forward with the neck when inspecting the ground.
    float lean = Clamp(-rig->pitch/1.5f, 0, 1);
    lean = lean*lean*(3 - 2*lean);
    Vector3 eye = Vector3Add(VisualFeet(p), Vector3Scale(front, .057f + .223f*lean));
    eye = Vector3Add(eye, Vector3Scale(right, strength*cosf(phase)));
    float gait = strength*cosf(2*phase)*(1 - 2*p->sprint);
    eye.y += .707f + gait + .0028f*cosf(breath)*(1 - p->movement) - .021f*p->movement;
    eye.y+=p->swimWeight*.012f*sinf(4*PI*p->stroke);
    float bank = p->swimWeight*.029f*sinf(2*PI*p->stroke)+rig->roll + .44f*strength*sinf(phase);
    Vector3 up = Vector3RotateByAxisAngle(Vector3CrossProduct(right, look), look, bank);
    return (Camera3D){eye, Vector3Add(eye, look), up, 79 + 5*p->sprint, CAMERA_PERSPECTIVE};
}

Camera3D PlayerCamera(const ViewRig *rig, const Player *p)
{
    Vector3 front = {sinf(p->yaw), 0, -cosf(p->yaw)};
    float pitch = rig->pitch - (p->firstPerson ? 0 : orbitBias);
    Vector3 look = Vector3Scale(front, cosf(pitch));
    look.y = sinf(pitch);
    if (p->firstPerson) return EyeCamera(rig, p, front, look);

    Vector3 target = Vector3Add(VisualFeet(p), (Vector3){0, focusHeight, 0});
    Vector3 eye = Vector3Subtract(target, Vector3Scale(look, rig->distance));
    return (Camera3D){eye, target, {0, 1, 0}, 56 + 3*p->sprint, CAMERA_PERSPECTIVE};
}
