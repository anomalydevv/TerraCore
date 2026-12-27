#include "ecology/life.h"
#include "raymath.h"
#include <math.h>

static const float vitality[]={1.07f,.91f};

bool LoadNight(Night *night,Shader shader)
{
    const char *names[NIGHT_PARTS]={"Body","Arm","Leg","RightArm"};
    for(int kind=0;kind<2;kind++) for(int part=0;part<NIGHT_PARTS;part++){
        Model *model=&night->models[kind][part];
        *model=LoadModel(TextFormat("assets/gear/%s%s.glb",kind?"vesper":"bog",names[part]));
        if(!IsModelValid(*model) || !model->meshes[0].colors) return false;
        for(int j=0;j<model->materialCount;j++) model->materials[j].shader=shader;
    }
    return true;
}

void FreeNight(Night *night)
{
    for(int i=0;i<2;i++) for(int j=0;j<NIGHT_PARTS;j++)
        if(night->models[i][j].meshes) UnloadModel(night->models[i][j]);
}

bool OpenStrike(const Terrain *t,Vector3 from,Vector3 target)
{
    Vector3 span=Vector3Subtract(target,from);
    int steps=(int)ceilf(Vector3Length(span)/.07f);
    for(int i=1;i<steps;i++){
        Vector3 q=Vector3Lerp(from,target,(float)i/steps);
        if(Occupied(t,q,.012f,.02f)) return false;
    }
    return true;
}

bool Hatch(Life *l,Player *p,int x,int y,int z,int egg)
{
    const Terrain *t=p->terrain;
    Vector3 q={(x+.5f)*BLOCK,y*BLOCK,(z+.5f)*BLOCK};
    if(!IsEgg(egg) || y<1 || y+2>=HEIGHT || !BlockAt(t,x,y-1,z) ||
       WaterAt(t,x,y,z) || LavaAt(t,x,y,z) || Occupied(t,q,.23f,.99f) ||
       Vector3DistanceSqr(q,p->position)<.21f) return false;
    for(int i=0;i<NIGHT_LIMIT;i++)
        if(l->night.enemies[i].hp>0 && Vector3DistanceSqr(q,l->night.enemies[i].pos)<.21f) return false;
    for(int i=0;i<HERD;i++)
        if(l->animals[i].hp>0 && Vector3DistanceSqr(q,l->animals[i].pos)<.21f) return false;
    if(egg>=COW_EGG){
        for(int i=NATURAL_HERD;i<HERD;i++) if(l->animals[i].hp<=0){
            l->animals[i]=(Animal){.pos=q,.type=egg-COW_EGG,.hp=1,.wait=1};
            return true;
        }
    }else for(int i=2;i<NIGHT_LIMIT;i++) if(l->night.enemies[i].hp<=0){
        int kind=egg-ZOMBIE_EGG;
        l->night.enemies[i]=(Hunter){.pos=q,.kind=kind,.hp=vitality[kind],.fade=1,.cooldown=1,.summoned=true};
        return true;
    }
    return false;
}

static bool SpawnHunter(Night *night,Player *p,int index)
{
    const Terrain *t=p->terrain;
    for(int i=0;i<48;i++){
        float a=p->yaw+(i<12?PI:0)+.01f*GetRandomValue(i<12?-140:-314,i<12?140:314);
        float radius=GetRandomValue(93,122)*.1f;
        Vector3 q=Vector3Add(p->position,(Vector3){radius*sinf(a),0,-radius*cosf(a)});
        int x=floorf(q.x/BLOCK),z=floorf(q.z/BLOCK);
        for(int y=(int)fminf(HEIGHT-2,p->position.y/BLOCK+10);y>0 && y*BLOCK>=p->position.y-7;y--){
            int r=t->blocks.byId[BlockAt(t,x,y-1,z)].role;
            if(r!=GRASS && r!=STONE && r!=SAND && r!=SNOW && r!=DIRT && r!=GRAVEL) continue;
            q.y=y*BLOCK;
            if(WaterAt(t,x,y,z) || LavaAt(t,x,y,z) || Occupied(t,q,.2f,.97f)) continue;
            night->enemies[index]=(Hunter){.pos=q,.kind=index,.hp=vitality[index],.cooldown=1};
            return true;
        }
    }
    return false;
}

