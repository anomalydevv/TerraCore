#include "ecology/life.h"
#include "inventory/craft.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const float sizes[]={.99f,.625f,.69f,.31f};
static float Rand(void){return GetRandomValue(0,10000)*.0001f;}

static float FloorAt(const Terrain *t,Vector3 v)
{
    int x=floorf(v.x/BLOCK),z=floorf(v.z/BLOCK);
    int h=HEIGHT;
    while(h>0 && !BlockAt(t,x,h-1,z)) h--;
    if(!h || BlockAt(t,x,h-1,z)!=t->blocks.id[GRASS]) return -1;
    return h*BLOCK;
}

// One sample per square metre. Flood fill excludes water, rock and cliffs.
// Count each connected pasture separately, even across chunk boundaries.
static void Survey(Pasture *map,const Terrain *t)
{
    unsigned char height[HAB*HAB];
    unsigned short queue[HAB*HAB];
    memset(map,0,sizeof *map);
    int id=0;
    for(int i=0;i<HAB*HAB;i++){
        int x=i/HAB*2,z=i%HAB*2;
        int y=HEIGHT;
        while(y && !t->cells[x][z][y-1]) y--;
        height[i]=y && t->cells[x][z][y-1]==t->blocks.id[GRASS] && !WaterAt(t,x,y,z)?y:0;
    }
    for(int i=0;i<HAB*HAB;i++){
        if(!height[i] || map->region[i]) continue;
        int n=1;
        queue[0]=i;
        map->region[i]=++id;
        for(int k=0;k<n;k++){
            int v=queue[k];
            int near[]={v-HAB,v+HAB,v%HAB?v-1:-1,v%HAB<HAB-1?v+1:-1};
            for(int d=0;d<4;d++){
                int j=near[d];
                if((unsigned)j>=HAB*HAB || !height[j] || map->region[j] || abs(height[j]-height[v])>2) continue;
                // A narrow channel must not connect two islands.
                int x=v/HAB+j/HAB,z=v%HAB+j%HAB;
                int h=(height[j]+height[v])/2;
                if(WaterAt(t,x,h,z) || WaterAt(t,x,h-1,z) || !BlockAt(t,x,h-2,z)) continue;
                map->region[j]=id;
                queue[n++]=j;
            }
        }
        map->area[id]=n;
    }
}

static int Region(const Pasture *map,Vector3 p)
{
    int x=(int)floorf(p.x),z=(int)floorf(p.z);
    return (unsigned)x<HAB && (unsigned)z<HAB ? map->region[x*HAB+z]:0;
}

static void Populate(Life *l,const Terrain *t,Vector3 origin,int i)
{
    Animal *a=l->animals+i;
    *a=(Animal){.rest=5+Rand()*9};
    static const int minimum[]={250,120,155,32};
    for(int attempt=0;attempt<14;attempt++){
        float angle=Rand()*2*PI,radius=10+Rand()*19;
        Vector3 pt=Vector3Add(origin,(Vector3){sinf(angle)*radius,0,-cosf(angle)*radius});
        int region=Region(&l->pasture,pt),area=l->pasture.area[region];
        if(area<32) continue;
        int count=0,type=area<120?3:i%4;
        float closest=1e6f;
        for(int j=0;j<HERD;j++){
            const Animal *other=l->animals+j;
            if(other->hp<=0 || Region(&l->pasture,other->pos)!=region) continue;
            count++;
            float d=hypotf(pt.x-other->pos.x,pt.z-other->pos.z);
            if(d<closest){
                closest=d;
                if(d<6) type=other->type;
            }
        }
        int limit=1+area/195;
        if(count>=limit || closest<2.2f || area<minimum[type]) continue;
        pt.y=FloorAt(t,pt);
        float scale=sizes[type];
        if(pt.y<0 || Submerged(t,pt) || Occupied(t,pt,.39f*scale,scale)) continue;
        int support=0;
        for(int side=0;side<4;side++){
            Vector3 at=pt;
            at.x+=(side==0)-(side==1);
            at.z+=(side==2)-(side==3);
            float y=FloorAt(t,at);
            support+=y>=0 && fabsf(y-pt.y)<=BLOCK;
        }
        if(support<(type==3?2:3)) continue;
        *a=(Animal){.type=type,.pos=pt,.yaw=Rand()*2*PI,.wait=Rand()*3,.hp=1};
        return;
    }
}

