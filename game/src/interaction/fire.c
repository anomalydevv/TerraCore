#include "game_state.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>

static Vector3 Center(const Fire *f,const Terrain *t)
{
    return (Vector3){(f->x-t->ox+.5f)*BLOCK,(f->y+.5f)*BLOCK,(f->z-t->oz+.5f)*BLOCK};
}

bool IsBurning(const FireSystem *s,const Terrain *t,int x,int y,int z)
{
    for(int i=0;i<FIRE_LIMIT;i++){
        const Fire *f=s->slots+i;
        if((f->stage==FUSE || f->stage==FLAME) && f->x==x+t->ox && f->y==y && f->z==z+t->oz) return true;
    }
    return false;
}

static bool Exposed(const Terrain *t,int x,int y,int z,Vector3 n)
{
    x+=n.x; y+=n.y; z+=n.z;
    return y>=0 && !BlockAt(t,x,y,z) && !WaterAt(t,x,y,z);
}

static Vector3 FaceAxis(Vector3 n)
{
    return n.x?(Vector3){0,0,1}:(Vector3){1,0,0};
}

static const Fire *OnFace(const FireSystem *s,int x,int y,int z,Vector3 normal)
{
    for(int i=0;i<FIRE_LIMIT;i++){
        const Fire *f=&s->slots[i];
        if(f->stage==FLAME && f->x==x && f->y==y && f->z==z &&
           Vector3DotProduct(normal,f->normal)==1) return f;
    }
    return NULL;
}

static bool StartFire(FireSystem *s,const Terrain *t,int x,int y,int z,Vector3 normal,int depth)
{
    int id=BlockAt(t,x,y,z);
    if(!id || Vector3LengthSqr(normal)!=1) return false;
    bool tnt=id==t->blocks.id[TNT];
    if(tnt){
        if(IsBurning(s,t,x,y,z)) return false;
        normal=(Vector3){0,1,0};
    }else if(HasParts(t->blocks.byId[id].role) || !Exposed(t,x,y,z,normal) ||
             OnFace(s,x+t->ox,y,z+t->oz,normal)) return false;
    for(int i=0;i<FIRE_LIMIT;i++) if(!s->slots[i].stage){
        s->slots[i]=(Fire){x+t->ox,y,z+t->oz,tnt?FUSE:FLAME,0,depth,id,false,normal};
        return true;
    }
    return false;
}

bool IgniteFace(FireSystem *s,const Terrain *t,int x,int y,int z,Vector3 normal)
{
    return StartFire(s,t,x,y,z,normal,0);
}

bool Ignite(FireSystem *s,const Terrain *t,int x,int y,int z)
{
    return IgniteFace(s,t,x,y,z,(Vector3){0,1,0});
}

// Neighbors in the local plane are shared by propagation and rendering.
static Vector3 Neighbor(Vector3 normal,int i)
{
    Vector3 u=FaceAxis(normal);
    Vector3 axis=i<2?u:Vector3CrossProduct(u,normal);
    return Vector3Scale(axis,i%2?1:-1);
}

static void Spread(FireSystem *s,const Terrain *t,Fire *fire)
{
    fire->spread=true;
    for(int i=0;i<4;i++){
        Vector3 d=Neighbor(fire->normal,i);
        int x=fire->x-t->ox+d.x,y=fire->y+d.y,z=fire->z-t->oz+d.z;
        int id=BlockAt(t,x,y,z);
        if(id && t->blocks.byId[id].flammable)
            StartFire(s,t,x,y,z,fire->normal,fire->depth+1);
    }
}

