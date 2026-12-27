#include "workshop/machines.h"
#include "inventory/craft.h"
#include "raymath.h"
#include "rlgl.h"
#include <string.h>

#include "workshop/machine_parts.h"

static Color Tint(const Landscape *s,Vector3 pos)
{
    if(!s->light.flicker) return WHITE;
    const Terrain *t=s->terrain;
    int id=BlockAt(t,pos.x/BLOCK,pos.y/BLOCK,pos.z/BLOCK);
    int role=t->blocks.byId[id].role;
    Vector3 light=ObjectTint(&s->light,pos);
    if(id && !Flower(role) && role!=KELP && !CavePart(role)){
        // A solid cell has no interior sample. Read only adjacent air.
        for(int d=0;d<6;d++){
            Vector3 step={d<2?BLOCK:0,d/2==1?BLOCK:0,d/2==2?BLOCK:0};
            Vector3 q=Vector3Add(pos,Vector3Scale(step,d%2?-1:1));
            light=Vector3Max(light,ObjectTint(&s->light,q));
        }
    }
    return (Color){255*light.x,255*light.y,255*light.z,255};
}

static Quaternion Rotation(int axis,float angle);

static void PartDraw(const Landscape *s,int part,Vector3 p,Quaternion q,float scale,Color tint)
{
    Vector3 axis;
    float angle;
    QuaternionToAxisAngle(q,&axis,&angle);
    DrawModelEx(s->foundry[part],p,axis,angle*RAD2DEG,(Vector3){scale,scale,scale},tint);
}

// The same bearing and spindle meshes are used in-world and in the inventory.
static void Render(const Landscape *s,int role,Vector3 pos,Quaternion turn,float scale,Color tint)
{
    if(role!=GLASS && role!=CRANK) PartDraw(s,SPINDLE,pos,turn,scale,tint);
    int part;
    switch(role){
        case CRANK: part=HAND_CRANK; break;
        case COG: part=PINION; break;
        case LARGE_COG: part=GEAR; break;
        case WHEEL: part=WATER_WHEEL; break;
        case LARGE_WHEEL: part=BIG_WHEEL; break;
        case GLASS: part=WINDOW; break;
        default:return;
    }
    PartDraw(s,part,pos,turn,scale,tint);
}

static Vector3 Offset(Vector3 p,Quaternion q,float scale,float x,float y)
{
    return Vector3Add(p,Vector3RotateByQuaternion((Vector3){x*scale,y*scale,0},q));
}


static void Stretch(const Landscape *s,int part,Vector3 p,Quaternion q,float size,Vector3 dims,Color tint)
{
    Vector3 axis; float angle;
    QuaternionToAxisAngle(q,&axis,&angle);
    DrawModelEx(s->foundry[part],p,axis,angle*RAD2DEG,Vector3Scale(dims,size),tint);
}

static void Swing(const Landscape *s,int part,Vector3 p,Quaternion q,float size,Color tint,
                  Vector3 pivot,Quaternion hinge)
{
    Vector3 shift=Vector3Subtract(pivot,Vector3RotateByQuaternion(pivot,hinge));
    p=Vector3Add(p,Vector3RotateByQuaternion(Vector3Scale(shift,size),q));
    PartDraw(s,part,p,QuaternionMultiply(q,hinge),size,tint);
}

static void Fixture(const Landscape *s,int role,Vector3 p,Quaternion turn,float size,Color tint,float motion)
{
    if(Decorative(role)){
        PartDraw(s,CACTUS_MODEL+role-CACTUS,p,turn,size,tint);
        return;
    }
    float ease=motion*motion*(3-2*motion);
    switch(role){
    case DOOR:
        Swing(s,GATE,p,turn,size,tint,(Vector3){-.425f,0,0},QuaternionFromEuler(0,PI*.5f*ease,0));
        break;
    case DEPOT:
        PartDraw(s,DEPOT_MODEL,p,turn,size,tint);
        break;
    case CHEST:
        PartDraw(s,COFFER,p,turn,size,tint);
        Swing(s,LID,p,turn,size,tint,(Vector3){0,.105f,-.4f},QuaternionFromEuler(-1.48f*ease,0,0));
        break;
    case FUNNEL:
        PartDraw(s,INTAKE,p,turn,size,tint);
        Swing(s,FLAPS,p,turn,size,tint,(Vector3){0,.15f,-.22f},QuaternionFromEuler(.94f*sinf(motion*PI),0,0));
        break;
    case STALACTITE: turn=QuaternionMultiply(turn,QuaternionFromEuler(PI,0,0)); // fall through
    case STALAGMITE: PartDraw(s,SPIRE,p,turn,size,tint);break;
    case CALCITE: PartDraw(s,CRYSTALS,p,turn,size,tint);break;
    case GLOWCAP: PartDraw(s,MUSHROOMS,p,turn,size,WHITE);break;
    case KELP: PartDraw(s,FROND,p,turn,size,tint);break;
    case DRIED_KELP: PartDraw(s,DRY_ROLL,p,turn,size,tint);break;
    case WRENCH: PartDraw(s,SPANNER,p,QuaternionMultiply(turn,QuaternionFromEuler(0,0,-.51f)),size,tint);break;
    case BELT: PartDraw(s,LOOP,p,turn,size,tint);break;
    }
}

// Reuse the authored silhouettes in the existing sun pass. Only edits
// in the loaded region participate, and the pass is cached by terrain revision.
void DrawWorkshopShadows(const Landscape *s,Shader depth)
{
    const Terrain *t=s->terrain;
    for(int b=0;b<1024;b++) for(Change *e=t->changes[b];e;e=e->next){
        if(e->id<=0) continue;
        int r=t->blocks.byId[e->id].role;
        int x=e->x-t->ox,z=e->z-t->oz;
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE) continue;
        int part,angle=t->blocks.byId[e->id].axis;
        if(r==SAPLING) part=PINE_SHOOT;
        else if(r==CACTUS && BlockAt(t,x,e->y+1,z)==e->id) part=CACTUS_STEM;
        else if(Decorative(r)){part=CACTUS_MODEL+r-CACTUS;angle=(int)e->state;}
        else if(r==BASIN) part=BOWL_MODEL;
        else if(r==MIXER){part=MIX_CASE;angle=angle?0:1;}
        else if(r==DEPOT) part=DEPOT_MODEL;
        else if(r==CHEST) part=COFFER;
        else if(r==FUNNEL) part=INTAKE;
        else continue;
        Matrix local=MatrixMultiply(MatrixScale(BLOCK,BLOCK,BLOCK),MatrixRotateY(angle*PI*.5f));
        Matrix model=MatrixMultiply(local,MatrixTranslate((x+.5f)*BLOCK,(e->y+.5f)*BLOCK,(z+.5f)*BLOCK));
        DrawChunkVAO(s->foundry[part].meshes,depth,model,NULL);
        if(r==CHEST) DrawChunkVAO(s->foundry[LID].meshes,depth,model,NULL);
    }
}

static void BeltSection(const Landscape *s,const Machine *a,Vector3 p,Color tint)
{
    Quaternion fixed=Rotation(a->axis,0);
    if(a->role==SHAFT){
        Quaternion spin=Rotation(a->axis,a->angle);
        PartDraw(s,ROLLER,p,spin,BLOCK,tint);
        PartDraw(s,SPINDLE,p,spin,BLOCK,tint);
    }
    // A whole tile from each centre to its successor, including adjacent shafts.
    if(a->role==SHAFT && a->edit->state>32) return;
    float side=a->axis==0?-1:1;
    Vector3 mid=Offset(p,fixed,BLOCK,side*.5f,0);
    PartDraw(s,CANVAS,mid,fixed,BLOCK,tint);
    // Offset one repeating tread interval, independent of RPM sign.
    float phase=remainderf(-a->angle*.28f,.25f);
    PartDraw(s,CLEATS,Offset(mid,fixed,BLOCK,phase,0),fixed,BLOCK,tint);
}