void ResetLife(Life *l,const Terrain *t)
{
    l->populationReady=true;
    l->sleep=l->attack=l->notice=0;
    memset(l->night.enemies,0,sizeof l->night.enemies);
    l->night.arrival=4;
    memset(l->animals,0,sizeof l->animals);
    memset(l->shoals,0,sizeof l->shoals);
    Survey(&l->pasture,t);
    for(int i=0;i<NATURAL_HERD;i++) Populate(l,t,t->spawn,i);
    Player start={.terrain=t,.position=t->spawn};
    StepFish(l,&start,Vector3Zero(),0);
    l->daylight=Clamp(.5f+2.6f*sinf(2*PI*l->clock),0,1);
    l->voice=3;
    ResetAcoustics(&l->audio);
}

bool LoadLife(Life *l,const Terrain *t,Shader shader)
{
    for(int i=0;i<4;i++) for(int j=0;j<3;j++){
        char path[64];
        snprintf(path,sizeof path,"assets/gear/%s%d.glb",j==2?"hind":j?"leg":"animal",i);
        Model *model=j==2?&l->hind[i]:j?&l->leg[i]:&l->body[i];
        *model=LoadModel(path);
        if(!IsModelValid(*model)) return false;
        for(int k=0;k<model->materialCount;k++) model->materials[k].shader=shader;
    }
    if(!LoadNight(&l->night,shader)) return false;
    l->perch=LoadModel("assets/gear/perch.glb");
    l->fishShader=LoadShader("assets/shaders/perch.vs","assets/shaders/perch.fs");
    if(!IsModelValid(l->perch) || GetShaderLocation(l->fishShader,"phase")<0) return false;
    for(int i=0;i<l->perch.materialCount;i++) l->perch.materials[i].shader=l->fishShader;
    if(!l->populationReady) ResetLife(l,t);
    else{
        Survey(&l->pasture,t);
        l->daylight=Clamp(.5f+2.6f*sinf(2*PI*l->clock),0,1);
        l->voice=3;
        ResetAcoustics(&l->audio);
    }
    if(IsAudioDeviceReady()){
        const char *clips[]={"wind","birds","night","shelter"};
        for(int i=0;i<4;i++){
            Music m=LoadMusicStream(TextFormat("assets/audio/%s.wav",clips[i]));
            if(!IsMusicValid(m)) continue;
            m.looping=true;
            SetMusicVolume(m,0);
            PlayMusicStream(m);
            l->ambience[i]=m;
        }
        LoadAcoustics(&l->audio);
    }
    return true;
}

void FreeLife(Life *l)
{
    FreeAcoustics(&l->audio);
    FreeNight(&l->night);
    if(l->perch.meshes) UnloadModel(l->perch);
    if(l->fishShader.id) UnloadShader(l->fishShader);
    for(int i=0;i<4;i++){
        if(l->body[i].meshes) UnloadModel(l->body[i]);
        if(l->hind[i].meshes) UnloadModel(l->hind[i]);
        if(l->leg[i].meshes) UnloadModel(l->leg[i]);
        if(IsMusicValid(l->ambience[i])) UnloadMusicStream(l->ambience[i]);
    }
}