static bool Walk(const Terrain *t,Hunter *a,Vector3 step)
{
    Vector3 q=Vector3Add(a->pos,step);
    if(Occupied(t,q,.176f,.91f)){
        q.y+=BLOCK;
        if(Occupied(t,q,.176f,.91f)) return false;
    }
    Vector3 below=q;
    below.y-=.03f;
    if(!Occupied(t,below,.176f,.03f)){
        q.y-=BLOCK;
        below.y-=BLOCK;
        if(!Occupied(t,below,.176f,.03f) || Occupied(t,q,.176f,.91f)) return false;
    }
    int x=q.x/BLOCK,z=q.z/BLOCK,y=q.y/BLOCK;
    if(LavaAt(t,x,y,z) || WaterAt(t,x,y,z)) return false;
    a->pos=q;
    return true;
}

static bool Steer(const Terrain *t,Hunter *a,Vector3 step)
{
    if(Walk(t,a,step)) return true;
    for(int i=1;i<=3;i++) for(int side=-1;side<=1;side+=2){
        Vector3 path=Vector3RotateByAxisAngle(step,(Vector3){0,1,0},side*i*.7854f);
        if(Walk(t,a,path)) return true;
    }
    return false;
}

void StepNight(Life *l,Player *p,Vector3 shift,float dt)
{
    Night *n=&l->night;
    bool dark=l->daylight<.22f && !l->sleep;
    if(dark) n->arrival-=dt;
    else n->arrival=5;
    for(int i=0;i<NIGHT_LIMIT;i++){
        Hunter *a=n->enemies+i;
        if(a->hp<=0){
            if(i<2 && dark && n->arrival<=0) n->arrival=SpawnHunter(n,p,i)?13:2;
            continue;
        }
        a->pos=Vector3Subtract(a->pos,shift);
        Vector3 delta=Vector3Subtract(p->position,a->pos);
        float dist=Vector3Length(delta);
        a->burning=l->daylight>=.22f;
        a->fade=Clamp(a->fade+dt,0,1);
        if(a->burning){
            a->hp=fmaxf(0,a->hp-dt*.36f);
            if(!a->hp) continue;
        }
        if((dist>32 && !a->summoned && !a->burning) || Occupied(p->terrain,a->pos,.15f,.87f)){
            a->hp=0;continue;
        }
        // A mined floor cannot leave a hunter hanging in midair.
        Vector3 below=a->pos;
        below.y-=.02f;
        if(!Occupied(p->terrain,below,.17f,.02f)){
            if(a->pos.y<=BLOCK){a->hp=0;continue;}
            below.y=a->pos.y-BLOCK;
            if(!Occupied(p->terrain,below,.17f,.87f)) a->pos=below;
            a->windup=0;
            continue;
        }
        a->hurt=fmaxf(0,a->hurt-dt);
        a->cooldown=fmaxf(0,a->cooldown-dt);
        a->stun=fmaxf(0,a->stun-dt);
        a->lastSeen=Vector3Subtract(a->lastSeen,shift);
        if(a->stun>0) continue;
        Vector3 chest=Vector3Add(a->pos,(Vector3){0,.53f,0});
        Vector3 target=Vector3Add(p->position,(Vector3){0,.48f,0});
        float range=(a->kind?10.f:8.f)+(a->tracking?3.f:0);
        a->tracking=!p->creative && !l->sleep && p->health>0 && dist<range && OpenStrike(p->terrain,chest,target);
        if(!a->tracking){
            a->windup=0;
            a->memory=p->creative?0:fmaxf(0,a->memory-dt);
            Vector3 trail=Vector3Subtract(a->lastSeen,a->pos);
            if(a->memory>0 && hypotf(trail.x,trail.z)>.25f){
                a->yaw=atan2f(trail.x,trail.z);
                a->patrol=0;
            }else{
                a->patrol-=dt;
                if(a->patrol<=0){
                    a->yaw+=GetRandomValue(-240,240)*.01f;
                    a->patrol=GetRandomValue(22,47)*.1f;
                }
                if(a->patrol<1.5f) continue;
            }
            if(Steer(p->terrain,a,(Vector3){sinf(a->yaw)*dt*.52f,0,cosf(a->yaw)*dt*.52f})) a->stride+=dt*3;
            else {a->memory=a->patrol=0;a->yaw+=PI*.5f;}
            continue;
        }
        a->lastSeen=p->position;
        a->memory=2;
        if(a->windup>0){
            a->windup=fmaxf(0,a->windup-dt);
            if(a->windup>0) continue;
            a->cooldown=a->kind?2.25f:1.86f;
            float facing=delta.x*sinf(a->yaw)+delta.z*cosf(a->yaw);
            if(dist>1.08f || facing<.3f*dist || p->hurtTime>.32f || !OpenStrike(p->terrain,chest,target)) continue;
            bool guard=p->blocking && delta.z*cosf(p->yaw)-delta.x*sinf(p->yaw)>.26f*dist;
            if(guard && p->blockTime>0){
                p->parryTime=.43f;
                a->stun=1.36f;
                Emit(&l->audio,p,STEP_METAL,chest,.54f,1.37f);
                continue;
            }
            p->health=fmaxf(0,p->health-(a->kind?.095f:.115f)*(1-.66f*Defense(p))*(guard?.26f:1));
            p->hurtTime=.92f;
            Emit(&l->audio,p,IMPACT,target,.56f,.75f);
            continue;
        }
        a->yaw=atan2f(delta.x,delta.z);
        if(dist<.9f && OpenStrike(p->terrain,chest,target)){
            if(a->cooldown<=0){
                a->windup=a->kind?.5f:.68f;
                Emit(&l->audio,p,SWISH,chest,.28f,.58f);
            }
            continue;
        }
        delta.y=0;
        Vector3 step=Vector3Scale(Vector3Normalize(delta),dt*(a->kind?1.27f:.88f));
        if(a->kind && dist>1.25f && dist<4){
            float side=.42f*sinf(a->stride*.39f);
            step=Vector3RotateByAxisAngle(step,(Vector3){0,1,0},side);
        }
        for(int j=0;j<NIGHT_LIMIT;j++){
            Hunter *other=l->night.enemies+j;
            if(a==other || other->hp<=0) continue;
            Vector3 diff=Vector3Subtract(a->pos,other->pos);
            diff.y=0;
            float gap=Vector3Length(diff);
            if(gap<.52f) step=Vector3Add(step,Vector3Scale(Vector3Normalize(diff),dt*(.52f-gap)*2));
        }
        if(!Steer(p->terrain,a,step)) continue;
        a->stride+=dt*(a->kind?7:5);
    }
}