static Vector3 UnitFace(int d)
{
    float sign=d%2?-1:1;
    return (Vector3){d/2==0?sign:0,d/2==1?sign:0,d/2==2?sign:0};
}

static void PumpModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,const Machine *a)
{
    Quaternion spin=a?QuaternionMultiply(q,QuaternionFromEuler(0,0,a->angle)):q;
    PartDraw(s,PUMP_BODY,p,q,size,tint);
    Color blades=a && !a->flowing?ColorTint(tint,(Color){165,185,199,255}):tint;
    PartDraw(s,PUMP_ROTOR,p,spin,size,blades);
    // Unplaced pumps show a straight line on the local X axis. Once
    // connected, the solver owns the two world faces, including elbows.
    bool connected=a && a->links;
    int in=connected?a->intake:1,out=connected?a->discharge:0;
    int ports=(1<<in)|(1<<out)|(connected?a->links:0);
    // A vertical shaft or downward-facing port needs the underside clear.
    if(!(ports&8) && (!a || a->axis!=1)) PartDraw(s,PUMP_FEET,p,q,size,tint);
    Vector3 shaft=p;
    float length=1;
    for(int d=0;d<6;d++) if(ports&(1<<d)){
        Quaternion face=Rotation(d/2+3*(d%2),0);
        if(!connected) face=QuaternionMultiply(q,face);
        int part=d==in?PUMP_INLET:d==out?PUMP_OUTLET:SOCKET_ARM;
        PartDraw(s,part,p,face,size,tint);
        // Retract only the end occupied by an axial pipe.
        if(connected && d/2==a->axis){
            length-=6.f/32;
            shaft=Vector3Subtract(shaft,Vector3Scale(UnitFace(d),size*3/32));
        }
    }
    Stretch(s,SPINDLE,shaft,spin,size,(Vector3){1,1,length},tint);
}

// Visit only shallow, nearby water. Never index every plant as a machine.
static void KelpBeds(const Landscape *s,Camera3D cam,Vector3 front)
{
    const Terrain *t=s->terrain;
    int cx=cam.position.x/BLOCK,cz=cam.position.z/BLOCK;
    float time=fmod(GetTime(),512);
    for(int x=cx-60;x<=cx+60;x++) for(int z=cz-60;z<=cz+60;z++){
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE || (x-cx)*(x-cx)+(z-cz)*(z-cz)>3600) continue;
        if((x-cx)*front.x+(z-cz)*front.z < -4 && fabsf(front.y)<.75f) continue;
        if(!memchr(t->cells[x][z],t->blocks.id[KELP],HEIGHT)) continue;
        for(int y=0;y<HEIGHT;y++) if(t->cells[x][z][y]==t->blocks.id[KELP]){
            int base=y;
            while(y+1<HEIGHT && t->cells[x][z][y+1]==t->blocks.id[KELP]) y++;
            float tall=y+1-base;
            Vector3 p={(x+.5f)*BLOCK,(base+.5f*tall)*BLOCK,(z+.5f)*BLOCK};
            float fade=Clamp((30-Vector3Distance(cam.position,p))*.30f,0,1);
            if(fade<.01f) continue;
            float phase=(x+t->ox)*1.17f+(z+t->oz)*2.71f;
            Quaternion q=QuaternionFromEuler(0,phase,.105f*sinf(time*1.52f+phase)/sqrtf(tall));
            p.y=base*BLOCK;
            p=Vector3Add(p,Vector3RotateByQuaternion((Vector3){0,.5f*BLOCK*fade*tall,0},q));
            Stretch(s,FROND,p,q,BLOCK*fade,(Vector3){1,tall,1},ColorTint(Tint(s,p),(Color){150,230,207,255}));
        }
    }
}

// Facing +Z, +X, -Z and -X as the face turns around the vertical axis.
static const int tankFaces[]={16,1,32,2};

static void Panes(const Landscape *s,Vector3 p,Quaternion q,float size,int links,Color tint)
{
    float top=links&4?.5f:.375f,low=links&8?-.5f:-.375f;
    p=Offset(p,q,size,0,(top+low)*.5f);
    for(int i=0;i<4;i++) if(!(links&tankFaces[i]))
        Stretch(s,TANK_WINDOW,p,QuaternionMultiply(q,QuaternionFromEuler(0,i*PI/2,0)),size,
                (Vector3){1,(top-low)/.75f,1},tint);
}

static void TankLiquid(const Landscape *s,Vector3 p,Quaternion q,float size,int links,float fill,Color tint)
{
    float low=links&8?-.5f:-.375f;
    float h=((links&4?.5f:.367f)-low)*Clamp(fill,0,1);
    if(h<=0) return;
    // Neighbours share a waterline. Keep only the exterior faces inset.
    float left=links&2?0:.024f,right=links&1?0:.024f;
    float back=links&32?0:.024f,front=links&16?0:.024f;
    Vector3 offset={(left-right)/2,low+h/2,(back-front)/2};
    Vector3 center=Vector3Add(p,Vector3RotateByQuaternion(Vector3Scale(offset,size),q));
    Vector3 axis;
    float angle;
    QuaternionToAxisAngle(q,&axis,&angle);
    Vector3 scale=Vector3Scale((Vector3){1-left-right,h,1-front-back},size);
    DrawModelEx(s->foundry[TANK_LIQUID],center,axis,angle*RAD2DEG,scale,tint);
}

static void Assembly(const Landscape *s,int role,Vector3 p,Quaternion q,float size,Color tint,
                     int links,float state,Quaternion spin,float stroke)
{
    if(role==TANK){
        if(!(links&12)) PartDraw(s,RESERVOIR,p,q,size,tint);
        else{
            if(!(links&4)) PartDraw(s,TANK_CAP,p,q,size,tint);
            if(!(links&8)) PartDraw(s,TANK_CAP,p,QuaternionMultiply(q,QuaternionFromEuler(PI,0,0)),size,tint);
        }
        if(!(links&4)) PartDraw(s,TANK_HATCH,p,q,size,tint);
        for(int i=0;i<4;i++){
            if(links&(tankFaces[i]|tankFaces[(i+3)%4])) continue;
            Quaternion corner=QuaternionMultiply(q,QuaternionFromEuler(0,i*PI/2,0));
            if(!(links&12)) PartDraw(s,TANK_CORNER,p,corner,size,tint);
            else Stretch(s,TANK_CORNER,p,corner,size,(Vector3){1,1.08f,1},tint);
        }
    }else if(role==PIPE){
        PartDraw(s,UNION_BODY,p,q,size,tint);
        if(!links) links=48;
        for(int d=0;d<6;d++) if(links&(1<<d))
            PartDraw(s,SOCKET_ARM,p,QuaternionMultiply(q,Rotation(d/2+3*(d%2),0)),size,tint);
    }else if(role==MOTOR){
        PartDraw(s,DYNAMO,p,q,size,tint);
        PartDraw(s,SPINDLE,p,spin,size,tint);
    }else if(role==PRESS){
        PartDraw(s,FRAME,p,q,size,tint);
        PartDraw(s,SPINDLE,p,spin,size,tint);
        // The work surface is 1.5 blocks below the drive axis. The die
        // rests at -21/32 and stops at -46.5/32, just above the sheet.
        PartDraw(s,RAM,Offset(p,q,size,0,-(25.5f/32)*stroke),q,size,tint);
        Vector3 bed=Offset(p,q,size,0,-1.44f);
        if(state>=3) PartDraw(s,state==3?COPPER_SHEET:STEEL_SHEET,bed,q,size*.62f,tint);
        else if(state>=1) PartDraw(s,BILLET,bed,q,size,state<2?ColorTint((Color){247,147,83,255},tint):tint);
    }else if(role==FURNACE){
        PartDraw(s,KILN_BODY,p,q,size,tint);
        if(state>0) PartDraw(s,EMBERS,p,q,size,WHITE);
    }else PartDraw(s,role==COPPER_PLATE?COPPER_SHEET:STEEL_SHEET,p,q,size,tint);
}