static void Detonate(RelayGame *g,Fire *f)
{
    Terrain *t=&g->terrain;
    FireSystem *s=&g->mining.fire;
    int x=f->x-t->ox,z=f->z-t->oz;
    Vector3 center=Center(f,t);
    f->stage=BLAST;
    f->age=0;
    for(int a=-4;a<=4;a++) for(int b=-4;b<=4;b++) for(int c=-4;c<=4;c++){
        int u=x+a,v=f->y+b,w=z+c;
        int id=BlockAt(t,u,v,w),r=t->blocks.byId[id].role;
        if(!id || v<=0 || a*a+b*b+c*c>16) continue;
        float radius=(r==IRON_BLOCK || r==TITANIUM_BLOCK)?1.6f:
                     (r==STONE || r==MASONRY || r==ASHLAR)?2.95f:4.f;
        if(a*a+b*b+c*c>radius*radius) continue;
        // Paired furniture and storage keep their contents and both halves.
        if(SteamPart(r) || IsTable(r) || IsBed(r) || IsFixture(r) || r==KELP || r==FURNACE || (r==SHAFT && CellEdit(t,u,v,w) && CellEdit(t,u,v,w)->state)) continue;
        if(r==TNT && (a || b || c)){
            Ignite(s,t,u,v,w);
            continue;
        }
        EditBlock(&g->landscape,t,u,v,w,AIR);
    }
    if(f->y==0) EditBlock(&g->landscape,t,x,0,z,AIR);
    for(int i=0;i<g->items.used;i++){
        Drop *d=g->items.drops+i;
        Vector3 away=Vector3Subtract(d->pos,center);
        float strength=Clamp(1-Vector3Length(away)/4,0,1);
        if(!strength || d->onBelt) continue;
        d->sleeping=false;
        d->velocity=Vector3Scale(Vector3Normalize(away),strength*5);
        d->velocity.y=fmaxf(0,d->velocity.y)+strength*3;
    }
    float distance=Vector3Distance(g->player.position,center);
    float intensity=Clamp(1-distance/5.f,0,1);
    s->shake=fmaxf(s->shake,Clamp(1-distance/9,0,1));
    s->flash=fmaxf(s->flash,intensity);
    Vector3 away=Vector3Subtract(g->player.position,center);
    if(intensity>0 && !g->player.flying){
        Vector2 push=Vector2Scale(Vector2Normalize((Vector2){away.x,away.z}),7*intensity);
        g->player.knockback=push;
        g->player.verticalSpeed=fmaxf(g->player.verticalSpeed,4.6f*intensity);
        g->player.grounded=false;
    }
    if(!g->player.creative) g->player.health=fmaxf(.01f,g->player.health-.65f*intensity);
    Emit(&g->life.audio,&g->player,EXPLOSION,center,.83f,1);
}

void StepFire(RelayGame *g,float dt)
{
    FireSystem *s=&g->mining.fire;
    Terrain *t=&g->terrain;
    s->flash=fmaxf(0,s->flash-dt*4);
    s->shake=fmaxf(0,s->shake-dt*1.65f);
    bool changed=false;
    s->reload=fmaxf(0,s->reload-dt);
    for(int i=0;i<8;i++){
        if(s->rounds[i].life<=0) continue;
        Vector3 *p=&s->rounds[i].pos,*v=&s->rounds[i].velocity;
        p->x+=(s->rounds[i].ox-t->ox)*BLOCK;
        p->z+=(s->rounds[i].oz-t->oz)*BLOCK;
        s->rounds[i].ox=t->ox;
        s->rounds[i].oz=t->oz;
        // Short substeps prevent tunnelling through single-cell walls.
        for(float left=dt;left>0 && s->rounds[i].life>0;){
            float h=fminf(.006f,left);
            left-=h;
            s->rounds[i].life-=h;
            v->y-=7.4f*h;
            *p=Vector3Add(*p,Vector3Scale(*v,h));
            int x=floorf(p->x/BLOCK),y=floorf(p->y/BLOCK),z=floorf(p->z/BLOCK);
            if((unsigned)x>=SIDE || (unsigned)z>=SIDE || y<1){s->rounds[i].life=0; break;}
            if(y>=HEIGHT || (!BlockAt(t,x,y,z) && s->rounds[i].life>0)) continue;
            s->rounds[i].life=0;
            for(int k=0;k<FIRE_LIMIT;k++) if(!s->slots[k].stage){
                s->slots[k]=(Fire){.x=x+t->ox,.y=y,.z=z+t->oz};
                Detonate(g,s->slots+k);
                changed=true;
                break;
            }
        }
    }
    // Advance before spawning secondary fuses so all get three full seconds.
    for(int i=0;i<FIRE_LIMIT;i++) if(s->slots[i].stage) s->slots[i].age+=dt;
    for(int i=0;i<FIRE_LIMIT;i++){
        Fire *f=s->slots+i;
        if(!f->stage) continue;
        int id=BlockAt(t,f->x-t->ox,f->y,f->z-t->oz);
        if(f->stage==FUSE){
            if(id!=t->blocks.id[TNT] || WaterAt(t,f->x-t->ox,f->y+1,f->z-t->oz)) f->stage=COLD;
            else if(f->age>=3.f-.00001f){ Detonate(g,f); changed=true; }
        }else if(f->stage==FLAME){
            if(id!=f->base || !Exposed(t,f->x-t->ox,f->y,f->z-t->oz,f->normal) || f->age>=6) f->stage=COLD;
            else if(!f->spread && f->depth<2 && f->age>=1.35f) Spread(s,t,f);
        }else if(f->age>=2.6f) f->stage=COLD;
    }
    if(changed) FlushEdits(&g->landscape,t);
}

