#include "game_state.h"
#include "workshop/machine_parts.h"
#include "raymath.h"
#include <stdlib.h>

static unsigned Mix(unsigned a)
{
    a^=a>>16; a*=0x7feb352du; a^=a>>15; a*=0x846ca68bu;
    return a^(a>>16);
}

static void Scan(Weather *w,const Terrain *t,int cx,int cz)
{
    w->cx=cx; w->cz=cz; w->ox=t->ox; w->oz=t->oz;
    w->scan=.55f; w->count=0; w->jungle=false;
    for(int i=-32;i<=32;i++) for(int j=-32;j<=32;j++){
        int x=cx+i,z=cz+j,roof=0;
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE) continue;
        for(int y=HEIGHT-1;y>0;y--){
            int id=t->cells[x][z][y];
            if(!id && (roof || !t->water[x][z][y])) continue;
            int r=t->blocks.byId[id].role;
            if(!roof && r!=FERN && !Flower(r)) roof=y+1;
            if((r==JUNGLE || r==CANOPY) && i*i+j*j<49) w->jungle=true;
            if(r!=FERN && r!=CORAL && r!=CANOPY &&
               !(r==OIL && y>=SEA_LEVEL && roof==y+1 && !Changed(t,x,y,z))) continue;
            unsigned seed=Mix((x+t->ox)*12747u+(z+t->oz)*9323u+t->seed);
            if(r==CANOPY && (seed%137 || roof!=y+1)) continue;
            if(w->count<1100) w->nearby[w->count++]=(Habitat){
                {(x+.5f)*BLOCK,(y+(r==OIL?1:.5f))*BLOCK,(z+.5f)*BLOCK},r,seed};
        }
        w->roof[i+32][j+32]=roof;
    }
}

// A poured source feeds a narrow falling stream and a three-cell film.
// Evaluate one layer per tick so interrupted flows recede from upstream.
static void OilFlow(RelayGame *g)
{
    Terrain *t=&g->terrain;
    int oil=t->blocks.id[OIL],budget=12;
    static const int dx[]={0,1,-1,0,0},dz[]={0,0,0,1,-1};
    for(int k=0;k<1024 && budget;k++) for(Change *e=t->changes[k];e && budget;e=e->next){
        if(e->id!=oil || e->state<1) continue;
        int x=e->x-t->ox,z=e->z-t->oz,y=e->y;
        if(x<1 || z<1 || x>=SIDE-1 || z>=SIDE-1 || y<=1) continue;
        if(e->state>1){
            bool fed=false;
            for(int i=0;i<5;i++){
                Change *a=CellEdit(t,x+dx[i],y+(!i),z+dz[i]);
                if(a && a->id==oil && a->state>0 && a->state<e->state){fed=true;break;}
            }
            if(!fed){if(EditBlock(&g->landscape,t,x,y,z,AIR)) budget--;continue;}
        }
        bool fall=!BlockAt(t,x,y-1,z) || BlockAt(t,x,y-1,z)==oil;
        if(e->state>=4 && !fall) continue;
        for(int i=fall?0:1;i<=(fall?0:4) && budget;i++){
            int u=x+dx[i],v=y-(!i),b=z+dz[i];
            if(BlockAt(t,u,v,b) || WaterAt(t,u,v,b) || LavaAt(t,u,v,b)) continue;
            if(EditBlock(&g->landscape,t,u,v,b,oil)){
                CellEdit(t,u,v,b)->state=e->state+(i?1:.01f);
                budget--;
            }
        }
    }
    if(budget!=12 && g->landscape.material.shader.id) FlushEdits(&g->landscape,t);
}

void StepWeather(RelayGame *g,float dt)
{
    Weather *w=&g->weather;
    Terrain *t=&g->terrain;
    int x=floorf(g->player.position.x/BLOCK),z=floorf(g->player.position.z/BLOCK);
    w->clock+=dt;
    if((w->oilTick-=dt)<=0){w->oilTick=.28f; OilFlow(g);}
    if((w->scan-=dt)<=0 || abs(x-w->cx)>3 || abs(z-w->cz)>3 || t->ox!=w->ox || t->oz!=w->oz)
        Scan(w,t,x,z);
    if(w->manual) w->level=w->manual-1;
    else if(!w->jungle){w->level=0;w->duration=0;}
    else if((w->duration-=dt)<=0){
        w->level=GetRandomValue(0,4);
        if(w->level>3) w->level=2;
        w->duration=GetRandomValue(18,54);
    }
    w->intensity+=Clamp(w->level-w->intensity,-dt*.85f,dt*.85f);
    if(IsMusicValid(w->rain)){
        bool indoors=w->roof[x-w->cx+32][z-w->cz+32]*BLOCK>g->player.position.y+1;
        SetMusicVolume(w->rain,w->intensity*(indoors?.055f:.26f));
        UpdateMusicStream(w->rain);
    }
}

