#include "avatar/pose.h"
#include "raymath.h"
#include "inventory/craft.h"
#include <string.h>

static const ModelAnimation *RequiredClip(const EngineSkinnedModel *asset, const char *name)
{
    const ModelAnimation *clip = EngineFindClip(asset, name);
    if (clip && clip->frameCount >= 2) return clip;
    TraceLog(LOG_WARNING, "Invalid or missing avatar clip: %s", name);
    return NULL;
}

bool BindAvatarRig(AvatarRig *a, const EngineSkinnedModel *asset)
{
    const Model *model = &asset->model;
    *a = (AvatarRig){.chest = -1};
    int shoulders = 0, hips = 0;
    for (int b = 0; b < model->boneCount; b++) {
        const char *name = model->bones[b].name;
        int side=strstr(name,".L")!=NULL;
        if(!strncmp(name,"Thigh.",6)) a->thigh[side]=b;
        if(!strncmp(name,"Shin.",5)) a->shin[side]=b;
        if(!strncmp(name,"Foot.",5)) a->foot[side]=b;
        if(!strncmp(name,"Arm.",4)) a->upper[side]=b;
        if(!strncmp(name,"Forearm.",8)) a->elbow[side]=b;
        if(!strncmp(name,"Hand.",5)) a->hand[side]=b;
        int parent = model->bones[b].parent;
        if(!strcmp(name,"Head")) a->headJoint=b;
        if (!strcmp(name, "Chest")) a->chest = b;
        a->shoulder[b] = !strcmp(name, "Arm.L") || !strcmp(name, "Arm.R");
        a->hip[b] = !strcmp(name, "Thigh.L") || !strcmp(name, "Thigh.R");
        shoulders += a->shoulder[b];
        hips += a->hip[b];
        a->arm[b] = a->shoulder[b] || (parent >= 0 && a->arm[parent]);
        a->head[b] = !strcmp(name, "Head") || (parent >= 0 && a->head[parent]);
    }
    if (a->chest < 0 || shoulders != 2 || hips != 2) return false;
    a->idle = RequiredClip(asset, "Idle");
    a->walk = RequiredClip(asset, "Walk");
    a->run = RequiredClip(asset, "Run");
    a->reach = RequiredClip(asset, "Reach");
    return a->idle && a->walk && a->run && a->reach;
}

static Transform FirstPersonPose(const AvatarRig *a, int b, Transform pose, const Player *p, const ViewRig *view)
{
    if (a->arm[b]) {
        Transform relaxed = EngineSample(a->reach, b, .03f*sinf(2*PI*p->idlePhase));
        Transform stride = EngineSample(a->reach, b, p->stepPhase);
        pose = EngineBlend(relaxed, stride, p->movement*(.48f + .52f*p->sprint));
        if (a->shoulder[b]) {
            float raise = -Clamp(view->pitch,-.72f,1.05f)*.82f - view->inertia.y;
            float side = pose.translation.x > 0 ? 1 : -1;
            float open = .145f + Clamp((-view->pitch - .5f)*.39f, 0, .4f);
            Quaternion follow = QuaternionFromEuler(raise, view->inertia.x+side*.105f, side*open);
            pose.rotation = QuaternionMultiply(follow, pose.rotation);
        }
    } else if (b == a->chest) {
        pose.rotation = QuaternionSlerp(QuaternionIdentity(), pose.rotation, .32f);
    } else if (a->hip[b]) {
        Quaternion yaw = QuaternionFromAxisAngle((Vector3){0, 1, 0}, -p->legYaw);
        pose.rotation = QuaternionMultiply(yaw, pose.rotation);
    }
    return pose;
}

static float Ease(float a,float b,float x)
{
    float t=Clamp((x-a)/(b-a),0,1);
    return t*t*(3-2*t);
}

static void Bend(Transform *joint,Quaternion q,float weight)
{
    joint->rotation=QuaternionSlerp(joint->rotation,q,weight);
}

static Quaternion Pitch(float angle)
{
    return QuaternionFromAxisAngle((Vector3){1,0,0},angle);
}