void StepLife(Life *l,const Player *p,Vector3 shift,float dt)
{
    l->notice=fmaxf(0,l->notice-dt);
    if(l->sleep>0){
        if(l->sleep>1 && l->sleep-dt<=1) l->clock=.065f;
        l->sleep=fmaxf(0,l->sleep-dt);
    }else l->clock=Wrap(l->clock+dt/540,0,1);
    l->daylight=Clamp(.5f+2.6f*sinf(2*PI*l->clock),0,1);
    l->voice-=dt; l->attack-=dt;
    StepAcoustics(&l->audio,l->ambience,p,l->daylight,dt);
    StepFish(l,p,shift,dt);
    if(shift.x || shift.z) l->pasture.stale=true;
    l->pasture.refresh-=dt;
    bool survey=!shift.x && !shift.z && (l->pasture.stale || l->pasture.refresh<=0);
    if(survey){
        Survey(&l->pasture,p->terrain);
        l->pasture.refresh=12;
    }
    int nearest=-1;
    float best=15;
    for(int i=0;i<HERD;i++){
        Animal *a=&l->animals[i];
        a->pos=Vector3Subtract(a->pos,shift);
        if(a->rest>0){a->rest-=dt;continue;}
        float dist=Vector3Distance(p->position,a->pos);
        if(a->hp<=0 || hypotf(p->position.x-a->pos.x,p->position.z-a->pos.z)>35 || Submerged(p->terrain,a->pos)){
            if(i>=NATURAL_HERD) a->hp=0;
            else if(!l->pasture.stale) Populate(l,p->terrain,p->position,i);
            continue;
        }
        if(dist<best && Rand()<.23f){nearest=i;best=dist;}
        a->hurt=fmaxf(0,a->hurt-dt);
        a->wait-=dt;
        a->startle=fmaxf(0,a->startle-dt);
        if(a->startle>0){
            a->yaw=atan2f(a->pos.x-p->position.x,a->pos.z-p->position.z);
            a->moving=true; a->wait=.6f;
        }else if(dist<1.35f){
            a->moving=false;
            a->wait=.6f;
        }else if(a->wait<=0){
            a->moving=!a->moving;
            a->yaw+=Rand()*2.8f-1.4f;
            a->wait=1+Rand()*3;
        }
        float scale=sizes[a->type];
        Vector3 next=a->pos;
        if(a->moving){
            float speed=a->startle>0?2:.46f;
            a->stride+=dt*speed*8;
            next.x+=sinf(a->yaw)*dt*speed;
            next.z+=cosf(a->yaw)*dt*speed;
        }
        if(Occupied(p->terrain,next,.29f*scale,.92f*scale)){
            next.y+=BLOCK;
            if(Occupied(p->terrain,next,.29f*scale,.92f*scale)){
                a->yaw+=1.7f;continue;
            }
        }
        if(Submerged(p->terrain,next)){ a->yaw+=PI; continue; }
        Vector3 below=next;below.y-=.56f;
        if(!Occupied(p->terrain,below,.29f*scale,.56f)){
            a->yaw+=PI;continue;
        }
        next.y-=dt*3;
        if(Occupied(p->terrain,next,.29f*scale,.92f*scale)) next.y=ceilf(next.y/BLOCK)*BLOCK;
        a->pos=next;
    }
    if(l->voice<=0 && nearest>=0){
        const Animal *a=l->animals+nearest;
        Emit(&l->audio,p,CALL_COW+a->type,Vector3Add(a->pos,(Vector3){0,.4f,0}),.46f,1);
        l->voice=5+Rand()*8;
    }
}

static void AnimalLoot(Animal *hit,Items *it,const Terrain *t)
{
    if(hit->hp<=0){
        hit->rest=45;
        SpawnDrop(it,53,Vector3Add(hit->pos,(Vector3){0,.25f,0}));
        if(hit->type==2){
            int n=GetRandomValue(1,3);
            for(int i=0;i<n;i++) SpawnDrop(it,t->blocks.id[WOOL],Vector3Add(hit->pos,(Vector3){.13f,.28f,0}));
        }
    }
}

static bool TouchBlade(Vector3 feet,Vector3 blade,float height){
    return fabsf(feet.x-blade.x)<.225f && fabsf(feet.z-blade.z)<.225f &&
           blade.y>feet.y-.085f && blade.y<feet.y+height;
}

void SawContact(Life *l,Items *it,const Terrain *t,Vector3 edge)
{
    for(int i=0;i<NIGHT_LIMIT;i++){
        Hunter *a=l->night.enemies+i;
        if(a->hp<=0 || a->hurt>0 || !TouchBlade(a->pos,edge,.92f)) continue;
        a->hp-=.19f;
        a->hurt=.28f;
        if(a->hp<=0){
            SpawnDrop(it,t->blocks.id[a->kind?FLINT:LUMP],a->pos);
            l->night.arrival=18;
        }
    }
    for(int i=0;i<HERD;i++){
        Animal *a=l->animals+i;
        if(a->hp<=0 || a->rest>0 || a->hurt>0 || !TouchBlade(a->pos,edge,.82f*sizes[a->type])) continue;
        a->hp-=.19f;
        a->hurt=.26f;
        a->startle=1;
        AnimalLoot(a,it,t);
    }
}