// Blender samples through anticipation, contact and recovery.
static float StrikeAngle(int track,float frame)
{
    static const float angles[6][31]={
#include "strike.inc"
    };
    int left=(int)Clamp(frame,0,29);
    return Lerp(angles[track][left],angles[track][left+1],Clamp(frame-left,0,1));
}

static void Limb(Model model,Vector3 q,Quaternion turn,float scale,Color tint)
{
    Vector3 axis;
    float angle;
    QuaternionToAxisAngle(turn,&axis,&angle);
    DrawModelEx(model,q,axis,angle*RAD2DEG,(Vector3){scale,scale,scale},tint);
}

void DrawNight(const Night *night,const Landscape *scene,Camera3D cam)
{
    Shader shader=scene->gearShader;
    Vector3 view=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    for(int i=0;i<NIGHT_LIMIT;i++){
        const Hunter *a=night->enemies+i;
        Vector3 d=Vector3Subtract(a->pos,cam.position);
        if(a->hp<=0 || Vector3DotProduct(view,d)<-.5f) continue;
        const Model *part=night->models[a->kind];
        float breath=sinf((float)fmod(GetTime(),4096)*2.45f+i);
        float lift=a->kind?.057f+.026f*breath:.016f*fabsf(sinf(a->stride));
        float wind=a->windup>0?1-a->windup/(a->kind?.5f:.68f):0;
        float recovery=(a->kind?2.25f:1.86f)-a->cooldown;
        bool active=a->windup>0 || (recovery>=0 && recovery<.24f && a->stun<=0);
        float frame=a->windup>0?wind*22:22+8*recovery/.24f;
        int track=a->kind*3;
        float swing=a->stun>0?0:sinf(a->stride);
        Vector3 q=a->pos;
        ContactShadow(q,MatrixRotateY(a->yaw),.47f*a->fade,lift*7);
        q.y+=lift;
        Vector3 light=ObjectTint(&scene->light,Vector3Add(q,(Vector3){0,.58f,0}));
        light=Vector3Max(light,(Vector3){.52f,.55f,.66f});
        if(a->burning) light=(Vector3){1.6f,.6f,.22f};
        if(a->hurt>0) light=Vector3Add(light,(Vector3){1,.22f,.09f});
        SetShaderValue(shader,GetShaderLocation(shader,"objectTint"),&light,SHADER_UNIFORM_VEC3);
        Quaternion turn=QuaternionFromEuler(0,a->yaw,0);
        Color tint=a->stun>0?(Color){107,228,255,255}:a->windup>0?(Color){255,142,83,255}:WHITE;
        Limb(part[NIGHT_BODY],q,QuaternionMultiply(turn,QuaternionFromEuler(a->stun>0?.24f:active?StrikeAngle(track+2,frame):-a->hurt,0,0)),a->fade,tint);
        for(int side=-1;side<=1;side+=2){
            for(int j=1;j<=2;j++){
                Vector3 pivot={side*(j==1?.184f:.082f),j==1?.61f:.361f,0};
                Vector3 origin=Vector3Add(q,Vector3RotateByQuaternion(Vector3Scale(pivot,a->fade),turn));
                float arc=side*.44f*swing,spread=0;
                if(j==1){
                    arc=(a->kind?-.12f:-.69f)+side*(a->kind?.08f:.26f)-side*.29f*swing+.04f*breath;
                    spread=side*(a->kind?.23f+.05f*breath:.09f);
                }else if(a->kind) arc=.13f+side*.11f+side*.19f*swing;
                if(j==1 && active) arc=StrikeAngle(track+(side<0),frame);
                int mesh=j==2?NIGHT_LEG:(side>0?NIGHT_LEFT_ARM:NIGHT_RIGHT_ARM);
                Limb(part[mesh],origin,QuaternionMultiply(turn,QuaternionFromEuler(arc,0,spread)),a->fade,tint);
            }
        }
        if(Vector3LengthSqr(d)<25 && (a->windup>0 || a->hp<vitality[a->kind] || a->stun>0)){
            Vector3 r=Vector3Scale(Vector3Normalize(Vector3CrossProduct(view,cam.up)),.18f);
            q.y+=1.07f;
            Vector3 start=Vector3Subtract(q,r),end=Vector3Add(q,r);
            DrawCylinderEx(start,end,.018f,.018f,6,(Color){20,22,32,255});
            Color c=a->stun>0?SKYBLUE:a->windup>0?GOLD:(Color){224,92,64,255};
            DrawCylinderEx(start,Vector3Lerp(start,end,a->windup>0?wind:a->hp/vitality[a->kind]),.021f,.021f,6,c);
        }
    }
}