static void HeaterModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,float rpm,float angle)
{
    float hot=HeaterOutput(rpm)/HEATER_LIMIT;
    Color coil=ColorTint(tint,(Color){91,80,80,255});
    if(hot>0) coil=ColorLerp(coil,(Color){255,224,160,255},hot);
    PartDraw(s,HEATER_BODY,p,q,size,tint);
    PartDraw(s,HEATER_PLATE,p,q,size,coil);
    PartDraw(s,HEATER_AXLE,p,QuaternionMultiply(q,QuaternionFromEuler(0,0,angle)),size,tint);
}

static void BoilerModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,int links)
{
    for(int i=0;i<4;i++){
        if(links&tankFaces[i]) continue;
        Quaternion wall=QuaternionMultiply(q,QuaternionFromEuler(0,i*PI/2,0));
        PartDraw(s,BOILER_WALL,p,wall,size,tint);
    }
    if(!(links&4)) PartDraw(s,BOILER_CAP,p,q,size,tint);
    if(!(links&8)) PartDraw(s,BOILER_CAP,p,QuaternionMultiply(q,QuaternionFromEuler(PI,0,0)),size,tint);
}

// A 7-unit crank throws a 21-unit rod. The slider always stays on the
// cylinder centreline, even when the engine reverses or the network stalls.
static void SteamModel(const Landscape *s,Vector3 head,Quaternion q,float size,Color tint,float a)
{
    float x=7*cosf(a),y=7*sinf(a),down=sqrtf(21*21-x*x);
    PartDraw(s,STEAM_FRAME,head,q,size,tint);
    PartDraw(s,FLYWHEEL,head,QuaternionMultiply(q,QuaternionFromEuler(0,0,a)),size,tint);
    Vector3 pin=Offset(head,q,size,x/32,y/32);
    PartDraw(s,CONROD,pin,QuaternionMultiply(q,QuaternionFromEuler(0,0,-atan2f(x,down))),size,tint);
    PartDraw(s,CROSSHEAD,Offset(head,q,size,0,(y-down)/32),q,size,tint);
}

static Vector3 TorchMount(Vector3 p,Quaternion *q,float size,int axis)
{
    if(axis){
        Vector3 lean={TorchZ(axis),0,-TorchX(axis)};
        *q=QuaternionFromAxisAngle(lean,.51f);
        p.x-=TorchX(axis)*size*.253f;
        p.z-=TorchZ(axis)*size*.253f;
    }
    return p;
}

static void TorchModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,int axis)
{
    Quaternion up=q;
    p=TorchMount(p,&q,size,axis);
    PartDraw(s,TORCH_GRIP,p,q,size,tint);
    Vector3 tip=Offset(p,q,size,0,.17f);
    float t=(float)fmod(GetTime(),400)+p.x*3+p.z;
    float wave=sinf(11*t)+.46f*sinf(19*t);
    Quaternion sway=QuaternionMultiply(up,QuaternionFromEuler(.1f*sinf(7*t),t*.9f,.12f*wave));
    Stretch(s,TORCH_FLAME,tip,sway,size,(Vector3){1-.08f*wave,1+.13f*wave,1},WHITE);
}

static void SawModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,int axis,float angle)
{
    // Local +Y points out of the split throat. Local Z is the through shaft.
    if(axis<6) q=QuaternionMultiply(q,QuaternionFromEuler(0,0,(axis==0 || axis==5)?PI/2:-PI/2));
    PartDraw(s,SAW_CASE,p,q,size,tint);
    Quaternion spin=QuaternionMultiply(q,QuaternionFromEuler(0,0,angle));
    PartDraw(s,SPINDLE,p,spin,size,tint);
    PartDraw(s,SAW_BLADE,Offset(p,q,size,0,.255f),spin,size,tint);
}

static void MixerModel(const Landscape *s,Vector3 p,Quaternion q,float size,Color tint,float angle,float travel)
{
    float drop=.93f+.92f*travel*travel*(3-2*travel);
    Quaternion gear=QuaternionMultiply(q,QuaternionFromEuler(0,0,angle));
    Quaternion spin=QuaternionMultiply(q,QuaternionFromEuler(0,angle*2,0));
    PartDraw(s,MIX_CASE,p,q,size,tint);
    PartDraw(s,MIXER_WHEEL,p,gear,size,tint);
    PartDraw(s,SPINDLE,p,gear,size,tint);
    Stretch(s,SPINDLE,Offset(p,q,size,0,-.5f*drop-.1f),
        QuaternionMultiply(spin,Rotation(1,0)),size,(Vector3){.65f,.65f,drop-.32f},tint);
    PartDraw(s,BEATER,Offset(p,q,size,0,-drop),spin,size,tint);
}

static void Device(const Landscape *s,int r,Vector3 p,Quaternion q,float size,Color tint,bool on,float angle)
{
    if(Battery(r)){
        PartDraw(s,r==NANO?NANO_TUBE:ZINC_CELL,p,q,size,tint);
    }else if(r==FAN){
        PartDraw(s,WIND_CAGE,p,q,size,tint);
        PartDraw(s,WIND_ROTOR,p,QuaternionMultiply(q,QuaternionFromEuler(0,0,angle)),size,tint);
    }else if(r==COIL){
        PartDraw(s,ALTERNATOR,p,q,size,tint);
        PartDraw(s,SPINDLE,p,QuaternionMultiply(q,QuaternionFromEuler(0,0,angle)),size,tint);
    }else if(r==BREAKER){
        PartDraw(s,SWITCH_BASE,p,q,size,tint);
        PartDraw(s,TOGGLE_ARM,p,QuaternionMultiply(q,QuaternionFromEuler(on?-.58f:.58f,0,0)),size,tint);
    }else{
        PartDraw(s,LANTERN,p,q,size,tint);
        PartDraw(s,FROST_GLASS,p,q,size,on?(Color){255,221,137,255}:ColorTint(tint,(Color){98,112,131,255}));
        if(on) DrawSphereEx(p,.42f*size,6,10,Fade(GOLD,.28f));
    }
}

void DrawShears(const Landscape *s,Vector3 pos,Quaternion q,float size,float cut)
{
    float open=.19f-.31f*cut;
    for(int i=0;i<2;i++) PartDraw(s,SHEAR_A+i,pos,QuaternionMultiply(q,QuaternionFromEuler(0,0,i?-open:open)),size,Tint(s,pos));
}