static bool Strike(Life *l,Items *it,const Player *p,Player *fighter,Vector3 start,Vector3 dir,float limit,bool strike)
{
    Animal *hit=NULL;
    for(int i=0;i<HERD;i++){
        Animal *a=&l->animals[i];
        if(a->rest>0 || a->hp<=0) continue;
        float size=sizes[a->type];
        if(Vector3Distance(a->pos,p->position)>2.25f+size) continue;
        Vector3 forward={sinf(a->yaw),0,cosf(a->yaw)};
        static const float headHeight[]={.64f,.5f,.63f,.59f};
        static const float headDepth[]={.794f,.73f,.69f,.59f};
        for(int part=0;part<3;part++){
            float depth=part==2?headDepth[a->type]:part==1?.245f:-.2f;
            Vector3 center=Vector3Add(a->pos,Vector3Scale(forward,depth*size));
            center.y+=size*(part==2?headHeight[a->type]:a->type==3?.4f:.51f);
            if(Vector3Distance(center,p->position)>2.25f) continue;
            RayCollision c=GetRayCollisionSphere((Ray){start,dir},center,(part==2?.205f:.323f)*size);
            if(c.hit && c.distance<limit){hit=a;limit=c.distance;}
        }
    }
    Hunter *enemy=NULL;
    Shoal *school=NULL;
    int fish=0;
    Vector3 eye=Vector3Add(p->position,(Vector3){0,.69f,0});
    if(fighter){
        for(int i=0;i<NIGHT_LIMIT;i++){
            Hunter *a=l->night.enemies+i;
            if(a->hp<=0 || a->fade<.5f) continue;
            for(int k=0;k<3;k++){
                Vector3 center=Vector3Add(a->pos,(Vector3){0,.2f+.29f*k,0});
                RayCollision c=GetRayCollisionSphere((Ray){start,dir},center,.216f);
                if(c.hit && c.distance<limit && Vector3Distance(eye,center)<2.1f){
                    enemy=a; limit=c.distance;
                }
            }
        }
        for(int i=0;i<SHOALS;i++) for(int j=0;j<l->shoals[i].count;j++){
            Fish *f=l->shoals[i].fish+j;
            if(Vector3DistanceSqr(f->pos,eye)>4.41f) continue;
            RayCollision c=GetRayCollisionSphere((Ray){start,dir},f->pos,f->size*.47f);
            if(c.hit && c.distance<limit){ school=l->shoals+i;fish=j;limit=c.distance; }
        }
    }
    if(!hit && !enemy && !school) return false;
    Vector3 point=Vector3Add(start,Vector3Scale(dir,limit));
    if(fighter && !OpenStrike(p->terrain,eye,point)) return false;
    if(school || enemy){
        if(!strike || l->attack>0) return true;
        l->impact=point;
        l->attack=.31f;
        fighter->hitTime=.16f;
        if(school){
            SpawnDrop(it,p->terrain->blocks.id[RAW_FISH],school->fish[fish].pos);
            school->fish[fish]=school->fish[--school->count];
            if(!school->count) school->delay=18;
            return true;
        }
        bool blade=ToolKind(p->carried)==3;
        bool timed=blade && fighter->chain>0 && fighter->chainTime>.40f && fighter->chainTime<.74f;
        fighter->precision=timed?.42f:0;
        if(timed) Emit(&l->audio,p,SWISH,point,.4f,1.45f);
        fighter->chain=blade?fighter->chain%3+1:0;
        fighter->chainTime=1.04f;
        bool counter=blade && fighter->parryTime>0 && enemy->stun>0;
        bool finish=fighter->chain==3 || counter;
        if(counter){
            fighter->parryTime=0;
            fighter->chain=3;
            Emit(&l->audio,p,STEP_METAL,point,.46f,1.26f);
        }
        enemy->hp-=(blade?.37f+.065f*Grade(p->carried):.19f)*(finish?1.65f:1)*(timed?1.22f:1);
        enemy->hurt=.19f;
        if(finish){ enemy->stun=fmaxf(enemy->stun,.65f); enemy->windup=0; }
        Vector3 away=Vector3Subtract(enemy->pos,p->position);
        away.y=0;
        Vector3 knock=Vector3Scale(Vector3Normalize(away),.085f);
        for(int i=0;i<(finish?5:1);i++){
            Vector3 next=Vector3Add(enemy->pos,knock);
            if(Occupied(p->terrain,next,.176f,.89f)) break;
            enemy->pos=next;
        }
        if(enemy->hp<=0){
            SpawnDrop(it,p->terrain->blocks.id[enemy->kind?FLINT:LUMP],enemy->pos);
            l->night.arrival=18;
        }
        return true;
    }
    if(strike && l->attack<=0){
        l->attack=.3f;
        l->impact=Vector3Add(start,Vector3Scale(dir,limit));
        hit->hurt=.18f;
        hit->startle=1;
        hit->hp-=ToolKind(p->carried)==3?.65f+.18f*Grade(p->carried):.25f;
        AnimalLoot(hit,it,p->terrain);
    }
    return true;
}