// The upper arm and forearm both point along their local +Y axis.
// During recovery the elbow leads above the water while the hand trails.
static void CrawlArm(const AvatarRig *a,Transform *pose,int i,float phase,float weight)
{
    float side=i?1:-1,reach=cosf(phase),pull=sinf(phase);
    float recovery=fmaxf(0,-pull);
    Vector3 armDir={side*(.23f+.43f*recovery+.16f*(1-reach)),
                    reach-.22f*pull, .79f*pull};
    Vector3 foreDir={-side*.09f,reach+.35f*pull,.12f+.97f*fmaxf(0,pull)+.26f*recovery};
    Vector3 y={0,1,0};
    Quaternion arm=QuaternionFromVector3ToVector3(y,Vector3Normalize(armDir));
    Vector3 fore=Vector3RotateByQuaternion(Vector3Normalize(foreDir),QuaternionInvert(arm));
    Bend(&pose[a->upper[i]],arm,weight);
    Bend(&pose[a->elbow[i]],QuaternionFromVector3ToVector3(y,fore),weight);
    Bend(&pose[a->hand[i]],Pitch(.14f*pull),weight);
}

static void Swim(const AvatarRig *a,const Player *p,const ViewRig *view,Transform *pose)
{
    float w=p->swimWeight,phase=2*PI*p->stroke;
    float crawl=p->firstPerson?0:p->crawl;
    // Remove the vertical running bounce at the pelvis, even when sprinting.
    pose[0]=EngineBlend(pose[0],EngineSample(a->idle,0,0),w);
    for(int i=0;i<2;i++){
        float side=i?1:-1,t=phase+PI*i;
        float kick=phase*3+PI*i;
        float flutter=Lerp(.20f,.32f,p->movement)*sinf(kick);
        Bend(&pose[a->thigh[i]],Pitch(PI-.17f+flutter),w);
        Bend(&pose[a->shin[i]],Pitch(.21f-.19f*cosf(kick)),w);
        Bend(&pose[a->foot[i]],Pitch(-.38f-.10f*sinf(kick-.7f)),w);
        if(p->punch>0 || p->guard>.1f) continue;
        if(!i && p->carried) continue;
        int arm=a->upper[i],elbow=a->elbow[i];
        float follow=p->firstPerson?-.78f*Clamp(view->pitch,-.75f,1.f):0;
        float reach=p->firstPerson?.24f+.12f*p->crawl:.48f;
        Quaternion sweep=QuaternionFromEuler(follow+reach*cosf(t)-.13f,side*(.32f+.29f*sinf(t)),side*.16f);
        Bend(&pose[arm],QuaternionMultiply(sweep,EngineSample(a->reach,arm,0).rotation),w);
        Bend(&pose[elbow],QuaternionMultiply(Pitch(-.33f*(1-sinf(t-.45f))),EngineSample(a->reach,elbow,0).rotation),w);
        if(crawl>.001f) CrawlArm(a,pose,i,t,w*crawl);
    }
    if(!p->firstPerson){
        float roll=.25f*crawl*sinf(phase);
        Bend(&pose[a->chest],QuaternionFromEuler(.16f*(1-crawl),roll,.045f*sinf(phase)),w);
        Bend(&pose[a->headJoint],QuaternionFromEuler(-.26f-.35f*crawl,-roll*.65f,0),w);
    }
}

static void Climb(const AvatarRig *a,const Player *p,Transform *pose)
{
    float u=1-p->climb;
    float weight=Ease(0,.13f,u)*(1-Ease(.8f,1,u));
    for(int i=0;i<2;i++){
        bool lead=i==p->leftLead;
        float t=lead ? Ease(0,.76f,u) : Ease(.32f,1,u);
        float lift=sinf(PI*t);
        float thigh=lead ? -1.95f*lift : .47f-1.60f*lift;
        float knee=lead ? 1.82f*lift : .15f+1.58f*lift;
        // The thigh points down in bind space. Counter-rotate the ankle to land flat.
        Bend(&pose[a->thigh[i]],Pitch(PI+thigh),weight);
        Bend(&pose[a->shin[i]],Pitch(knee),weight);
        Bend(&pose[a->foot[i]],Pitch(-1.381f-thigh-knee+.16f*lift),weight);
    }
    Bend(&pose[a->chest],Pitch(.24f),weight);
}