void DrawMachineItem(const Landscape *s,int role,Vector3 pos,Quaternion turn,float half)
{
    if(role==FAN || Electric(role)){ Device(s,role,pos,turn,half*2,Tint(s,pos),false,0); return; }
    if(role==SHEARS){ DrawShears(s,pos,turn,half*2.1f,0);return; }
    if(role==WIRE || role==CABLE || role==FERN || role==CORAL){
        int part=role==WIRE?SPOOL:role==CABLE?LEAD:role==FERN?FERN_MODEL:CORAL_MODEL;
        PartDraw(s,part,pos,turn,half*2.22f,Tint(s,pos));return;
    }
    if(role==FILTER_LIST){
        PartDraw(s,FILTER_CARD,pos,turn,half*2.2f,Tint(s,pos));
        return;
    }
    if(role==MIXER || role==WHISK || role==BASIN){
        Color tint=Tint(s,pos);
        float size=half*(s->light.flicker?1.8f:2.8f);
        if(role==MIXER) MixerModel(s,Offset(pos,turn,size,0,.24f),turn,size*.67f,tint,0,0);
        else PartDraw(s,role==WHISK?BEATER:BOWL_MODEL,pos,turn,size,tint);
        return;
    }
    if(role==LAUNCHER || Flower(role) || (role>=DYE0 && role<=DYE5)){
        Color lit=Tint(s,pos);
        if(role==LAUNCHER) PartDraw(s,CANNON,pos,turn,half*2,lit);
        else if(Flower(role)){
            PartDraw(s,STALK,pos,turn,half*2,lit);
            PartDraw(s,PETALS,pos,turn,half*2,ColorTint(lit,PigmentColor((role-BLOOM0)%6)));
        }else{
            Vector3 axis;
            float angle;
            QuaternionToAxisAngle(turn,&axis,&angle);
            float size=half*(s->light.flicker?2.0f:3.55f);
            DrawModelEx(s->pigment,pos,axis,angle*RAD2DEG,(Vector3){size,size,size},ColorTint(lit,PigmentColor(role-DYE0)));
        }
        return;
    }
    if(IsEgg(role)){
        float scale=half*(s->light.flicker?2.5f:4.45f);
        if(role==RABBIT_EGG) scale*=.87f;
        PartDraw(s,EGG_BASE+role-ZOMBIE_EGG,pos,turn,scale,Tint(s,pos));
        return;
    }
    if(role==SAPLING || role==SAW){
        float size=half*(s->light.flicker?1.94f:3.05f);
        if(role==SAPLING) PartDraw(s,PINE_SHOOT,pos,turn,size,Tint(s,pos));
        else SawModel(s,pos,turn,size,Tint(s,pos),8,.16f);
        return;
    }
    if(role==PUMP){
        PumpModel(s,pos,turn,half*(s->light.flicker?1.85f:2.9f),Tint(s,pos),NULL);
        return;
    }
    if(role==HEATER){
        bool icon=!s->light.flicker;
        HeaterModel(s,pos,turn,half*(icon?3.15f:1.95f),Tint(s,pos),icon?HEATER_RATED_RPM:0,.32f);
        return;
    }
    if(role==BOILER || role==TORCH || SteamPart(role)){
        float size=half*(s->light.flicker?1.9f:3.1f);
        Color tint=Tint(s,pos);
        if(role==TORCH) TorchModel(s,pos,turn,size*1.28f,tint,0);
        else if(role==BOILER) BoilerModel(s,pos,turn,size*.93f,tint,0);
        else SteamModel(s,Offset(pos,turn,size,0,.315f),turn,size*.63f,tint,.5f);
        return;
    }
    if(Decorative(role) || CavePart(role) || IsFixture(role) || role==WRENCH || role==KELP || role==DRIED_KELP){
        if(role==FUNNEL) pos=Vector3Add(pos,Vector3RotateByQuaternion((Vector3){0,.1f*half,.8f*half},turn));
        if(role==KELP) pos=Offset(pos,turn,half,0,-.35f);
        float size=half*(s->light.flicker?2.1f:3.25f);
        Fixture(s,role,pos,turn,role==DOOR?size*.55f:size,Tint(s,pos),0);
        return;
    }
    if(role==TANK || role==PIPE || role==MOTOR || role==PRESS || role==FURNACE || role==IRON_PLATE || role==COPPER_PLATE){
        float size=half*(s->light.flicker?1.85f:2.85f);
        Color tint=Tint(s,pos);
        Assembly(s,role,pos,turn,size,tint,0,role==FURNACE,turn,0);
        if(role==TANK){
            // The inventory icon illustrates capacity. A carried block stays empty.
            if(!s->light.flicker) TankLiquid(s,pos,turn,size,0,.58f,tint);
            Panes(s,pos,turn,size,0,tint);
        }
        return;
    }
    float radius=role==CRANK?.49f:role==LARGE_WHEEL?1.5f:role==LARGE_COG?1:role==WHEEL?.65f:.55f;
    if(role==SHAFT) turn=QuaternionMultiply(turn,QuaternionFromEuler(-.86f,.68f,0));
    Render(s,role,pos,turn,half/radius*(s->light.flicker?1:1.74f),Tint(s,pos));
}

static Vector3 Center(BlockPos p){ return (Vector3){(p.x+.5f)*BLOCK,(p.y+.5f)*BLOCK,(p.z+.5f)*BLOCK}; }

static Quaternion Rotation(int axis,float angle)
{
    Quaternion q=axis%3==0?QuaternionFromEuler(0,PI/2,0):
                 axis%3==1?QuaternionFromEuler(-PI/2,0,0):QuaternionIdentity();
    q=QuaternionMultiply(q,QuaternionFromEuler(0,0,angle));
    if(axis>=3) q=QuaternionMultiply(q,QuaternionFromEuler(0,PI,0));
    return q;
}

static void Box(Vector3 p,float x,float y,float z,float w,float h,float d,Color c)
{
    DrawCube(Vector3Add(p,(Vector3){x*BLOCK,y*BLOCK,z*BLOCK}),w*BLOCK,h*BLOCK,d*BLOCK,c);
}

// The die approaches the bed over a one-block stroke. Use a soft footprint
// only on solid, level work surfaces and keep it inside the supporting cell.
static void PressShadow(const Landscape *s,BlockPos cell,Vector3 p,float stroke)
{
    const Terrain *t=s->terrain;
    if(!PressBed(t,cell)) return;
    int id=BlockAt(t,cell.x,cell.y-2,cell.z);
    if(HasParts(t->blocks.byId[id].role)) return;
    p.y-=1.5f*BLOCK-.002f;
    const Vector2 corners[]={{1,.68f},{.68f,1},{-.68f,1},{-1,.68f},
                             {-1,-.68f},{-.68f,-1},{.68f,-1},{1,-.68f}};
    float radius=BLOCK*(.495f-.064f*stroke);
    unsigned char alpha=(unsigned char)(60+99*stroke*stroke);
    rlBegin(RL_TRIANGLES);
    for(int i=0;i<8;i++){
        Vector2 a=corners[i],b=corners[(i+1)%8];
        rlColor4ub(31,20,18,alpha);
        rlVertex3f(p.x,p.y,p.z);
        rlColor4ub(31,20,18,0);
        rlVertex3f(p.x+b.x*radius,p.y,p.z+b.y*radius);
        rlVertex3f(p.x+a.x*radius,p.y,p.z+a.y*radius);
    }
    rlColor4ub(255,255,255,255);
    rlEnd();
}