// Send the closest active light sources to the terrain shader.
void LightFire(const FireSystem *s,Landscape *scene,Vector3 eye,Vector3 hand,bool held)
{
    const Terrain *t=scene->terrain;
    Shader shader=scene->material.shader;
    int sources[FIRE_LIMIT+1+16],n=0;
    _Static_assert(sizeof sources<=sizeof scene->light.sources,"Light source capacity");
    if(held && hand.y>=0 && hand.y<HEIGHT*BLOCK)
        sources[n++]=((int)(hand.x/BLOCK)*SIDE+(int)(hand.z/BLOCK))*HEIGHT+(int)(hand.y/BLOCK);
    Vector4 lights[4]={0};
    float dist[4]={400,400,400,400};
    int count=0;
    for(int i=0;i<FIRE_LIMIT;i++){
        const Fire *f=s->slots+i;
        if(!f->stage) continue;
        Vector3 p=Center(f,t);
        p=Vector3Add(p,Vector3Scale(f->normal,.41f));
        int x=f->x-t->ox+f->normal.x,y=f->y+f->normal.y,z=f->z-t->oz+f->normal.z;
        if((unsigned)x<SIDE && (unsigned)z<SIDE && (unsigned)y<HEIGHT && (f->stage!=BLAST || f->age<.25f))
            sources[n++]=(x*SIDE+z)*HEIGHT+y;
        float power=f->stage==BLAST?2.6f*expf(-5*f->age):.78f+.09f*sinf(19*f->age+i);
        if(f->stage==FLAME) power*=Clamp((6-f->age)*1.6f,0,1);
        float d=Vector3DistanceSqr(eye,p);
        if(power<.04f || d>=dist[3]) continue;
        int k=3;
        while(k && d<dist[k-1]){ dist[k]=dist[k-1]; lights[k]=lights[k-1]; k--; }
        lights[k]=(Vector4){p.x,p.y,p.z,power};
        dist[k]=d;
        if(count<4) count++;
    }
    // Static pools already emit light. Sample the moving front in nearby columns.
    int ex=(int)floorf(eye.x/BLOCK),ey=(int)floorf(eye.y/BLOCK),ez=(int)floorf(eye.z/BLOCK);
    int limit=n+16;
    for(int x=ex-9;x<=ex+9 && n<limit;x++) for(int z=ez-9;z<=ez+9 && n<limit;z++){
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE || (x+z)%3) continue;
        for(int y=ey+7;y>=ey-9;y--){
            if((unsigned)y>=HEIGHT || !t->lava[x][z][y]) continue;
            sources[n++]=(x*SIDE+z)*HEIGHT+y;
            break;
        }
    }
    // Dense fires share the propagated field. Only the closest two need
    // individual occlusion rays in addition to that field.
    if(n>12 && count>2) count=2;
    SyncLighting(scene,sources,n);
    SetShaderValue(shader,GetShaderLocation(shader,"fireCount"),&count,SHADER_UNIFORM_INT);
    if(count) SetShaderValueV(shader,GetShaderLocation(shader,"fires[0]"),lights,SHADER_UNIFORM_VEC4,count);
}

static float Noise01(int i)
{
    unsigned h=(unsigned)i*2654435761u;
    h=(h^(h>>16))*2246822519u;
    return (h>>8)/16777216.f;
}