static void Punch(const AvatarRig *a,const Player *p,const ViewRig *view,Transform *pose)
{
    float u=1-p->punch/PUNCH_TIME;
    float ready=fmaxf(p->guard,Ease(0,.18f,u)*(1-Ease(.66f,1,u)));
    float strike=Ease(.17f,.43f,u)*(1-Ease(.47f,.86f,u));
    float twist=.18f*ready-.48f*strike;
    float aim=Clamp(view->pitch-(p->firstPerson?0:.215f),-.72f,1.12f);
    Quaternion torso=QuaternionFromEuler(.12f*strike-.24f*aim,twist,.04f*strike);
    Bend(&pose[a->chest],torso,ready);
    for(int i=0;i<2;i++){
        float side=i?1:-1;
        // Arm.R is the negative-X chain of the imported skeleton.
        float reach=i==0 ? strike : 0;
        float angle=.48f+.92f*aim;
        Vector3 forward={-side*.18f,sinf(angle),cosf(angle)};
        Vector3 upper=Vector3Lerp((Vector3){side*.18f,-.79f,.57f},forward,reach);
        Vector3 lower=Vector3Lerp((Vector3){-side*.38f,.82f,.59f},forward,reach);
        Quaternion inv=QuaternionInvert(torso);
        // Preserve the authored shoulder roll so the arm skin does not twist.
        Quaternion base=EngineSample(a->reach,a->upper[i],0).rotation;
        Vector3 axis=Vector3RotateByQuaternion((Vector3){0,1,0},base);
        Vector3 desired=Vector3Normalize(Vector3RotateByQuaternion(upper,inv));
        Quaternion arm=QuaternionMultiply(QuaternionFromVector3ToVector3(axis,desired),base);
        Vector3 fore=Vector3RotateByQuaternion(lower,QuaternionMultiply(QuaternionInvert(arm),inv));
        Quaternion elbow=QuaternionFromVector3ToVector3((Vector3){0,1,0},Vector3Normalize(fore));
        Bend(&pose[a->upper[i]],arm,ready);
        Bend(&pose[a->elbow[i]],elbow,ready);
        Bend(&pose[a->hand[i]],QuaternionIdentity(),ready);
    }
}

// One stroke clock drives the shoulder, wrist and cutting edge.
typedef struct { float lift,drive,recoil,scoop; } Stroke;

static Stroke ToolStroke(const Player *p)
{
    float t=Clamp(1-p->punch/PUNCH_TIME,0,1);
    if(ToolKind(p->carried)==3){
        // Coil, accelerate through the aim point, follow through and recover.
        float cut=Ease(.265f,.674f,t);
        float back=1-Ease(.69f,1,t);
        float wind=Ease(0,.265f,t)*(1-cut);
        return (Stroke){wind,cut*back,0,4*cut*(1-cut)};
    }
    return (Stroke){
        Ease(0,.31f,t)*(1-Ease(.31f,.57f,t)),
        Ease(.31f,.585f,t)*(1-Ease(.61f,1,t)),
        Ease(.585f,.69f,t)*(1-Ease(.69f,.9f,t)),
        Ease(.48f,.72f,t)*(1-Ease(.72f,1,t))
    };
}

static float ToolAim(const Player *p,const ViewRig *view)
{
    float aim=Clamp(view->pitch-(p->firstPerson?0:.215f),-1.18f,1.12f);
    return p->firstPerson?aim:aim*ToolStroke(p).drive;
}

Quaternion GripRotation(const Player *p,const ViewRig *view)
{
    int k=ToolKind(p->carried);
    Stroke s=ToolStroke(p);
    float tilt=-.47f,roll=.15f,edge=-.38f;
    if(k==2){
        // Rotate the pick about its shaft so the inner point leads the arc.
        tilt=-.38f+(p->firstPerson?.09f:.65f)*s.lift-.47f*s.drive+.13f*s.recoil;
        edge=-1.49f+.27f*s.drive;
        roll=.045f+.06f*s.lift+.41f*s.drive;
    }else if(k==1){
        tilt=-.7f+.21f*s.lift-.64f*s.drive+.33f*s.scoop;
        roll=.17f+.23f*s.scoop;
        edge=-.46f+.4f*s.drive;
    }else if(k==3){
        tilt=-.52f+.17f*s.lift-.55f*s.drive-.35f*s.scoop;
        roll=.15f-.44f*s.lift+1.32f*s.drive;
        edge=-.49f+.45f*s.scoop;
        if(p->chain==1) roll-=1.3f*s.scoop;
        if(p->chain==2) tilt+=.55f*s.lift;
        if(p->blocking){ tilt=.04f; roll=-.87f; edge=-.12f; }
    }
    float sway=.035f*p->movement*cosf(4*PI*p->stepPhase);
    Quaternion base=QuaternionMultiply(QuaternionFromEuler(0,-p->heading,0),Pitch(ToolAim(p,view)+sway));
    if(k==3) base=QuaternionMultiply(base,QuaternionFromEuler(0,-.25f*s.lift+.51f*s.drive,0));
    Quaternion wrist=QuaternionMultiply(QuaternionFromEuler(0,0,roll),Pitch(tilt));
    return QuaternionMultiply(base,QuaternionMultiply(wrist,QuaternionFromEuler(0,edge,0)));
}