static void Workshop(const Machine *a,const Kiln *kilns,const Landscape *s,Vector3 p)
{
    Color tint=Tint(s,p);
    if(a->role==FAN || Electric(a->role)){
        Device(s,a->role,p,(a->role==COIL || a->role==FAN)?Rotation(a->axis,0):QuaternionIdentity(),BLOCK,tint,
               a->role==BREAKER?a->edit->state:a->edit->powered,a->angle);
        return;
    }
    if(a->role==MIXER){
        MixerModel(s,p,Rotation(a->axis,0),BLOCK,tint,a->angle,a->motion);
        return;
    }
    if(a->role==BASIN){
        PartDraw(s,BOWL_MODEL,p,QuaternionIdentity(),BLOCK,tint);
        if(a->edit->state){
            Color liquid=a->edit->state==2?(Color){255,103,20,255}:ColorTint(tint,(Color){73,198,255,255});
            if(a->edit->state==1 && a->edit->storage && a->edit->storage[BOWL_DYE].count){
                int dye=s->terrain->blocks.byId[a->edit->storage[BOWL_DYE].id].role-DYE0;
                if((unsigned)dye<6) liquid=ColorTint(tint,PigmentColor(dye));
            }
            PartDraw(s,BOWL_SURFACE,p,QuaternionIdentity(),BLOCK,liquid);
            PartDraw(s,BOWL_SWIRL,p,QuaternionFromEuler(0,a->motion,0),BLOCK,liquid);
        }
        return;
    }
    if(a->role==SAW){SawModel(s,p,Rotation(a->axis%3,0),BLOCK,tint,a->axis,a->angle);return;}
    if(a->role==TORCH){ TorchModel(s,p,QuaternionIdentity(),BLOCK,tint,a->axis); return; }
    if(a->role==HEATER){
        HeaterModel(s,p,Rotation(a->axis,0),BLOCK,tint,a->rpm,a->angle);
        return;
    }
    if(a->role==BOILER){
        BoilerModel(s,p,QuaternionIdentity(),BLOCK,tint,a->links);
        return;
    }
    if(a->role==STEAM_ENGINE) return;
    if(a->role==STEAM_HEAD){ SteamModel(s,p,Rotation(a->axis,0),BLOCK,tint,a->angle); return; }
    if(Conveyor(a)){ BeltSection(s,a,p,tint); return; }
    if(IsFixture(a->role)){
        if(a->role==FUNNEL){
            Quaternion face=QuaternionFromEuler(0,a->axis*PI/2,0);
            int under=s->terrain->blocks.byId[BlockAt(s->terrain,a->pos.x,a->pos.y-1,a->pos.z)].role;
            if(under==BELT || (under==SHAFT && CellEdit(s->terrain,a->pos.x,a->pos.y-1,a->pos.z) &&
                CellEdit(s->terrain,a->pos.x,a->pos.y-1,a->pos.z)->state>0)){
                Vector3 support=Vector3RotateByQuaternion((Vector3){0,0,1},face);
                int rear=s->terrain->blocks.byId[BlockAt(s->terrain,a->pos.x-lroundf(support.x),a->pos.y,
                                                        a->pos.z-lroundf(support.z))].role;
                if(rear!=CHEST && rear!=BASIN) p=Vector3Add(p,Vector3Scale(support,.16f));
                p.y-=.035f;
                PartDraw(s,BELT_COLLAR,p,face,BLOCK,tint);
            }
            bool out=a->edit->state!=0;
            Vector3 arrow=Vector3Add(p,Vector3RotateByQuaternion((Vector3){.132f,.173f,-.17f},face));
            PartDraw(s,FLOW_ARROW,arrow,QuaternionFromEuler(0,a->axis*PI/2+(out?0:PI),0),BLOCK*.93f,
                     out?(Color){255,120,76,255}:(Color){64,255,218,255});
            if(a->edit->storage && a->edit->storage[0].count){
                Vector3 card=Vector3Add(p,Vector3RotateByQuaternion((Vector3){0,.218f,-.17f},face));
                PartDraw(s,FILTER_CARD,card,face,BLOCK*.31f,tint);
            }
        }
        if(a->role==DOOR) p.y+=.5f*BLOCK;
        if(a->role!=DOOR_TOP) Fixture(s,a->role,p,QuaternionFromEuler(0,a->axis*PI/2,0),BLOCK,tint,
                                      a->role==FUNNEL?a->pulse/.32f:a->motion);
        return;
    }
    if(a->role==FURNACE || a->role==PIPE || a->role==PRESS || a->role==MOTOR){
        float state=a->edit->state;
        Quaternion q=QuaternionIdentity();
        if(a->role==MOTOR || (a->role==PRESS && a->axis%3!=1)) q=Rotation(a->axis,0);
        if(a->role==FURNACE){
            tint=Tint(s,Vector3Add(p,(Vector3){0,0,.61f*BLOCK}));
            state=0;
            for(const Kiln *k=kilns;k;k=k->next)
                if(k->x==a->edit->x && k->y==a->edit->y && k->z==a->edit->z){
                    state=k->heat>0 || k->progress>0;
                    break;
                }
        }
        int axis=a->role==PRESS && a->axis%3==1?2:a->axis;
        float stroke=a->role==PRESS?PressStroke(a):0;
        if(a->role==PRESS){
            PressShadow(s,a->pos,p,stroke);
            int support=BlockAt(s->terrain,a->pos.x,a->pos.y-2,a->pos.z);
            if(s->terrain->blocks.byId[support].role==DEPOT) stroke*=1+(1-DEPOT_HEIGHT)*32/25.5f;
        }
        Assembly(s,a->role,p,q,BLOCK,tint,a->links,state,Rotation(axis,a->angle),stroke);
        if(a->role==PIPE) for(int d=0;d<6;d++) if(a->ports&(1<<d)){
            PartDraw(s,OUTLET,p,Rotation(d/2+3*(d%2),0),BLOCK,tint);
            if(a->edit->jets&(1<<d)){
                Vector3 v=UnitFace(d);
                DrawCylinderEx(Vector3Add(p,Vector3Scale(v,.51f*BLOCK)),Vector3Add(p,Vector3Scale(v,.96f*BLOCK)),
                               .111f*BLOCK,.155f*BLOCK,10,(Color){87,203,237,214});
            }
        }
        return;
    }
    if(a->role==GLASS || a->role==TANK){
        bool tank=a->role==TANK;
        if(tank){
            Assembly(s,TANK,p,QuaternionIdentity(),BLOCK,tint,a->links,0,QuaternionIdentity(),0);
            TankLiquid(s,p,QuaternionIdentity(),BLOCK,a->links,a->edit->state/1000,tint);
        }else{
            Color frame=ColorTint((Color){167,218,230,255},tint);
            float w=.024f;
            for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2){
                Box(p,i*(.5f-w/2),0,j*(.5f-w/2),w,1,w,frame);
                Box(p,i*(.5f-w/2),j*(.5f-w/2),0,w,w,1,frame);
                Box(p,0,i*(.5f-w/2),j*(.5f-w/2),1,w,w,frame);
            }
            Box(p,0,0,0,.995f,.995f,.995f,(Color){130,212,235,39});
        }
        return;
    }
    if(a->role==PUMP){
        PumpModel(s,p,Rotation(a->axis,0),BLOCK,tint,a);
        return;
    }
    Render(s,a->role,p,Rotation(a->axis,0),BLOCK,tint);
}

