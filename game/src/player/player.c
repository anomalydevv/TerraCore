#include "player/player.h"
#include "raymath.h"
#include "inventory/craft.h"

static const float walkSpeed = 1.42f, runSpeed = 3.65f;
// Distance per two steps in the authored walk and run loops, in metres.
static const float walkStride = .88f, runStride = 1.80f;

Player NewPlayer(void)
{
    return (Player){.health=1,.hunger=1};
}

float Defense(const Player *p)
{
    float armor=0;
    const float weights[]={.2f,.4f,.25f,.15f};
    for(int i=0;i<4;i++) if(p->armor[i]) armor+=weights[i]*(.2f+.2f*Grade(p->armor[i]));
    return fminf(armor,1);
}

static float WrapAngle(float angle)
{
    return atan2f(sinf(angle), cosf(angle));
}

static bool Blocked(const Player *p, Vector3 pos)
{
    return Occupied(p->terrain,pos,BODY_RADIUS,BODY_HEIGHT);
}

Vector3 VisualFeet(const Player *p)
{
    Vector3 feet=p->position;
    float t=Clamp((p->climb-.10f)/.78f,0,1);
    feet.y-=BLOCK*t*t*(3-2*t);
    return feet;
}

static void MoveAxis(Player *p, float dx, float dz, bool surface)
{
    Vector3 next=p->position;
    next.x+=dx;
    next.z+=dz;
    if(Blocked(p,next)){
        // Guide a near-centred approach into narrow doorways before stepping up.
        Vector3 aligned=next;
        float *axis=dx ? &aligned.z : &aligned.x;
        float centre=(floorf(*axis/BLOCK)+.5f)*BLOCK;
        if(fabsf(*axis-centre)<.13f){
            *axis=centre;
            if(!Blocked(p,aligned)){ p->position=aligned; return; }
        }
        if((!p->grounded && p->swimWeight<.5f) || p->climb>0 || p->flying) return;
        Vector3 raised=p->position;
        raised.y+=BLOCK;
        next.y+=BLOCK;
        if(Blocked(p,raised)) return;
        if(Blocked(p,next)){
            // Water stops just below the voxel edge. Pull up onto a low bank.
            if(!surface) return;
            float bank=ceilf(next.y/BLOCK)*BLOCK;
            raised.y=next.y=bank;
            if(Blocked(p,raised) || Blocked(p,next)) return;
            p->verticalSpeed=0;
        }
        p->climb=1;
        p->leftLead=!p->leftLead;
    }
    p->position=next;
}

static bool InWater(const Player *p,float height)
{
    Vector3 point=p->position;
    point.y+=height;
    return p->terrain && !p->flying && Submerged(p->terrain,point);
}

static void Simulate(Player *p,float dx,float dz,Controls input,float dt)
{
    if(!p->terrain){
        p->position.x+=dx;
        p->position.z+=dz;
        return;
    }
    if(input.jump && p->grounded && !p->climb && !p->flying && !InWater(p,.38f)){
        p->verticalSpeed=4.35f;
        p->grounded=false;
    }
    int steps=1+(int)(dt*120);
    float h=dt/steps;
    for(int i=0;i<steps;i++){
        p->climb=fmaxf(0,p->climb-h/.31f);
        float rate=p->climb>.7f ? .12f : p->climb>0 ? .64f-.35f*p->sprint : 1;
        bool deep=InWater(p,.38f);
        if(deep) rate*=.70f;
        bool surface=deep && input.swim && !InWater(p,.64f);
        if(p->knockback.x || p->knockback.y){
            MoveAxis(p,p->knockback.x*h,0,false);
            MoveAxis(p,0,p->knockback.y*h,false);
            p->knockback=Vector2Scale(p->knockback,expf(-5*h));
            if(Vector2LengthSqr(p->knockback)<.0001f) p->knockback=Vector2Zero();
        }
        if(dx) MoveAxis(p,rate*dx/steps,0,surface);
        if(dz) MoveAxis(p,0,rate*dz/steps,surface);
        if(p->flying){
            p->verticalSpeed=(input.swim-input.descend)*(input.sprint?5.4f:1.85f);
        }else if(deep){
            float speed=input.sprint?3.5f:2.15f;
            float target=input.descend?-speed:input.swim?speed:-.48f;
            // Ease out at the surface instead of repeatedly launching out of the water.
            if(target>0 && !InWater(p,.63f)){
                target=InWater(p,.45f)?.36f:0;
                p->verticalSpeed=fminf(p->verticalSpeed,.85f);
            }
            p->verticalSpeed=Lerp(fmaxf(p->verticalSpeed,-4.f),target,1-expf(-12*h));
        }else p->verticalSpeed=fmaxf(-22,p->verticalSpeed-12*h);
        Vector3 next=p->position;
        next.y+=p->verticalSpeed*h;
        if(p->flying) next.y=fminf(next.y,HEIGHT*BLOCK+8);
        p->grounded=false;
        if(Blocked(p,next)){
            if(!p->creative && !p->flying && p->verticalSpeed<-8)
                p->health=fmaxf(0,p->health-(-p->verticalSpeed-8)*.065f*(1-.8f*Defense(p)));
            p->grounded=p->verticalSpeed<0;
            next.y=p->grounded ? ceilf(next.y/BLOCK)*BLOCK :
                floorf((next.y+BODY_HEIGHT)/BLOCK)*BLOCK-BODY_HEIGHT;
            if(p->grounded){
                Vector3 slab=next;
                slab.y-=(1-DEPOT_HEIGHT)*BLOCK;
                if(!Blocked(p,slab)) next=slab;
            }
            p->verticalSpeed=0;
        }
        p->position=next;
    }
}