static void HoldTool(const AvatarRig *a,const Player *p,const ViewRig *view,Transform *pose)
{
    int k=ToolKind(p->carried);
    Stroke s=ToolStroke(p);
    int arm=a->upper[0],elbow=a->elbow[0],hand=a->hand[0];
    float aim=ToolAim(p,view);
    float lift=s.lift*(k==2?1.f:.5f);
    float hit=s.drive-.17f*s.recoil;
    float sway=p->movement*sinf(2*PI*p->stepPhase);
    float side=.065f+.014f*sway+.014f*lift-(k==3?.23f:.076f)*hit;
    float up=-.185f+.077f*lift+.154f*hit+.013f*sway;
    float reach=.365f+.004f*lift+.065f*hit;
    if(k==1) up+=.095f*s.scoop-.07f*hit;
    if(p->firstPerson) side+=.049f*(1-hit);
    if(k==3){
        side+=.072f*s.lift-.115f*hit;
        reach+=.062f*s.scoop-.098f*hit;
        up+=.096f*s.lift-.185f*hit+.054f*s.scoop;
        float brace=fmaxf(s.scoop,fmaxf(s.lift,s.drive));
        Bend(&pose[a->upper[1]],Pitch(-2.28f),.36f*brace);
        Bend(&pose[a->elbow[1]],Pitch(-1.15f),.48f*brace);
    }
    if(!p->firstPerson){
        up-=.162f*(1-hit);
        reach-=.062f*(1-hit);
        up+=.24f*lift-.104f*hit;
    }
    float lean=Ease(0,1.5f,-view->pitch);
    Vector3 target={-side,.287f+up*cosf(aim)+reach*sinf(aim),
                    .07f+reach*cosf(aim)-up*sinf(aim)+(p->firstPerson?.28f*lean:0)};
    float twist=k==3?.53f*(s.lift-hit):.23f*(lift-hit);
    Quaternion torso=QuaternionFromEuler(.12f*hit,twist,.025f*lift);
    Bend(&pose[a->chest],torso,fmaxf(lift,s.drive)*(p->firstPerson?.28f:1.f));
    // Two-link solve in shoulder space. Keep the elbow outside the ribs.
    float l1=Vector3Length(pose[elbow].translation);
    float l2=Vector3Length(pose[hand].translation)+.065f;
    float d=Clamp(Vector3Length(target),fabsf(l1-l2)+.01f,l1+l2-.004f);
    Vector3 axis=Vector3Normalize(target);
    Vector3 pole={-.56f,-1,-.26f};
    Vector3 out=Vector3Normalize(Vector3Subtract(pole,Vector3Scale(axis,Vector3DotProduct(pole,axis))));
    float along=(l1*l1-l2*l2+d*d)/(2*d);
    Vector3 joint=Vector3Add(Vector3Scale(axis,along),Vector3Scale(out,sqrtf(fmaxf(0,l1*l1-along*along))));
    Vector3 fore=Vector3Subtract(Vector3Scale(axis,d),joint);
    Quaternion inv=QuaternionInvert(pose[a->chest].rotation);
    Quaternion base=EngineSample(a->reach,arm,0).rotation;
    Vector3 y={0,1,0};
    Vector3 dir=Vector3RotateByQuaternion(Vector3Normalize(joint),inv);
    Quaternion upper=QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3RotateByQuaternion(y,base),dir),base);
    Vector3 lower=Vector3RotateByQuaternion(Vector3Normalize(fore),QuaternionMultiply(QuaternionInvert(upper),inv));
    pose[arm].rotation=upper;
    pose[elbow].rotation=QuaternionFromVector3ToVector3(y,lower);
    pose[hand].rotation=Pitch(.08f*lift-.12f*hit);
}

