#include "avatar/avatar.h"
#include "raymath.h"
#include <stddef.h>
#include "inventory/craft.h"
#include "workshop/machines.h"

// Identify the head by joint weights so reordering meshes is safe.
static bool ClassifyMeshes(Avatar *c)
{
    int hidden = 0;
    c->hideInFirstPerson = MemAlloc(c->asset.model.meshCount*sizeof(bool));
    if (!c->hideInFirstPerson) return false;
    for (int m = 0; m < c->asset.model.meshCount; m++) {
        Mesh mesh = c->asset.model.meshes[m];
        bool head = false, body = false;
        for (int i = 0; i < mesh.vertexCount*4; i++) {
            int joint = mesh.boneIds[i];
            if (mesh.boneWeights[i] <= 0) continue;
            if (c->rig.head[joint]) head = true;
            else body = true;
        }
        if (head == body) return false;
        c->hideInFirstPerson[m] = head;
        hidden += head;
    }
    return hidden > 0 && hidden < c->asset.model.meshCount;
}

// The imported bind pose has spread arms. Measure the skinned standing pose.
static Vector3 StandingScale(Avatar *c)
{
    Model model=c->asset.model;
    Transform pose[ENGINE_MAX_BONES];
    Player p=NewPlayer();
    ViewRig view=NewViewRig();
    BuildAvatarPose(&c->rig,model.boneCount,&p,&view,pose);
    EngineApplyPose(&c->asset.skeleton,model,pose);
    Vector3 lo={100,100,100},hi={-100,-100,-100};
    for(int m=0;m<model.meshCount;m++){
        Mesh mesh=model.meshes[m];
        for(int i=0;i<mesh.vertexCount;i++){
            Vector3 v={mesh.vertices[3*i],mesh.vertices[3*i+1],mesh.vertices[3*i+2]},q={0};
            for(int j=4*i;j<4*i+4;j++){
                Vector3 skin=Vector3Transform(v,mesh.boneMatrices[mesh.boneIds[j]]);
                q=Vector3Add(q,Vector3Scale(skin,mesh.boneWeights[j]));
            }
            lo=Vector3Min(lo,q);
            hi=Vector3Max(hi,q);
        }
    }
    float sy=BODY_HEIGHT/(hi.y-lo.y);
    return (Vector3){BLOCK/(hi.x-lo.x),sy,sy};
}

bool LoadAvatar(Avatar *c)
{
    *c = (Avatar){0};
    if (!EngineLoadSkinnedModel(&c->asset, "assets/Avatar.glb",
                                "assets/shaders/avatar.vs", "assets/shaders/avatar.fs")) return false;
    if (!BindAvatarRig(&c->rig, &c->asset) || !ClassifyMeshes(c)) {
        FreeAvatar(c);
        return false;
    }
    c->scale=StandingScale(c);
    return true;
}

