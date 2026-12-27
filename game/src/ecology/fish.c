#include "ecology/life.h"
#include "raymath.h"

#define FISH_SPEED .63f
#define FISH_TURN 4.f

static float RandomUnit(void){ return GetRandomValue(0,10000)*.0001f; }

static float WrapAngle(float angle)
{
    return atan2f(sinf(angle),cosf(angle));
}

// Frame-rate independent exponential approach, as used for the player in player.c.
static float DampFactor(float rate,float dt){ return 1.f-expf(-rate*dt); }

static bool OpenWater(const Terrain *t,Vector3 pos)
{
    int x=floorf(pos.x/BLOCK),y=floorf(pos.y/BLOCK),z=floorf(pos.z/BLOCK);
    return WaterAt(t,x,y,z)==WATER_SOURCE && WaterAt(t,x,y+1,z)==WATER_SOURCE &&
           WaterAt(t,x,y-1,z)==WATER_SOURCE && WaterAt(t,x-1,y,z) && WaterAt(t,x+1,y,z) &&
           WaterAt(t,x,y,z-1) && WaterAt(t,x,y,z+1);
}

static bool ProbeOpen(const Terrain *t,Vector3 from,Vector3 dir,float dist)
{
    return OpenWater(t,Vector3Add(from,Vector3Scale(dir,dist)));
}

static void SeedSchool(Shoal *s,const Player *p,bool initial)
{
    s->count=0;
    for(int k=0;k<18;k++){
        float a=RandomUnit()*2*PI,r=initial?6+RandomUnit()*18:24+RandomUnit()*4;
        Vector3 pos={p->position.x+r*sinf(a),0,p->position.z+r*cosf(a)};
        int x=floorf(pos.x/BLOCK),z=floorf(pos.z/BLOCK);
        int y=HEIGHT-2;
        while(y>1 && !WaterAt(p->terrain,x,y+1,z)) y--;
        if(y<=1) continue;
        pos.y=(y+.5f)*BLOCK;
        if(!OpenWater(p->terrain,pos)) continue;
        int depth=0;
        while(depth<7 && WaterAt(p->terrain,x,y-depth-2,z)==WATER_SOURCE) depth++;
        pos.y-=floorf(RandomUnit()*(depth+.5f))*BLOCK;
        s->yaw=RandomUnit()*2*PI;
        s->turn=3;
        for(int i=0;i<SCHOOL;i++){
            Vector3 q=pos;
            if(i){
                q.x+=.61f*i*cosf(s->yaw);
                q.z-=.61f*i*sinf(s->yaw);
                q.y+=RandomUnit()*.44f-.22f;
            }
            if(OpenWater(p->terrain,q))
                s->fish[s->count++]=(Fish){q,s->yaw,RandomUnit()*2*PI,.29f+.18f*RandomUnit(),
                    {sinf(s->yaw)*FISH_SPEED,0,cosf(s->yaw)*FISH_SPEED}};
        }
        if(s->count>1) return;
        s->count=0;
    }
    s->delay=2+4*RandomUnit();
}