void BuildAvatarPose(const AvatarRig *a, int boneCount, const Player *p,
                     const ViewRig *view, Transform *localPose)
{
    for (int b = 0; b < boneCount; b++) {
        Transform walk = EngineSample(a->walk, b, p->stepPhase);
        Transform run = EngineSample(a->run, b, p->stepPhase);
        Transform stride = EngineBlend(walk, run, p->sprint);
        Transform local = EngineBlend(EngineSample(a->idle, b, p->idlePhase), stride, p->movement);
        localPose[b] = p->firstPerson ? FirstPersonPose(a, b, local, p, view) : local;
    }
    for(int side=0;side<2;side++){
        if(!p->lifted && !(side?p->leftItem:(p->carried && !ToolKind(p->carried) && p->carried!=STICK))) continue;
        int arm=a->upper[side],elbow=a->elbow[side],hand=a->hand[side];
        float pitch=p->firstPerson?Clamp(view->pitch,-.68f,1.05f):0;
        Quaternion follow=QuaternionFromEuler(-pitch*.84f+.04f*p->movement*cosf(4*PI*p->stepPhase),p->lifted?(side?-.10f:.10f):p->firstPerson?(side?.085f:-.085f):0,0);
        Transform upper=EngineSample(a->reach,arm,0);
        upper.rotation=QuaternionMultiply(follow,upper.rotation);
        localPose[arm]=upper;
        localPose[elbow]=EngineSample(a->reach,elbow,0);
        localPose[elbow].rotation=QuaternionSlerp(localPose[elbow].rotation,QuaternionIdentity(),.22f);
        localPose[hand]=EngineSample(a->reach,hand,0);
    }
    if(p->swimWeight>.001f) Swim(a,p,view,localPose);
    if(p->climb>0) Climb(a,p,localPose);
    int tool=ToolKind(p->carried);
    if(!p->lifted && (tool || p->carried==STICK)) HoldTool(a,p,view,localPose);
    else if(p->punch>0 || p->guard>0) Punch(a,p,view,localPose);
    if(p->toss>0) localPose[a->elbow[0]].rotation=QuaternionMultiply(Pitch(-.42f*sinf(PI*p->toss/.62f)),localPose[a->elbow[0]].rotation);
    if(!p->firstPerson && p->carried && p->crawl>.001f && !p->punch)
        CrawlArm(a,localPose,0,2*PI*p->stroke,p->swimWeight*p->crawl*(1-p->guard));
    for(int i=0;i<2;i++){
        localPose[a->elbow[i]].translation=Vector3Scale(localPose[a->elbow[i]].translation,.94f);
        localPose[a->hand[i]].translation=Vector3Scale(localPose[a->hand[i]].translation,.94f);
    }
    if(!p->firstPerson && p->swimWeight<.1f && !p->flying){
        float load=Clamp(p->compression,0,.19f);
        float ease=(1-p->movement)*(1-p->guard)*(1-p->climb)*(p->grounded?1:0);
        float breath=sinf(p->idlePhase*2*PI);
        Transform *head=&localPose[a->headJoint];
        Quaternion glance=QuaternionFromEuler(.027f*breath*ease+.24f*load,
            -(p->attention+.052f*breath)*ease,p->lean*.48f);
        head->rotation=QuaternionMultiply(glance,head->rotation);
        float bend=load*2.35f;
        localPose[0].translation.y-=.38f*(1-cosf(bend));
        for(int i=0;i<2;i++){
            int joints[]={a->thigh[i],a->shin[i],a->foot[i]};
            float angles[]={-bend,2*bend,-bend};
            for(int j=0;j<3;j++){
                Transform *leg=&localPose[joints[j]];
                leg->rotation=QuaternionMultiply(leg->rotation,Pitch(angles[j]));
            }
        }
        Transform *chest=&localPose[a->chest];
        chest->rotation=QuaternionMultiply(QuaternionFromEuler(load,0,-p->lean),chest->rotation);
        chest->translation.y+=.004f*ease*breath-load*.07f;
        for(int i=0;i<2;i++){
            if(!i && (p->carried || p->punch)) continue;
            Transform *arm=&localPose[a->upper[i]];
            float spread=load+fabsf(p->edgeBias)*.24f+.026f*ease*breath+fabsf(p->lean)*.62f+Clamp(-p->verticalSpeed*.035f,0,.32f);
            arm->rotation=QuaternionMultiply(QuaternionFromEuler(-load,0,(i?1:-1)*spread),arm->rotation);
        }
    }
}