bool HitAnimal(Life *l,Items *it,const Player *p,Vector3 start,Vector3 dir,float limit,bool strike)
{
    return Strike(l,it,p,NULL,start,dir,limit,strike);
}

bool HitCreature(Life *l,Items *it,Player *p,Vector3 start,Vector3 dir,float limit,bool strike)
{
    return Strike(l,it,p,p,start,dir,limit,strike);
}

void ContactShadow(Vector3 pos,Matrix turn,float scale,float hop)
{
    pos.y+=.004f;
    Vector3 prev={0};
    for(int i=0;i<=20;i++){
        float angle=2*PI*i/20;
        Vector3 rim=Vector3Transform((Vector3){.35f*scale*cosf(angle),0,.63f*scale*sinf(angle)},turn);
        if(i) DrawTriangle3D(pos,Vector3Add(pos,rim),Vector3Add(pos,prev),
                             Fade(BLACK,.26f-.13f*hop));
        prev=rim;
    }
}

void DrawLife(const Life *l,const Landscape *scene,Camera3D camera)
{
    DrawFish(l,scene,camera);
    DrawNight(&l->night,scene,camera);
    Vector3 view=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    Shader shader=scene->gearShader;
    int tintLoc=GetShaderLocation(shader,"objectTint");
    for(int i=0;i<HERD;i++){
        const Animal *a=&l->animals[i];
        if(a->rest>0 || a->hp<=0) continue;
        if(Vector3DotProduct(Vector3Subtract(a->pos,camera.position),view)<-1.5f) continue;
        float scale=sizes[a->type];
        static const float hipHeight[]={.426f,.346f,.383f,.316f};
        static const float stance[]={.139f,.157f,.145f,.145f};
        bool rabbit=a->type==3;
        float gait=a->moving?sinf(a->stride):0;
        float hop=rabbit && a->moving ? .5f-.5f*cosf(a->stride*2) : 0;
        Vector3 root=a->pos;
        root.y+=scale*(rabbit?.29f*hop:.009f*gait*gait);
        float flash=a->hurt/.18f;
        Color tint=(Color){255,255-201*flash,255-206*flash,255};
        root.y+=.11f*scale*sinf(PI*flash);
        Matrix turn=MatrixRotateY(a->yaw);
        Vector3 light=ObjectTint(&scene->light,Vector3Add(root,(Vector3){0,.4f*scale,0}));
        SetShaderValue(shader,tintLoc,&light,SHADER_UNIFORM_VEC3);
        ContactShadow(a->pos,turn,scale,hop);
        Vector3 size={scale,scale,scale};
        DrawModelEx(l->body[a->type],root,(Vector3){0,1,0},a->yaw*RAD2DEG,size,tint);
        for(int k=0;k<4;k++){
            bool rear=k<2;
            float width=stance[a->type];
            Vector3 local={k&1?width:-width,hipHeight[a->type],rear?(rabbit?-.231f:-.31f):.335f};
            Vector3 hip=Vector3Add(root,Vector3Transform(Vector3Scale(local,scale),turn));
            float swing=gait*(k==0||k==3?.36f:-.36f);
            if(rabbit) swing=hop*(rear?.56f:-.38f)*sinf(2*a->stride);
            Quaternion q=QuaternionMultiply(QuaternionFromEuler(0,a->yaw,0),QuaternionFromEuler(swing,0,0));
            Vector3 axis; float angle;
            QuaternionToAxisAngle(q,&axis,&angle);
            DrawModelEx(rear?l->hind[a->type]:l->leg[a->type],hip,axis,angle*RAD2DEG,size,tint);
        }
    }
}
