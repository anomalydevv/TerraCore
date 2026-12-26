#include "camera/view.h"
#include "raymath.h"
#include <stdio.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); return 1; \
} } while (0)

static int CheckMovement(int hz)
{
    const float dt = 1.0f/hz;
    Controls forward = {.movement = {0, 1}};
    Controls diagonal = {.movement = {1, 1}};
    Player a = NewPlayer(), b = NewPlayer();
    for (int i = 0; i < hz; i++) {
        StepPlayer(&a, forward, dt);
        StepPlayer(&b, diagonal, dt);
    }
    CHECK(fabsf(a.position.z + 1.65f) < .001f);
    CHECK(fabsf(Vector3Length(b.position) - Vector3Length(a.position)) < .001f);
    CHECK(fabsf(a.stepPhase - b.stepPhase) < .001f);

    forward.sprint = true;
    for (int i = 0; i < 6*hz - 1; i++) StepPlayer(&a, forward, dt);
    CHECK(a.hunger<1 && a.hunger>.9f && a.sprint>.99f);
    Player boots=a;
    boots.armor[3]=52;
    StepPlayer(&boots,forward,dt);
    StepPlayer(&a,forward,dt);
    CHECK(boots.position.z<a.position.z && Defense(&boots)>0);
    return 0;
}

int main(void)
{
    CHECK(CheckMovement(30) == 0);
    CHECK(CheckMovement(60) == 0);
    CHECK(CheckMovement(120) == 0);

    const float dt = 1.0f/60;
    Player p = NewPlayer();
    ViewRig view = NewViewRig();
    StepView(&view, &p, (Controls){.look = {0, -2000}, .zoom = -25}, dt);
    Camera3D camera = PlayerCamera(&view, &p);
    CHECK(camera.position.y >= .099f && camera.position.y < .11f);
    StepView(&view, &p, (Controls){.look = {0, 3}}, dt);
    CHECK(PlayerCamera(&view, &p).position.y > camera.position.y);

    Controls toggle = {.toggleView = true};
    StepPlayer(&p, toggle, dt);
    view = NewViewRig();
    camera = PlayerCamera(&view, &p);
    CHECK(p.firstPerson && camera.position.y > .68f && camera.position.y < .74f);
    StepPlayer(&p, (Controls){.movement = {0, -1}}, dt);
    CHECK(p.position.z > 0 && p.stepPhase > .9f && fabsf(p.legYaw) < .001f);
    for (int i = 0; i < 60; i++) {
        Controls strafe = {.movement = {1, 0}, .sprint = true, .look = {9, 15}};
        StepPlayer(&p, strafe, dt);
        StepView(&view, &p, strafe, dt);
        CHECK(fabsf(p.heading - p.yaw) < .001f);
    }
    Camera3D down = PlayerCamera(&view, &p);
    CHECK(down.fovy > camera.fovy && down.target.y < down.position.y - .99f);
    CHECK(fabsf(p.legYaw - PI/2) < .01f);
    StepPlayer(&p, toggle, dt);
    StepView(&view, &p, toggle, dt);
    CHECK(!p.firstPerson && PlayerCamera(&view, &p).position.y > 0);
    return 0;
}