// The colony lights the voxel field. Its insects move within the pool of
// light, so their wing and pulse animation never requires a world rebake.
static void DrawCaverns(const Landscape *s,Camera3D cam,Vector3 forward)
{
    const Terrain *t=s->terrain;
    int cx=floorf(cam.position.x/BLOCK),cz=floorf(cam.position.z/BLOCK),cy=floorf(cam.position.y/BLOCK);
    float time=fmod(GetTime(),512);
    // Placed architecture uses the sparse edit list so distant builds remain visible.
    for(int bucket=0;bucket<1024;bucket++) for(Change *e=t->changes[bucket];e;e=e->next){
        if(e->id<=0) continue;
        int role=t->blocks.byId[e->id].role;
        if(role!=SAPLING && (role<BUILDER || role>ROSETTE)) continue;
        BlockPos q={e->x-t->ox,e->y,e->z-t->oz};
        if((unsigned)q.x>=SIDE || (unsigned)q.z>=SIDE) continue;
        Vector3 p=Center(q),delta=Vector3Subtract(p,cam.position);
        if(Vector3LengthSqr(delta)>55*55 || Vector3DotProduct(delta,forward)<-.8f) continue;
        if(role==SAPLING){
            float scale=.65f+.35f*Clamp(e->state/45,0,1);
            p.y-=(1-scale)*.5f*BLOCK;
            PartDraw(s,PINE_SHOOT,p,QuaternionIdentity(),BLOCK*scale,Tint(s,p));
            continue;
        }
        Fixture(s,role,p,QuaternionFromEuler(0,e->state*PI*.5f,0),BLOCK,Tint(s,p),0);
    }
    for(int x=cx-60;x<=cx+60;x++) for(int z=cz-60;z<=cz+60;z++){
        if((unsigned)x>=SIDE || (unsigned)z>=SIDE) continue;
        int horizontal=(x-cx)*(x-cx)+(z-cz)*(z-cz);
        if(horizontal>3600) continue;
        if(horizontal>576 && !memchr(t->cells[x][z],t->blocks.id[CACTUS],HEIGHT)) continue;
        for(int y=cy>60?cy-60:0;y<HEIGHT && y<=cy+60;y++){
            int id=t->cells[x][z][y];
            if(id<t->blocks.id[STALAGMITE] || id>t->blocks.id[CACTUS]) continue;
            int r=t->blocks.byId[id].role;
            Vector3 p=Center((BlockPos){x,y,z}),d=Vector3Subtract(p,cam.position);
            if(Vector3DotProduct(d,forward)<-1 || Vector3LengthSqr(d)>(r==CACTUS?900:144)) continue;
            float fade=Clamp(((r==CACTUS?30:12)-Vector3Length(d))*.25f,0,1);
            fade=fade*fade*(3-2*fade);
            if(fade<.01f) continue;
            p.y+=(r==STALACTITE?1:-1)*BLOCK*.5f*(1-fade);
            if(Decorative(r)){
                if(r==CACTUS){
                    bool stem=BlockAt(t,x,y+1,z)==id;
                    p.y=(y+.5f)*BLOCK;
                    Stretch(s,stem?CACTUS_STEM:CACTUS_MODEL,p,QuaternionIdentity(),BLOCK,(Vector3){fade,1,fade},Tint(s,p));
                }else Fixture(s,r,p,QuaternionIdentity(),BLOCK*fade,Tint(s,p),0);
                continue;
            }
            // Avoid submitting underground meshes hidden by the surface.
            float dist=Vector3Length(d);
            bool covered=false;
            for(float step=.5f;step<dist-.6f;step+=.4f){
                Vector3 q=Vector3Add(cam.position,Vector3Scale(d,step/dist));
                int block=BlockAt(t,floorf(q.x/BLOCK),floorf(q.y/BLOCK),floorf(q.z/BLOCK));
                int role=t->blocks.byId[block].role;
                if(block && !HasParts(role) && role!=NEEDLES){covered=true;break;}
            }
            if(covered) continue;
            float phase=((unsigned)(x+t->ox)*71u+(unsigned)(z+t->oz)*31u+y*17u)%127;
            float size=BLOCK*fade;
            if(r==STALACTITE || r==STALAGMITE){
                size*=.54f+.46f*fmodf(phase*.618f,1);
                p.y+=(r==STALACTITE?1:-1)*(BLOCK*fade-size)*.5f;
            }
            Fixture(s,r,p,QuaternionFromEuler(0,phase,0),size,Tint(s,p),0);
            if(r==STALACTITE && horizontal<196){
                float a=fmodf(time+phase*.39f,3.4f);
                if(a<.6f){
                    Vector3 drop={p.x,p.y-.47f*size-4.9f*a*a,p.z};
                    if(!BlockAt(t,x,floorf(drop.y/BLOCK),z))
                        DrawCubeV(drop,(Vector3){.011f,.034f,.011f},ColorTint(Tint(s,p),(Color){133,205,255,220}));
                }
            }
            if(r!=GLOWCAP) continue;
            for(int i=0;i<4;i++){
                float a=phase+i*2.4f+time*(.52f+i*.075f)+.37f*sinf(time*1.34f+i);
                Vector3 f={p.x+.37f*cosf(a),p.y+.48f+.34f*sinf(a*1.7f),p.z+.37f*sinf(a)};
                if(BlockAt(t,floorf(f.x/BLOCK),floorf(f.y/BLOCK),floorf(f.z/BLOCK))) continue;
                float pulse=powf(.5f+.5f*sinf(phase+time*2.6f+i*1.8f),3);
                if(Vector3DistanceSqr(cam.position,f)<13){
                    Quaternion yaw=QuaternionFromEuler(.22f*sinf(a*1.7f),-a,0);
                    PartDraw(s,BUG,f,yaw,.066f,WHITE);
                    for(int side=-1;side<=1;side+=2){
                        float flap=.7f+.6f*sinf(time*79+phase+i);
                        Quaternion turn=QuaternionFromEuler(0,0,side>0?flap:PI-flap);
                        PartDraw(s,WING,f,QuaternionMultiply(yaw,turn),.071f,(Color){188,219,195,132});
                    }
                    f=Vector3Add(f,Vector3RotateByQuaternion((Vector3){0,0,.022f},yaw));
                }
                Vector3 right=Vector3Normalize(Vector3CrossProduct(forward,cam.up));
                Vector3 up=Vector3CrossProduct(right,forward);
                float radius=fade*(.033f+.051f*pulse);
                // A radial gradient gives a soft halo at any camera angle.
                rlBegin(RL_TRIANGLES);
                for(int k=0;k<12;k++){
                    rlColor4ub(255,193,34,20+130*pulse);
                    rlVertex3f(f.x,f.y,f.z);
                    for(int j=0;j<2;j++){
                        float angle=(k+j)*PI/6;
                        Vector3 rim=Vector3Add(f,Vector3Add(Vector3Scale(right,radius*cosf(angle)),Vector3Scale(up,radius*sinf(angle))));
                        rlColor4ub(255,169,25,0);
                        rlVertex3f(rim.x,rim.y,rim.z);
                    }
                }
                rlEnd();
                DrawSphereEx(f,fade*(.0035f+.0065f*pulse),4,6,(Color){255,250,143,255});
            }
        }
    }
}

// Draw nearby halos in one pass. The flame and handle remain visible beyond it.
void DrawTorchGlow(const Machines *m,Camera3D cam,Texture2D sprite)
{
    Vector3 forward=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    float time=fmod(GetTime(),512);
    bool started=false;
    for(int i=0;i<m->count;i++){
        const Machine *a=m->parts+i;
        if(a->role!=TORCH) continue;
        Vector3 p=Center(a->pos),d=Vector3Subtract(p,cam.position);
        float dist=Vector3LengthSqr(d);
        if(dist>256 || Vector3DotProduct(d,forward)<0) continue;
        if(!started){
            rlDrawRenderBatchActive();
            rlDisableDepthMask();
            BeginBlendMode(BLEND_ADDITIVE);
            started=true;
        }
        Quaternion turn=QuaternionIdentity();
        p=TorchMount(p,&turn,BLOCK,a->axis);
        p=Offset(p,turn,BLOCK,0,.17f);
        p.y+=.054f;
        float t=time+p.x+p.z,wave=.5f+.5f*sinf(11*t);
        DrawBillboard(cam,sprite,p,.33f+.08f*wave,(Color){255,102,22,64});
        if(dist<24) for(int j=0;j<3;j++){
            float age=fmodf(t*(.9f+.12f*j)+j*.33f,1);
            Vector3 q={p.x+age*.043f*cosf(t*3+j),p.y+.04f+age*.2f,p.z+age*.049f*sinf(t*5+j)};
            DrawBillboard(cam,sprite,q,.012f*(1-.55f*age),(Color){255,156,62,(unsigned char)(235*(1-age))});
        }
    }
    if(started){ EndBlendMode(); rlEnableDepthMask(); }
}