// Two neighbouring noise slices share a single bilinear texture fetch.
Texture2D FlameNoise(void)
{
    Color *pixels=MemAlloc(256*256*sizeof(Color));
    if(!pixels) return (Texture2D){0};
    for(int y=0;y<256;y++) for(int x=0;x<256;x++){
        int next=((y+17)&255)*256+((x+37)&255);
        pixels[y*256+x]=(Color){255*Noise01(y*256+x),255*Noise01(next),0,255};
    }
    Texture2D tex=LoadTextureFromImage((Image){pixels,256,256,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
    MemFree(pixels);
    SetTextureFilter(tex,TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex,TEXTURE_WRAP_REPEAT);
    return tex;
}

static void Puff(Camera3D cam,Texture2D tex,Vector3 p,float size,Color color)
{
    DrawBillboard(cam,tex,p,size,color);
}

static void Plume(Camera3D cam,Texture2D tex,Vector3 origin,float age,bool blast,int detail,bool sparks)
{
    // Buoyant smoke, then additive hot particles and ballistic sparks.
    if(!sparks) for(int i=0;i<(blast?46:detail);i++){
        float a=i*2.4f,r=Noise01(i+7);
        float t=blast?age/(1.4f+r):fmodf(age*.92f+r,1);
        if(t>=1) continue;
        float radius=blast?(1-expf(-6*age))*(.25f+r*1.1f):t*.13f;
        Vector3 p=Vector3Add(origin,(Vector3){cosf(a)*radius,t*(blast?2.8f:1.f)+.15f,sinf(a)*radius});
        int grey=blast?48+45*r:78;
        float opacity=blast?fminf(1,age*6)*(1-t)*.65f:.3f*(1-t);
        Puff(cam,tex,p,blast?.6f+1.9f*t:.2f+.33f*t,(Color){grey,grey-4,grey-7,255*opacity});
    }
    if(!sparks) return;
    if(blast && age<.62f){
        float hot=1-age/.62f;
        Puff(cam,tex,origin,3.8f,(Color){255,90,13,hot*100});
        for(int i=0;i<32;i++){
            float a=i*2.4f,r=Noise01(i+1);
            float t=age/.62f;
            float spread=r*1.5f*(1-expf(-9*age));
            Vector3 p=Vector3Add(origin,(Vector3){cosf(a)*spread,age*(.35f+2*r),sinf(a)*spread});
            float size=.35f+1.12f*hot;
            Puff(cam,tex,p,size,(Color){255,46+132*(1-t),10+63*(1-t),90*(1-t)});
        }
    }
    for(int i=0;i<(blast?100:detail+2);i++){
        float r=Noise01(i+71),a=i*2.4f;
        float t=blast?age:fmodf(age*(.75f+r*.68f)+Noise01(i+32),1);
        if(t>1) continue;
        float radius=blast?(1+r*6)*t:(.03f+.12f*r)*(1-.42f*t);
        if(!blast) a+=.68f*sinf(3*age+i)+t*2;
        Vector3 v={cosf(a)*radius,t*(blast?Noise01(i+5)*7-5*t:.38f+.48f*r),sinf(a)*radius};
        Vector3 p=Vector3Add(origin,v);
        Vector3 tail=blast?Vector3Scale(v,.07f):(Vector3){.008f*sinf(a),.017f,0};
        if(blast || detail>=8) DrawLine3D(p,Vector3Subtract(p,tail),(Color){255,178,49,255*(1-t)});
        Puff(cam,tex,p,blast?.072f:.021f,(Color){255,130,20,255*(1-t)});
    }
}

void DrawFire(const FireSystem *s,const Terrain *t,Camera3D cam)
{
    int visible[FIRE_LIMIT],count=0;
    Vector3 forward=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    float cone=cosf(atanf(tanf(cam.fovy*DEG2RAD*.5f)*hypotf(1,(float)GetScreenWidth()/GetScreenHeight())));
    for(int i=0;i<FIRE_LIMIT;i++){
        const Fire *f=s->slots+i;
        if(!f->stage) continue;
        Vector3 diff=Vector3Subtract(Center(f,t),cam.position);
        float d=Vector3Length(diff);
        if(d<=30 && Vector3DotProduct(diff,forward)+(f->stage==BLAST?8:1.65f)>=d*cone)
            visible[count++]=i;
    }
    if(!count) return;
    // Opaque fragments fly ahead of the smoke and fall under gravity.
    for(int k=0;k<count;k++){
        const Fire *f=s->slots+visible[k];
        if(f->stage!=BLAST || f->age>1.45f) continue;
        Vector3 p=Center(f,t);
        float age=f->age;
        for(int j=0;j<48;j++){
            float a=2.4f*j, speed=1+Noise01(j+17)*4.4f;
            float height=age*(1+Noise01(j+87)*6.4f-5*age);
            Vector3 q=Vector3Add(p,(Vector3){cosf(a)*speed*age,height,sinf(a)*speed*age});
            if(height<-.4f || BlockAt(t,q.x/BLOCK,q.y/BLOCK,q.z/BLOCK)) continue;
            float size=(.026f+.082f*Noise01(j+57))*(1-age*.5f);
            int warmth=125*expf(-age*5);
            DrawCube(q,size,size*.72f,size*.84f,(Color){87+warmth,62+warmth/2,46,255});
        }
    }
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    // Render in the face basis used to ignite and spread.
    Shader sh=s->flame;
    BeginShaderMode(sh);
    SetShaderValue(sh,GetShaderLocation(sh,"eye"),&cam.position,SHADER_UNIFORM_VEC3);
    int loc=GetShaderLocation(sh,"rootAge"),shape=GetShaderLocation(sh,"shape");
    int surface=GetShaderLocation(sh,"surface"),edges=GetShaderLocation(sh,"joins");
    int quality=GetShaderLocation(sh,"samples"),unit=7;
    SetShaderValue(sh,GetShaderLocation(sh,"noiseMap"),&unit,SHADER_UNIFORM_INT);
    rlActiveTextureSlot(unit);
    rlEnableTexture(s->noise.id);
    rlActiveTextureSlot(0);
    for(int k=0;k<count;k++){
        const Fire *f=s->slots+visible[k];
        if(f->stage!=FLAME && f->stage!=FUSE) continue;
        Vector3 p=Center(f,t);
        float distance=Vector3DistanceSqr(cam.position,p);
        int steps=distance>100?4:count>16?(distance<5?9:6):count>6?10:16;
        SetShaderValue(sh,quality,&steps,SHADER_UNIFORM_INT);
        Vector3 normal=f->normal;
        p=Vector3Add(p,Vector3Scale(normal,BLOCK*.5f));
        float joins[4]={0};
        if(f->stage==FLAME) for(int j=0;j<4;j++){
            Vector3 d=Neighbor(normal,j);
            const Fire *other=OnFace(s,f->x+d.x,f->y+d.y,f->z+d.z,normal);
            if(other) joins[j]=Clamp(fminf(other->age,6-other->age)*3,0,1);
        }
        SetShaderValue(sh,surface,&normal,SHADER_UNIFORM_VEC3);
        SetShaderValue(sh,edges,joins,SHADER_UNIFORM_VEC4);
        float size=f->stage==FUSE?.55f:1.f;
        float growth=Clamp(.24f+f->age*1.4f,0,1);
        float fade=f->stage==FUSE?1.f:Clamp((6-f->age)*1.6f,0,1);
        float seed=(unsigned)(f->x*31u+f->z*17u+f->y)%101;
        Vector4 root={p.x,p.y,p.z,f->age};
        Vector4 params={BLOCK*size,BLOCK*size*(normal.y>0?1.f:.58f),seed,fade*growth};
        SetShaderValue(sh,loc,&root,SHADER_UNIFORM_VEC4);
        SetShaderValue(sh,shape,&params,SHADER_UNIFORM_VEC4);
        p=Vector3Add(p,Vector3Scale(normal,params.y*.5f));
        DrawCube(p,normal.x?params.y:params.x,normal.y?params.y:params.x,normal.z?params.y:params.x,WHITE);
        rlDrawRenderBatchActive();
    }
    rlActiveTextureSlot(unit);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    EndShaderMode();
    // Group smoke and sparks into two passes instead of flushing per flame.
    for(int pass=0;pass<2;pass++){
      if(pass) BeginBlendMode(BLEND_ADDITIVE);
      for(int k=0;k<count;k++){
        int i=visible[k];
        const Fire *f=s->slots+i;
        Vector3 p=Center(f,t);
        float distance=Vector3DistanceSqr(cam.position,p);
        if(f->stage==FLAME && distance>144) continue;
        int detail=count>16 || distance>36 ? 2 : count>6 ? 5 : 9;
        if(!pass && f->stage==FUSE){
            float pulse=powf(.5f+.5f*cosf(f->age*(12+f->age*4)),3);
            DrawCube(p,.505f,.505f,.505f,(Color){255,210,130,42+108*pulse});
        }
        if(f->stage==BLAST) p.y+=.04f;
        else p=Vector3Add(p,Vector3Scale(f->normal,BLOCK*.54f));
        Plume(cam,s->sprite,p,f->stage==BLAST?f->age:f->age+Noise01(i)*7,f->stage==BLAST,detail,pass);
      }
      if(pass) EndBlendMode();
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

// The same volumetric flame as the workshop, rooted on the animated skeleton.
// These emitters cannot ignite blocks or consume world fire slots.
void DrawBurning(const RelayGame *g,Camera3D cam)
{
    const Player *p=&g->player;
    int emitters[NIGHT_LIMIT],total=0;
    for(int j=0;j<NIGHT_LIMIT;j++){
        const Hunter *mob=g->life.night.enemies+j;
        if(mob->hp>0 && mob->burning && Vector3DistanceSqr(mob->pos,cam.position)<36*36)
            emitters[total++]=j;
    }
    if(!p->burning && !total) return;
    const FireSystem *s=&g->mining.fire;
    int count=p->burning?(p->firstPerson?2:5):0;
    float time=fmod(GetTime(),512),heat=Clamp(p->burning/.86f,0,1);
    Shader sh=s->flame;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginShaderMode(sh);
    SetShaderValue(sh,GetShaderLocation(sh,"eye"),&cam.position,SHADER_UNIFORM_VEC3);
    int steps=9,unit=7;
    SetShaderValue(sh,GetShaderLocation(sh,"samples"),&steps,SHADER_UNIFORM_INT);
    SetShaderValue(sh,GetShaderLocation(sh,"noiseMap"),&unit,SHADER_UNIFORM_INT);
    SetShaderValue(sh,GetShaderLocation(sh,"surface"),(float[]){0,1,0},SHADER_UNIFORM_VEC3);
    SetShaderValue(sh,GetShaderLocation(sh,"joins"),(float[4]){0},SHADER_UNIFORM_VEC4);
    rlActiveTextureSlot(unit);
    rlEnableTexture(s->noise.id);
    rlActiveTextureSlot(0);
    for(int i=0;i<count+total*3;i++){
        bool mob=i>=count;
        Vector3 q;
        if(mob){
            int part=(i-count)%3;
            q=g->life.night.enemies[emitters[(i-count)/3]].pos;
            q.y+=.07f+.27f*part;
            q.x+=.075f*sinf(time*6+i);
            q.z+=.08f*cosf(time*5+i);
        }else q=g->avatar.heatPoints[i];
        float size=mob?.45f:(i==4?.43f:p->firstPerson?.095f:.196f)*(.66f+.34f*heat);
        float h=size*(1.22f+.14f*sinf(time*11+i));
        Vector4 root={q.x,q.y-.043f,q.z,time};
        Vector4 shape={size,h,i*19.f,mob?1:heat};
        SetShaderValue(sh,GetShaderLocation(sh,"rootAge"),&root,SHADER_UNIFORM_VEC4);
        SetShaderValue(sh,GetShaderLocation(sh,"shape"),&shape,SHADER_UNIFORM_VEC4);
        q.y=root.y+h*.5f;
        DrawCube(q,size,h,size,WHITE);
        rlDrawRenderBatchActive();
    }
    rlActiveTextureSlot(unit);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    EndShaderMode();
    if(p->burning && !p->firstPerson) for(int pass=0;pass<2;pass++){
        if(pass) BeginBlendMode(BLEND_ADDITIVE);
        Plume(cam,s->sprite,g->avatar.heatPoints[4],time,false,(int)(5*heat),pass);
        if(pass) EndBlendMode();
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}