void SetFlight(Player *p,bool flying)
{
    p->flying=flying;
    p->flightTap=p->verticalSpeed=p->climb=0;
    p->grounded=false;
}

// One damage interval for the whole body, regardless of how many cells
// overlap the feet. A shallow stream has a lower surface than a full pool.
void StepHeat(Player *p,float dt)
{
    if(p->creative || p->flying){p->burning=p->heat=0;return;}
    float depth=0;
    bool wet=false;
    Vector3 feet=p->position;
    for(int a=-1;a<=1;a++) for(int b=-1;b<=1;b++){
        Vector3 q={feet.x+a*BODY_RADIUS*.96f,feet.y+.025f,feet.z+b*BODY_RADIUS*.96f};
        wet|=Submerged(p->terrain,q);
        for(int y=floorf(feet.y/BLOCK);y<=(feet.y+BODY_HEIGHT)/BLOCK;y++){
            int level=LavaAt(p->terrain,floorf(q.x/BLOCK),y,floorf(q.z/BLOCK));
            if(level) depth=fmaxf(depth,(y+fminf(level,8)*.115f)*BLOCK-feet.y);
        }
    }
    if(depth>0){
        p->burning=2.65f;
        p->health=fmaxf(0,p->health-dt*(.12f+.12f*Clamp(depth/BODY_HEIGHT,0,1)));
        p->heat=Lerp(p->heat,1,1-expf(-14*dt));
    }else{
        p->heat=wet?0:p->heat*expf(-4*dt);
        p->burning=wet?0:fmaxf(0,p->burning-dt);
        p->health=fmaxf(0,p->health-dt*.042f*Clamp(p->burning,0,1));
    }
}