void DrawMachines(const Machines *m,const Landscape *s,const Kiln *kilns,Camera3D cam,const MachinePlan *preview)
{
    Vector3 forward=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
    KelpBeds(s,cam,forward);
    DrawCaverns(s,cam,forward);
    if(m->selecting){
        BlockPos start={m->first.x-m->ox,m->first.y,m->first.z-m->oz};
        DrawCubeWires(Center(start),BLOCK,BLOCK,BLOCK,(Color){255,206,95,255});
    }
    for(int i=0;i<m->count;i++){
        const Machine *a=m->parts+i;
        Vector3 pos=Center(a->pos),d=Vector3Subtract(pos,cam.position);
        if((a->role!=FURNACE && Vector3LengthSqr(d)>36*36) || Vector3DotProduct(d,forward)<-1) continue;
        if(a->role==AIR) continue;
        if(a->role>=PUMP || a->role==TORCH || a->role==FURNACE || Conveyor(a)){
            Workshop(a,kilns,s,pos);
            continue;
        }
        Render(s,a->role,pos,Rotation(a->axis,a->angle),BLOCK,Tint(s,pos));
    }
    // Draw glass after all opaque tank walls and liquid, including adjacent cells.
    bool glazing=false;
    for(int i=0;i<m->count;i++){
        const Machine *a=m->parts+i;
        if(a->role!=TANK || (a->links&51)==51) continue;
        Vector3 p=Center(a->pos),d=Vector3Subtract(p,cam.position);
        if(Vector3LengthSqr(d)>36*36 || Vector3DotProduct(d,forward)<-1) continue;
        if(!glazing){ rlDrawRenderBatchActive(); rlDisableDepthMask(); glazing=true; }
        Panes(s,p,QuaternionIdentity(),BLOCK,a->links,Tint(s,p));
    }
    if(glazing){ rlDrawRenderBatchActive(); rlEnableDepthMask(); }
    if(!preview || !preview->id) return;
    const BlockDef *b=&s->terrain->blocks.byId[preview->id];
    Vector3 pos=Center(preview->pos);
    Quaternion q=Rotation(b->axis,0);
    Color line=preview->valid?(Color){95,255,199,255}:(Color){255,101,75,255};
    Vector3 end=Vector3RotateByQuaternion((Vector3){0,0,.74f*BLOCK},q);
    bool wheel=b->role==WHEEL || b->role==LARGE_WHEEL;
    if(b->role==FAN || Electric(b->role)){
        Device(s,b->role,pos,(b->role==COIL || b->role==FAN)?q:QuaternionIdentity(),BLOCK,Fade(line,.6f),false,0);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==MIXER || b->role==BASIN){
        if(b->role==MIXER) MixerModel(s,pos,q,BLOCK,Fade(line,.62f),0,0);
        else PartDraw(s,BOWL_MODEL,pos,q,BLOCK,Fade(line,.62f));
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==SAW){
        SawModel(s,pos,Rotation(b->axis%3,0),BLOCK,Fade(line,.62f),b->axis,0);
        DrawLine3D(Vector3Subtract(pos,end),Vector3Add(pos,end),line);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==PUMP){
        Machine pump={.axis=b->axis};
        PumpModel(s,pos,q,BLOCK,Fade(line,.58f),&pump);
        DrawLine3D(Vector3Subtract(pos,end),Vector3Add(pos,end),line);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==HEATER){
        HeaterModel(s,pos,q,BLOCK,Fade(line,.53f),0,0);
        DrawLine3D(Vector3Subtract(pos,end),Vector3Add(pos,end),line);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==STEAM_ENGINE){
        pos.y+=BLOCK;
        SteamModel(s,pos,q,BLOCK,Fade(line,.53f),.5f);
        DrawLine3D(Vector3Subtract(pos,end),Vector3Add(pos,end),line);
        pos.y-=BLOCK*.5f;
        DrawCubeWires(pos,BLOCK,BLOCK*2,BLOCK,line);
        return;
    }
    if(b->role==BOILER){
        BoilerModel(s,pos,QuaternionIdentity(),BLOCK,Fade(line,.47f),0);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role==TANK || b->role==MOTOR || b->role==PRESS || b->role==PIPE){
        Quaternion body=b->role==TANK || b->role==PIPE || (b->role==PRESS && b->axis%3==1)?QuaternionIdentity():q;
        Assembly(s,b->role,pos,body,BLOCK,Fade(line,.49f),0,0,body,0);
        if(b->role==TANK) Panes(s,pos,body,BLOCK,0,line);
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,line);
        return;
    }
    if(b->role>=PIPE){
        DrawCubeWires(pos,BLOCK,BLOCK,BLOCK,preview->valid?WHITE:line);
        return;
    }
    if(b->role==SHAFT || b->role==CRANK){
        Render(s,b->role,pos,q,BLOCK,Fade(line,.68f));
        if(b->role==SHAFT){
            Vector3 span=Vector3RotateByQuaternion((Vector3){0,0,1},q);
            Vector3 size=Vector3Scale((Vector3){.25f+.75f*fabsf(span.x),.25f+.75f*fabsf(span.y),
                                               .25f+.75f*fabsf(span.z)},BLOCK);
            DrawCubeWiresV(pos,size,line);
        }
        return;
    }
    if(wheel) line=WHITE;
    else DrawLine3D(Vector3Subtract(pos,end),Vector3Add(pos,end),line);
    float r=BLOCK*(b->role==LARGE_WHEEL?1.5f:b->role==LARGE_COG?1:b->role==WHEEL?.61f:.5f);
    Vector3 prev={0};
    for(int i=0;i<=48;i++){
        float a=i*PI/24;
        Vector3 point=Vector3Add(pos,Vector3RotateByQuaternion((Vector3){r*cosf(a),r*sinf(a),0},q));
        if(i) DrawLine3D(prev,point,line);
        prev=point;
    }
    if(!wheel) Render(s,b->role,pos,q,BLOCK,Fade(line,.49f));
}