void DrawAvatar(Avatar *c, const Player *p, const ViewRig *view,const Landscape *scene)
{
    Transform pose[ENGINE_MAX_BONES];
    BuildAvatarPose(&c->rig, c->asset.model.boneCount, p, view, pose);
    EngineApplyPose(&c->asset.skeleton, c->asset.model, pose);
    // Scale around each palm so the grip point stays on the handle.
    if(p->firstPerson){
        Model body=c->asset.model;
        for(int i=0;i<2;i++){
            int joint=c->rig.hand[i];
            Transform bind=body.bindPose[joint];
            Vector3 pivot=Vector3Add(bind.translation,Vector3RotateByQuaternion((Vector3){0,.065f,0},bind.rotation));
            Matrix shrink=MatrixMultiply(MatrixScale(.86f,.86f,.86f),MatrixTranslate(pivot.x*.14f,pivot.y*.14f,pivot.z*.14f));
            Matrix skin=MatrixMultiply(shrink,body.meshes[0].boneMatrices[joint]);
            for(int j=0;j<body.meshCount;j++) body.meshes[j].boneMatrices[joint]=skin;
        }
    }
    Vector3 feet=VisualFeet(p);
    // Pivot the complete body around the hips, keeping the head just above
    // the surface when rising. The eye camera uses its own arm pose.
    float swim=p->firstPerson?0:p->swimWeight;
    float pitchDown=swim*Lerp(.12f+.48f*p->movement,1.47f,p->crawl);
    pitchDown-=swim*p->crawl*Clamp(p->verticalSpeed*.13f,-.42f,.42f);
    float hip=pose[0].translation.y*c->scale.y;
    float lift=swim*(.046f+.050f*p->crawl+.009f*cosf(4*PI*p->stroke));
    Matrix transform=MatrixScale(c->scale.x,c->scale.y,c->scale.z);
    if(swim>.001f){
        transform=MatrixMultiply(transform,MatrixTranslate(0,-hip,0));
        transform=MatrixMultiply(transform,MatrixRotateX(pitchDown));
        transform=MatrixMultiply(transform,MatrixTranslate(0,hip+lift,0));
    }
    transform=MatrixMultiply(transform,MatrixRotateY(PI-p->heading));
    transform=MatrixMultiply(transform,MatrixTranslate(feet.x,feet.y,feet.z));
    EngineDrawSkinnedModel(&c->asset, transform, p->firstPerson ? c->hideInFirstPerson : NULL);
    Model model=c->asset.model;
    if(p->burning>0){
        int joints[]={c->rig.hand[0],c->rig.hand[1],c->rig.shin[0],c->rig.shin[1],c->rig.chest};
        for(int i=0;i<5;i++){
            int joint=joints[i];
            Vector3 pt=Vector3Transform(model.bindPose[joint].translation,model.meshes[0].boneMatrices[joint]);
            c->heatPoints[i]=Vector3Transform(pt,transform);
        }
    }
    for(int i=0;i<4;i++) if(p->armor[i] && !(i==0 && p->firstPerson)){
        for(int side=0;side<(i<2?1:2);side++){
            int joint=i==0?c->rig.headJoint:i==1?c->rig.chest:i==2?c->rig.shin[side]:c->rig.foot[side];
            Vector3 center=model.bindPose[joint].translation;
            if(i==0) center.y+=.36f;
            if(i==1) center.y+=.132f;
            if(i==2) center.y-=.041f;
            if(i==3){center.y-=.004f;center.z+=.04f;}
            center=Vector3Transform(center,model.meshes[0].boneMatrices[joint]);
            center=Vector3Transform(center,transform);
            Quaternion gear=QuaternionFromEuler(0,PI-p->heading,0);
            {
                // Follow the head, shoulders and kicking legs independently.
                Quaternion skin=QuaternionFromMatrix(model.meshes[0].boneMatrices[joint]);
                Quaternion jointTurn=QuaternionNormalize(skin);
                Quaternion bodyTurn=QuaternionMultiply(QuaternionFromEuler(pitchDown,0,0),jointTurn);
                gear=QuaternionMultiply(gear,bodyTurn);
            }
            Vector3 axis; float angle;
            QuaternionToAxisAngle(gear,&axis,&angle);
            DrawModelEx(scene->gear[p->armor[i]],center,axis,angle*RAD2DEG,(Vector3){.92f,1,1},WHITE);
        }
    }
    if(p->leftItem || p->lifted){
        Vector3 hands[2];
        for(int i=0;i<2;i++){
            int bone=c->rig.hand[i];
            Transform bind=model.bindPose[bone];
            Vector3 grip=Vector3Add(bind.translation,Vector3RotateByQuaternion((Vector3){0,.08f,0},bind.rotation));
            hands[i]=Vector3Transform(Vector3Transform(grip,model.meshes[0].boneMatrices[bone]),transform);
        }
        Quaternion turn=QuaternionFromEuler(0,-p->heading,0);
        if(p->lifted){
            Vector3 middle=Vector3Lerp(hands[0],hands[1],.5f);
            middle.y+=.035f;
            DrawItemBlock(scene,p->terrain->blocks.byId+p->lifted,middle,turn,.161f,-1);
            return;
        }
        Vector3 point=hands[1];point.y+=.085f;
        if(p->leftItem<55 && scene->gear[p->leftItem].meshCount)
            DrawModelEx(scene->gear[p->leftItem],point,(Vector3){0,1,0},-p->heading*RAD2DEG,(Vector3){.68f,.68f,.68f},WHITE);
        else DrawItemBlock(scene,p->terrain->blocks.byId+p->leftItem,point,turn,.063f,-1);
    }
    int kind=ToolKind(p->carried);
    bool tool=kind || p->carried==STICK;
    if(tool || (p->carried && !p->punch && p->guard<.15f)){
        int hand=c->rig.hand[0];
        Transform bind=model.bindPose[hand];
        Vector3 palm=Vector3Add(bind.translation,Vector3RotateByQuaternion((Vector3){0,tool?.065f:.082f,0},bind.rotation));
        Vector3 point=Vector3Transform(palm,model.meshes[0].boneMatrices[hand]);
        point=Vector3Transform(point,transform);
        float pitch=p->firstPerson ? Clamp(view->pitch,-.68f,.94f) : 0;
        Quaternion turn=QuaternionFromEuler(-pitch+.18f,-p->heading-.39f,.045f*sinf(2*PI*p->stepPhase)*p->movement);
        if((p->carried>=9 && p->carried<=19) || (p->carried>=27 && p->carried<=54)){
            Quaternion grip=tool?GripRotation(p,view):turn;
            if(kind==3 && p->toss>0){
                float u=1-p->toss/.62f;
                // Follow a ballistic arc around the blade's centre of mass.
                Vector3 pivot={0,.135f,0};
                point=Vector3Add(point,Vector3RotateByQuaternion(pivot,grip));
                grip=QuaternionMultiply(grip,QuaternionFromEuler(u*2*PI,0,0));
                point=Vector3Subtract(point,Vector3RotateByQuaternion(pivot,grip));
                point.y+=(p->firstPerson?.21f:.44f)*4*u*(1-u);
            }
            if(!tool) point.y+=.09f;
            else if(kind!=3){
                // Choke down on the handle when the wrist folds toward the forearm.
                float down=Clamp((-pitch-.35f)/.33f,0,1);
                float shift=.012f+.032f*down;
                point=Vector3Add(point,Vector3RotateByQuaternion((Vector3){0,shift,0},grip));
            }
            float size=kind==2?(p->firstPerson?.745f:.81f):kind==1?.79f:.75f;
            Vector3 axis; float angle;
            QuaternionToAxisAngle(grip,&axis,&angle);
            DrawModelEx(scene->gear[p->carried],point,axis,angle*RAD2DEG,
                         (Vector3){size,size,size},WHITE);
            return;
        }
        if(p->carried==p->terrain->blocks.id[BENCH] || p->carried==p->terrain->blocks.id[BED]){
            Quaternion aim=QuaternionFromEuler(-pitch,-p->heading,0);
            point=Vector3Add(point,Vector3RotateByQuaternion((Vector3){-.006f,.095f,-.060f},aim));
            turn=QuaternionMultiply(aim,QuaternionFromEuler(-.19f,-.54f,0));
            DrawItemBlock(scene,&p->terrain->blocks.byId[p->carried],point,turn,.049f,-1);
            return;
        }
        if(p->carried==p->terrain->blocks.id[SHEARS]){
            point.y+=.076f;
            DrawShears(scene,point,turn,.265f,p->snipping);return;
        }
        if(p->carried==p->terrain->blocks.id[LAUNCHER]){
            point.y+=.065f;
            DrawItemBlock(scene,&p->terrain->blocks.byId[p->carried],point,
                QuaternionFromEuler(pitch,PI-p->heading,0),.144f,-1);
            return;
        }
        bool striker=p->carried==p->terrain->blocks.id[LIGHTER];
        if(p->carried==p->terrain->blocks.id[BUCKET] || p->carried==p->terrain->blocks.id[WATER_BUCKET] || p->carried==p->terrain->blocks.id[LAVA_BUCKET]){
            Quaternion upright=QuaternionFromEuler(0,-p->heading-.32f,.035f*sinf(2*PI*p->stepPhase));
            Vector3 offset=p->firstPerson?(Vector3){.019f,.0f,-.102f}:(Vector3){.028f,-.06f,-.025f};
            point=Vector3Add(point,Vector3RotateByQuaternion(offset,turn));
            DrawItemBlock(scene,&p->terrain->blocks.byId[p->carried],point,upright,.089f,-1);
            return;
        }
        point=Vector3Add(point,Vector3RotateByQuaternion((Vector3){0,striker?.063f:.112f,-.038f},turn));
        DrawItemBlock(scene,&p->terrain->blocks.byId[p->carried],point,turn,.062f,-1);
    }
}

void FreeAvatar(Avatar *c)
{
    MemFree(c->hideInFirstPerson);
    EngineUnloadSkinnedModel(&c->asset);
    *c = (Avatar){0};
}