static void Wildlife(const Landscape *s,Vector3 p,float yaw,float time,bool bird)
{
    float size=bird?.46f:.72f;
    Quaternion q=QuaternionFromEuler(0,yaw,0);
    DrawModelEx(s->foundry[bird?TOUCAN:REEF_RAY],p,(Vector3){0,1,0},yaw*RAD2DEG,(Vector3){size,size,size},WHITE);
    for(int side=-1;side<=1;side+=2){
        Vector3 root=Vector3Add(p,Vector3RotateByQuaternion((Vector3){side*.16f*size,0,0},q));
        Quaternion rot=QuaternionMultiply(q,QuaternionMultiply(QuaternionFromEuler(0,side<0?PI:0,0),
            QuaternionFromEuler(0,0,sinf(time*(bird?12:3))*(bird?.89f:.42f))));
        Vector3 axis; float angle;
        QuaternionToAxisAngle(rot,&axis,&angle);
        DrawModelEx(s->foundry[bird?FLIGHT_WING:RAY_FIN],root,axis,angle*RAD2DEG,(Vector3){size,size,size},WHITE);
    }
}

static void Spout(Vector3 p,float time)
{
    float h=.45f+2.5f*powf(.5f+.5f*sinf(time*1.54f),2);
    Vector3 tip=Vector3Add(p,(Vector3){.06f*sinf(9*time),h,0});
    DrawCylinderEx(p,tip,.174f,.054f,9,(Color){34,26,41,255});
    for(int i=0;i<85;i++){
        float a=i*2.4f,u=fmodf(.83f*time+i*.618f,1),r=u*(.28f+.15f*(i%6));
        Vector3 q={p.x+r*cosf(a),p.y+4*h*u*(1-u),p.z+r*sinf(a)};
        DrawCube(q,.044f,.103f,.044f,i%6?(Color){21,17,28,255}:(Color){77,72,101,255});
    }
}

void DrawHabitat(const RelayGame *g,Camera3D cam)
{
    const Weather *w=&g->weather;
    const Landscape *s=&g->landscape;
    Vector3 view=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    for(int i=0;i<w->count;i++){
        Habitat a=w->nearby[i];
        Vector3 d=Vector3Subtract(a.p,cam.position);
        if(Vector3DotProduct(d,view)<-1 || Vector3LengthSqr(d)>245) continue;
        float time=w->clock+a.seed%200;
        if(a.role==OIL){Spout(a.p,time);continue;}
        bool bird=a.role==CANOPY;
        if(!bird){
            float scale=BLOCK*(.79f+.035f*(a.seed%9));
            Color tint=a.role==FERN?WHITE:(Color[]){{255,170,151,255},{180,220,255,255},WHITE}[a.seed%3];
            DrawModelEx(s->foundry[a.role==FERN?FERN_MODEL:CORAL_MODEL],a.p,(Vector3){0,1,0},a.seed%360,(Vector3){scale,scale,scale},tint);
            if(a.role==FERN) continue;
            if(a.seed%4==0){
                Vector3 b=a.p;b.y+=fmodf(time*.28f,1.65f);b.x+=.05f*sinf(time*3);
                if(WaterAt(&g->terrain,b.x/BLOCK,b.y/BLOCK,b.z/BLOCK)) DrawSphereEx(b,.018f,3,5,Fade(SKYBLUE,.65f));
            }
            if(a.seed%13) continue;
        }
        float u=time*(bird?1.22f:.55f),radius=bird?1.85f:1.12f;
        Vector3 p={a.p.x+radius*sinf(u),a.p.y+.64f+.17f*sinf(u*3),a.p.z+radius*cosf(u)};
        int x=p.x/BLOCK,y=p.y/BLOCK,z=p.z/BLOCK;
        if(!BlockAt(&g->terrain,x,y,z) && (bird || WaterAt(&g->terrain,x,y,z)))
            Wildlife(s,p,u+PI/2,time,bird);
    }
}

void DrawRain(const RelayGame *g,Camera3D cam)
{
    const Weather *w=&g->weather;
    float f=w->intensity;
    if(f<=0) return;
    Vector3 view=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    int count=(int)(220*f+182*f*f);
    for(int i=0;i<count;i++){
        unsigned h=Mix(i+57);
        int x=(int)floorf(cam.position.x/BLOCK)+(int)(h%39)-19;
        int z=(int)floorf(cam.position.z/BLOCK)+(int)((h>>8)%39)-19;
        int u=x-w->cx+32,v=z-w->cz+32;
        if((unsigned)u>=65 || (unsigned)v>=65) continue;
        float bottom=w->roof[u][v]*BLOCK;
        float y=fmaxf(cam.position.y-5,bottom)+12*(1-fmodf(w->clock*(.8f+.16f*f+.04f*(i%5))+(h>>16)/65536.f,1));
        float phase=.001f*(h%997);
        float wind=(.014f*f*f)/(.14f+.09f*f);
        float offset=phase*BLOCK+(cam.position.y-y)*wind;
        float worldX=x*BLOCK+offset;
        int column=(int)floorf(worldX/BLOCK)-w->cx+32;
        if((unsigned)column>=65 || y<w->roof[column][v]*BLOCK) continue;
        Vector3 p={worldX,y,(z+.001f*(h%983))*BLOCK};
        if(Vector3DotProduct(view,Vector3Subtract(p,cam.position))<0) continue;
        DrawLine3D(p,Vector3Add(p,(Vector3){-.014f*f*f,.14f+.09f*f,.018f}),Fade((Color){185,214,255,255},.21f+.055f*f));
        if(y-bottom<.49f) DrawLine3D((Vector3){p.x-.048f,bottom+.025f,p.z},(Vector3){p.x+.048f,bottom+.062f,p.z},Fade(WHITE,.59f));
    }
}