void DrawMachineHud(Font font,const Machines *m,const Terrain *t,const BlockPos *target,const MachinePlan *preview)
{
    const Machine *a=target?MachineAt(m,*target):NULL;
    if(a && a->role==STEAM_ENGINE) a=MachineAt(m,(BlockPos){a->pos.x,a->pos.y+1,a->pos.z});
    const char *msg;
    bool alert=false;
    if(preview->id){
        const BlockDef *b=&t->blocks.byId[preview->id];
        alert=!preview->valid;
        msg=TextFormat("%s  /  %c   %s",b->name,"XYZ"[b->axis%3],alert?"NO SPACE":"RMB  Place");
        if(b->role==MIXER) msg=alert?"Mikser için alan aç":"Mikser   Kazanın üstüne sağ tıkla";
        if(b->role==BASIN) msg=alert?"Kazan için yer yok":"Karıştırma kazanı   Sağ tıkla yerleştir";
        if(b->role==SAW) msg=alert?"Testere için yer yok":TextFormat("Mil %c   %s   Sağ tık   Yerleştir",
            "XYZ"[b->axis%3],b->axis>=6?"Üstten kesim":"Ağaç kesimi");
        if(b->role==HEATER) msg=alert?"Isıtıcı için yer yok":
            TextFormat("Mekanik ısıtıcı    Mil yönü  %c    Kazan üstte","XYZ"[b->axis]);
        if(b->role==BOILER) msg=alert?"Kazan için yer yok":"Sağ tık   Kazanı ısı kaynağının üzerine koy";
        if(b->role==PUMP) msg=alert?"Pompa için yer yok":
            TextFormat("Su pompası    Mil yönü  %c    Mavi giriş    Turuncu çıkış","XYZ"[b->axis]);
        if(b->role==STEAM_ENGINE) msg=alert?"Üst üste iki boş blok gerekli":
            TextFormat("Sağ tık   Kazana bağla     Mil yönü   %c","XYZ"[b->axis]);
    }else if(a){
        alert=a->stalled;
        const char *hint=alert?(a->load>a->capacity?"OVERSTRESSED":"CONFLICT"):
            a->role==CRANK?"Hold RMB":!a->rpm && (a->role==WHEEL || a->role==LARGE_WHEEL)?"Needs flow":"";
        msg=TextFormat("%s   %.0f RPM   %.0f / %.0f SU   %s",t->blocks.byId[t->blocks.id[a->role]].name,
                       a->rpm,a->load,a->capacity,hint);
        if(a->role==HEATER){
            bool connected=BlockAt(t,a->pos.x,a->pos.y+1,a->pos.z)==t->blocks.id[BOILER];
            msg=TextFormat("Mekanik ısıtıcı    %.0f RPM    %s",fabsf(a->rpm),alert?"Mil durdu":
                !a->rpm?"Yatay mil bağla":!connected?"Üstüne kazan koy":
                fabsf(a->rpm)>=HEATER_RATED_RPM?"Tam ısı":"Isıtıyor");
        }
        if(Electric(a->role)){
            msg=a->edit->shorted?"Kısa devre   Kabloyu sudan uzaklaştır":
                Battery(a->role)?TextFormat("%s   %.1f / %d   %s",a->role==NANO?"Nano Elmas":"Çinko pil",a->edit->state,a->role==NANO?900:15,a->flowing?"Şarj oluyor":""):
                a->role==COIL?TextFormat("Bobin   %.0f RPM   %s",fabsf(a->rpm),a->edit->connected?"Bağlı":"Kabloyla sağ tıkla"):
                a->role==BREAKER?(a->edit->state?"Şalter açık":"Şalter kapalı"):(a->edit->powered?"Lamba yanıyor":"Lamba kapalı");
        }
        if(a->role==FAN) msg=TextFormat("Poyraz   %.0f RPM   X ekseni   Su ile yıka, lav ile erit",a->rpm);
        if(a->role==BASIN) msg=a->edit->state==2?"Lav   Boş kovayla al":a->edit->state?"Su   Boş kovayla al":"Boş kazan   Su veya lav kovasıyla doldur";
        if(a->role==MIXER) msg=TextFormat("Mikser   %.0f RPM   %s",fabsf(a->rpm),
            alert?"Mil durdu":!a->rpm?"Dönen dişli bağla":!PressBed(t,a->pos) ||
            BlockAt(t,a->pos.x,a->pos.y-2,a->pos.z)!=t->blocks.id[BASIN]?"Bir boşluk bırakıp altına kazan koy":
            a->motion<1?"İniyor":"Dönüyor");
        if(a->role==SAW) msg=TextFormat("Testere   %.0f RPM   %s",fabsf(a->rpm),
            alert?"Mil durdu":!a->rpm?"Mil bağla":a->axis>=6?"Üstüne kütük bırak":a->motion>0?"Kesiyor":"Bıçağın önüne fidan dik");
        if(a->role==MOTOR) msg=TextFormat("Yaratıcı motor   %.0f RPM   Sağ tık   Hızı ayarla",a->rpm);
        if(a->role==BOILER){
            alert=!a->vents && a->edit->pressure>0;
            const char *heaters=a->activeHeaters?TextFormat("%d ısıtıcı    ",a->activeHeaters):"";
            msg=TextFormat("%.0f / %.0f L    %.0f °C    %.1f / %d bar    %s%s",a->total,a->limit,
                fmaxf(20,a->edit->temperature),a->edit->pressure,BURST_BAR,heaters,
                !a->total?"Su ekle":a->intake<0?"Isıtıcı ekle veya mili hızlandır":!a->intake?"Alttan ısıt":!a->vents?"Buhar motoru bağla":a->flowing?"Kaynıyor":"Isınıyor");
        }
        if(a->role==STEAM_HEAD) msg=a->group<0?"Motorun altını veya yanını kazana bağla":
            TextFormat("Buhar motoru    %.0f RPM    Yük  %.0f / %.0f    %s",a->rpm,a->load,a->capacity,
                       alert?"Mil durdu":a->drive?"":"Buhar bekliyor");
        if(a->role==PRESS){
            const char *action=!PressBed(t,a->pos)?"Leave one air block over a solid floor":
                a->edit->state>=3?"RMB: collect sheet":!a->rpm?"Connect a turning shaft":
                "Cycling   RMB: feed ingot / take sheet";
            msg=TextFormat("Press   %.0f RPM   %s",a->rpm,alert?hint:action);
        }
        if(a->role==TANK) msg=TextFormat("Water   %.0f / %.0f L",a->total,a->limit);
        if(a->role==GLASS) msg="Glass";
        if(a->role==PIPE) msg=a->edit->jets?"Copper pipe   /   Flowing":a->ports?"Open outlet   /   Wrench to close":"Copper pipe   /   Wrench to open a face";
        if(a->role==PUMP){
            static const char *dir[]={"+X","-X","yukarı","aşağı","+Z","-Z"};
            const char *status=alert?"Mil durdu":!a->rpm?"Mili döndür":
                a->flowing?"Anahtarla yönü değiştir":"Kaynağı ve çıkışı kontrol et";
            msg=!(a->links&(a->links-1))?"Su pompası    Mavi girişe su, turuncu çıkışa boru bağla":
                TextFormat("Giriş %s    Çıkış %s    %.0f RPM    %.0f L/s    %s",dir[a->intake],dir[a->discharge],
                    a->rpm,a->flowing?fabsf(a->rpm)*4:0,status);
        }
        if(IsDoor(a->role)) msg="Plank door   /   RMB";
        if(a->role==DEPOT) msg="Depot   /   Sağ tık ile koy veya boş elle al";
        if(a->role==CHEST) msg="Chest   /   RMB to open";
        if(a->role==FUNNEL){
            Stack sample=a->edit->storage?*a->edit->storage:(Stack){0};
            msg=TextFormat("Huni   %s   |   %s   |   %s",a->edit->state?"Dışarı":"İçeri",
                sample.count?ItemName(&t->blocks,sample.id):"Filtresiz",
                sample.count?"Boş elle sağ tıkla çıkar":"Sağ tıkla filtre tak");
        }
        if(a->role==BASIN && a->edit->storage){
            Stack *bins=a->edit->storage;
            msg=TextFormat("%s   Boya %d   Yün %d   Ürün %d   |   %s",
                a->edit->state==1?"Su":a->edit->state?"Lav":"Boş",bins[0].count,bins[1].count,bins[2].count,
                bins[2].count?"Boş elle sağ tıkla al":a->edit->state!=1?"Su ekle":!bins[0].count?"Boya ekle":!bins[1].count?"Yün ekle":a->pulse>0?"Karıştırılıyor":"Mikseri çalıştır");
        }
        if(Conveyor(a)) msg=TextFormat("Belt    %.0f RPM    RMB to load or take",a->rpm);
    }else if(!m->selecting) return;
    if(m->selecting) msg="Belt   /   Choose a parallel shaft at the same height (1-16 blocks)";
    float size=Clamp(GetScreenHeight()/32.f,16,23);
    float width=MeasureTextEx(font,msg,size,.35f).x;
    if(width>GetScreenWidth()-32) size*=(GetScreenWidth()-32)/width;
    width=MeasureTextEx(font,msg,size,.35f).x;
    float x=(GetScreenWidth()-width)/2,y=GetScreenHeight()-fmaxf(118,GetScreenHeight()*.22f);
    DrawRectangle(x-10,y-5,width+20,size+12,(Color){10,23,24,225});
    DrawTextEx(font,msg,(Vector2){x,y},size,.35f,alert?(Color){255,143,105,255}:(Color){158,247,219,255});
}