void StepPlayer(Player *p, Controls input, float dt)
{
    p->flightTap=fmaxf(0,p->flightTap-dt);
    if(p->creative && input.jump){
        if(p->flightTap>0) SetFlight(p,!p->flying);
        else p->flightTap=.30f;
    }
    if (input.toggleView) p->firstPerson = !p->firstPerson;
    p->yaw = WrapAngle(p->yaw + input.look.x*.00185f);

    p->hurtTime=fmaxf(0,p->hurtTime-dt);
    p->hitTime=fmaxf(0,p->hitTime-dt);
    p->precision=fmaxf(0,p->precision-dt);
    p->chainTime=fmaxf(0,p->chainTime-dt);
    if(!p->chainTime) p->chain=0;
    p->parryTime=fmaxf(0,p->parryTime-dt);
    p->parryLock=fmaxf(0,p->parryLock-dt);
    bool sword=ToolKind(p->carried)==3;
    bool block=sword && input.useHeld && p->punch<.08f && !input.held && !input.click;
    if(block && !p->blocking && p->parryLock<=0){ p->blockTime=.2f; p->parryLock=.66f; }
    else p->blockTime=block?fmaxf(0,p->blockTime-dt):0;
    p->blocking=block;
    bool moving = Vector2LengthSqr(input.movement) > .0001f;
    bool running = moving && input.sprint && (p->creative || p->flying || p->hunger>.03f);
    if(!p->creative){
        p->hunger=fmaxf(0,p->hunger-dt*(running?.0026f:moving?.0014f:.0007f));
        if(!p->hunger) p->health=fmaxf(0,p->health-dt*.015f);
        if(p->hunger>=.96f && p->health>0 && !p->hurtTime && !p->burning) p->health=fminf(1,p->health+dt*.014f);
    }

    float turn = 1 - expf(-18*dt);
    float relative = moving ? atan2f(input.movement.x, input.movement.y) : 0;
    float direction = p->yaw + relative;
    if(p->punch>0) p->punch-=dt;
    if(input.click && (!sword || p->punch<=.035f)) p->punch=PUNCH_TIME;
    else if(input.held && p->punch<=0) p->punch+=PUNCH_TIME;
    p->punch=fmaxf(0,p->punch);
    p->guard=Clamp(p->guard+(input.held || p->punch>.12f ? 12 : -8)*dt,0,1);
    if (p->firstPerson || p->punch>0) p->heading = p->yaw;
    else if (moving) p->heading = WrapAngle(p->heading + WrapAngle(direction - p->heading)*turn);

    // Keep the torso facing the view. Reverse the gait instead of turning
    // the knees through 180 degrees when backing up.
    bool reverse = p->firstPerson && input.movement.y < 0;
    float legYaw = p->firstPerson ? WrapAngle(relative + (reverse ? PI : 0)) : 0;
    p->legYaw = Lerp(p->legYaw, legYaw, turn);
    p->movement = Lerp(p->movement, moving ? 1 : 0, turn);
    p->sprint = Lerp(p->sprint, running ? 1 : 0, 1 - expf(-13*dt));
    p->idlePhase = Wrap(p->idlePhase + dt/3.2f, 0, 1);
    Vector3 prev=p->position;
    float distance=moving ? Lerp(walkSpeed,runSpeed*(p->armor[3]?1.03f+.025f*Grade(p->armor[3]):1),p->sprint)*dt : 0;
    if(moving && InWater(p,.30f)) distance=Lerp(1.65f,4.5f,p->sprint)*dt;
    if(p->flying && moving) distance=Lerp(2.05f,6.25f,p->sprint)*dt;
    else distance*=(block?.56f:1)*(1-.63f*p->heat);
    float impact=p->verticalSpeed;
    bool airborne=!p->grounded && !p->flying;
    Simulate(p,sinf(direction)*distance,-cosf(direction)*distance,input,dt);
    if(airborne && p->grounded && impact<-1.5f)
        p->rebound=Clamp(-impact*.54f,0,5);
    float target=p->grounded?Clamp(input.look.x*.00185f/fmaxf(dt,.004f)*.035f,-.22f,.22f)*p->movement:0;
    float support=0,focus=0;
    if(p->terrain && p->grounded && !p->climb && !p->flying){
        float cs=cosf(p->heading),sn=sinf(p->heading);
        for(int side=-1;side<=1;side+=2){
            Vector3 foot=p->position;
            foot.y-=.04f;
            foot.x+=side*cs*.145f;
            foot.z+=side*sn*.145f;
            if(Occupied(p->terrain,foot,.024f,.035f)) support+=side;
        }
        if(!moving && !p->punch && !p->firstPerson){
            // Resting gaze follows nearby light sources within the forward arc.
            float best=0;
            for(int step=1;step<=6;step++) for(int side=-2;side<=2;side++){
                int x=floorf(p->position.x/BLOCK+sn*step+cs*side);
                int z=floorf(p->position.z/BLOCK-cs*step+sn*side);
                for(int y=0;y<3;y++){
                    int id=BlockAt(p->terrain,x,floorf(p->position.y/BLOCK)+y,z);
                    float score=p->terrain->blocks.byId[id].emission/(float)(1+step*step+side*side);
                    if(score>best){best=score;focus=Clamp(atan2f(side,step),-.46f,.46f);}
                }
            }
        }
    }
    p->edgeBias=Lerp(p->edgeBias,support,1-expf(-8*dt));
    p->attention=Lerp(p->attention,focus,1-expf(-4*dt));
    target-=.09f*p->edgeBias;
    // Damped secondary motion, substepped independently of render rate.
    int steps=1+(int)(dt*120);
    for(int j=0;j<steps;j++){
        float h=dt/steps;
        p->leanSpeed+=((target-p->lean)*115-16*p->leanSpeed)*h;
        p->lean+=p->leanSpeed*h;
        p->rebound+=(-140*p->compression-17*p->rebound)*h;
        p->compression+=p->rebound*h;
    }
    p->swimWeight=Lerp(p->swimWeight,InWater(p,.30f)?1:0,1-expf(-10*dt));
    // Ease into a front crawl only while making horizontal progress in water.
    float travel=hypotf(p->position.x-prev.x,p->position.z-prev.z);
    bool swimming=running && !p->flying && !p->climb && travel>dt*.65f && InWater(p,.38f);
    p->crawl=Lerp(p->crawl,swimming?1:0,1-expf(-8*dt));
    float cadence=moving || input.swim || input.descend ? .76f+.40f*p->crawl : .38f;
    p->stroke=Wrap(p->stroke+dt*cadence,0,1);
    if (!moving) return;
    distance=travel;
    float stride = .764f*Lerp(walkStride, runStride, p->sprint);
    p->stepPhase = Wrap(p->stepPhase + (reverse ? -distance : distance)/stride, 0, 1);
}