void StepFish(Life *l,const Player *p,Vector3 shift,float dt)
{
    for(int i=0;i<SHOALS;i++){
        Shoal *s=l->shoals+i;
        if(!s->count){
            s->delay-=dt;
            if(s->delay<=0) SeedSchool(s,p,dt==0);
            continue;
        }
        s->turn-=dt;
        if(s->turn<=0){
            s->yaw+=RandomUnit()*2.4f-1.2f;
            s->turn=2+4*RandomUnit();
        }
        for(int j=0;j<s->count;j++) s->fish[j].pos=Vector3Subtract(s->fish[j].pos,shift);
        for(int j=s->count-1;j>=0;j--){
            Vector3 away=Vector3Subtract(s->fish[j].pos,p->position);
            if(away.x*away.x+away.z*away.z>31*31 || !OpenWater(p->terrain,s->fish[j].pos))
                s->fish[j]=s->fish[--s->count];
        }
        if(!s->count) continue;
        // Steer from one snapshot so neighbours never react to half-moved fish.
        Vector3 start[SCHOOL],center=Vector3Zero();
        for(int j=0;j<s->count;j++){ start[j]=s->fish[j].pos; center=Vector3Add(center,start[j]); }
        center=Vector3Scale(center,1.f/s->count);
        float glide=DampFactor(4.5f,dt);
        for(int j=0;j<s->count;j++){
            Fish *f=s->fish+j;
            Vector3 aim={sinf(s->yaw),0,cosf(s->yaw)};
            aim=Vector3Add(aim,Vector3Scale(Vector3Subtract(center,start[j]),.64f));
            for(int k=0;k<s->count;k++) if(k!=j){
                Vector3 v=Vector3Subtract(start[j],start[k]);
                float d=Vector3Length(v);
                // Bounded falloff: full push at contact, fading to zero at the
                // cutoff instead of switching on with a singular near-field term.
                if(d>.001f && d<.8f){
                    float w=1.f-d/.8f;
                    aim=Vector3Add(aim,Vector3Scale(v,w*w*1.6f/d));
                }
            }
            Vector3 head={aim.x,0,aim.z};
            if(Vector2Length((Vector2){head.x,head.z})<.0001f) head=(Vector3){sinf(f->yaw),0,cosf(f->yaw)};
            head=Vector3Normalize(head);
            // Turn away about a block before the boundary; the smoothed
            // velocity below curves the fish around it instead of teleporting yaw.
            if(!ProbeOpen(p->terrain,start[j],head,.55f)){
                Vector3 side={head.z,0,-head.x};
                Vector3 ahead=Vector3Add(start[j],Vector3Scale(head,.55f));
                bool posSide=OpenWater(p->terrain,Vector3Add(ahead,Vector3Scale(side,.5f)));
                bool negSide=OpenWater(p->terrain,Vector3Subtract(ahead,Vector3Scale(side,.5f)));
                Vector3 awayDir;
                if(posSide&&!negSide) awayDir=side;
                else if(negSide&&!posSide) awayDir=Vector3Negate(side);
                else if(posSide&&negSide)
                    awayDir=Vector3DotProduct(side,Vector3Subtract(center,start[j]))>=0?side:Vector3Negate(side);
                else awayDir=Vector3Negate(head);
                head=Vector3Normalize(Vector3Add(Vector3Scale(head,.35f),Vector3Scale(awayDir,.65f)));
            }
            float vy=(Clamp(aim.y,-.35f,.35f)+.17f*sinf(f->phase))*FISH_SPEED;
            if(vy>0 && !ProbeOpen(p->terrain,start[j],(Vector3){0,1,0},.55f)) vy=0;
            if(vy<0 && !ProbeOpen(p->terrain,start[j],(Vector3){0,-1,0},.55f)) vy=0;
            Vector3 desired={head.x*FISH_SPEED,vy,head.z*FISH_SPEED};
            f->vel=Vector3Lerp(f->vel,desired,glide);
            float spd2=f->vel.x*f->vel.x+f->vel.z*f->vel.z;
            if(spd2>.0025f){
                float target=atan2f(f->vel.x,f->vel.z);
                f->yaw+=Clamp(WrapAngle(target-f->yaw),-FISH_TURN*dt,FISH_TURN*dt);
            }
            // Tailbeat follows actual swimming speed, so a turning or stalled
            // fish slows its stroke instead of beating furiously in place.
            float surge=Clamp(sqrtf(spd2)/FISH_SPEED,.35f,1.2f);
            f->phase=Wrap(f->phase+dt*(8+f->size*5)*surge,0,2*PI);
            // Slide along a boundary if the full step is blocked; never snap heading.
            Vector3 step=Vector3Scale(f->vel,dt);
            Vector3 tries[]={step,{step.x,0,step.z},{step.x,step.y,0},{0,step.y,step.z},
                             {step.x,0,0},{0,0,step.z},{0,step.y,0}};
            for(int a=0;a<7;a++){
                Vector3 next=Vector3Add(f->pos,tries[a]);
                if(OpenWater(p->terrain,next)){ f->pos=next; break; }
            }
        }
    }
}

void DrawFish(const Life *l,const Landscape *scene,Camera3D camera)
{
    const Color hues[]={{25,184,224,255},{253,107,34,255},{111,92,232,255},{66,204,134,255},{252,200,45,255}};
    Shader sh=l->fishShader;
    Vector3 view=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    int phase=GetShaderLocation(sh,"phase"),tint=GetShaderLocation(sh,"tint");
    SetShaderValue(sh,GetShaderLocation(sh,"eye"),&camera.position,SHADER_UNIFORM_VEC3);
    for(int i=0;i<SHOALS;i++) for(int j=0;j<l->shoals[i].count;j++){
        const Fish *f=l->shoals[i].fish+j;
        Vector3 d=Vector3Subtract(f->pos,camera.position);
        if(Vector3LengthSqr(d)>24*24 || Vector3DotProduct(view,d)<-.35f) continue;
        Vector3 light=ObjectTint(&scene->light,f->pos);
        SetShaderValue(sh,tint,&light,SHADER_UNIFORM_VEC3);
        SetShaderValue(sh,phase,&f->phase,SHADER_UNIFORM_FLOAT);
        DrawModelEx(l->perch,f->pos,(Vector3){0,1,0},f->yaw*RAD2DEG,
            (Vector3){f->size,f->size,f->size},hues[(i*2+(int)(f->size*100))%5]);
    }
}
