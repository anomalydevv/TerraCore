#include "ui/inventory.h"
#include "raymath.h"
#include <math.h>

typedef struct { float unit,x,y; Font font; } Panel;
static const Color copper={218,160,88,255},ink={18,31,34,255},cream={247,232,192,255};

static Panel Dial(const RelayGame *g)
{
    float u=fminf(GetScreenWidth()/536.f,GetScreenHeight()/440.f);
    u=fminf(u,1.66f);
    return (Panel){u,GetScreenWidth()*.5f,GetScreenHeight()*.5f-18*u,g->inventory.font};
}
static Vector2 Point(Panel p,float x,float y){return (Vector2){p.x+x*p.unit,p.y+y*p.unit};}
static Vector2 Polar(Panel p,float value,float r)
{
    float a=(205+130*value/MAX_MOTOR_RPM)*DEG2RAD;
    return Point(p,r*cosf(a),r*sinf(a));
}
static void TextAt(Panel p,const char *txt,Vector2 center,float size,Color col)
{
    Vector2 wh=MeasureTextEx(p.font,txt,size*p.unit,.5f*p.unit);
    Vector2 pos=Vector2Subtract(center,Vector2Scale(wh,.5f));
    DrawTextEx(p.font,txt,pos,size*p.unit,.5f*p.unit,col);
}
static void Plate(Panel p,float x,float y,float w,float h,float round,Color c)
{
    Vector2 o=Point(p,x,y);
    float u=p.unit;
    DrawRectangleRec((Rectangle){o.x,o.y,w*u,h*u},c);
    if(round>0 && h>12){
        DrawRectangleRec((Rectangle){o.x,o.y,w*u,3*u},Fade(WHITE,.24f));
        DrawRectangleRec((Rectangle){o.x,o.y,3*u,h*u},Fade(WHITE,.13f));
        DrawRectangleRec((Rectangle){o.x,o.y+(h-4)*u,w*u,4*u},Fade(BLACK,.37f));
        DrawRectangleRec((Rectangle){o.x+(w-3)*u,o.y,3*u,h*u},Fade(BLACK,.23f));
    }
}
static void Dot(Panel p,float x,float y,float radius,Color c)
{
    DrawCircleV(Point(p,x,y),p.unit*radius,c);
}
static Vector2 Pointer(Panel p)
{
    return Vector2Scale(Vector2Subtract(GetMousePosition(),Point(p,0,0)),1/p.unit);
}
static bool Inside(Vector2 v,float x,float y,float w,float h)
{
    return CheckCollisionPointRec(v,(Rectangle){x,y,w,h});
}

static Change *MotorAtPanel(const RelayGame *g)
{
    BlockPos p=g->mining.target;
    Change *e=CellEdit(&g->terrain,p.x,p.y,p.z);
    return g->player.creative && e && e->id>0 && g->terrain.blocks.byId[e->id].role==MOTOR?e:NULL;
}

bool SetMotorSpeed(RelayGame *g,int rpm)
{
    Change *e=MotorAtPanel(g);
    if(!e || (unsigned)rpm>MAX_MOTOR_RPM) return false;
    if(MotorRPM(e->state)!=rpm){
        e->state=MOTOR_OFFSET+rpm;
        g->machines.speedChanged=true;
    }
    return true;
}

void UpdateMotorPanel(RelayGame *g)
{
    Mining *m=&g->mining;
    Change *e=MotorAtPanel(g);
    Panel p=Dial(g);
    Vector2 v=Pointer(p);
    bool click=IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    if(!e || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_ENTER) ||
       IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) || (click && Inside(v,174,-182,48,44))){
        m->awaitRelease=true;
        m->dragging=m->motorPanel=g->inventory.open=false;
        SetExitKey(KEY_ESCAPE);
        DisableCursor();
        return;
    }
    int rpm=MotorRPM(e->state);
    if(click) m->dragging=Inside(v,-166,73,332,52);
    if(!IsMouseButtonDown(MOUSE_LEFT_BUTTON)) m->dragging=false;
    if(m->dragging) rpm=(int)roundf(Clamp((v.x+152)/304,0,1)*MAX_MOTOR_RPM);
    int step=IsKeyDown(KEY_LEFT_SHIFT)?16:1;
    if(IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT) || (click && Inside(v,-218,76,48,48))) rpm-=step;
    if(IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT) || (click && Inside(v,170,76,48,48))) rpm+=step;
    rpm+=(int)GetMouseWheelMove()*step;
    if(IsKeyPressed(KEY_HOME) || (click && Inside(v,-218,137,110,45))) rpm=0;
    if(IsKeyPressed(KEY_END) || (click && Inside(v,108,137,110,45))) rpm=MAX_MOTOR_RPM;
    SetMotorSpeed(g,Clamp(rpm,0,MAX_MOTOR_RPM));
}

void DrawMotorPanel(const RelayGame *g)
{
    const Change *e=MotorAtPanel(g);
    if(!e) return;
    Panel p=Dial(g);
    int rpm=MotorRPM(e->state);
    Vector2 v=Pointer(p);
    DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade(BLACK,.48f));
    Plate(p,-240,-190,480,392,.10f,ink);
    Plate(p,-236,-186,472,384,.09f,copper);
    Plate(p,-233,-183,466,378,.08f,(Color){29,55,56,255});
    for(int sign=-1;sign<=1;sign+=2){
        Dot(p,sign*220,182,4,ink);
        Dot(p,sign*220,182,2.6f,copper);
    }
    for(int side=-1;side<=1;side+=2){
        Plate(p,side*150-12,-174,24,24,.2f,ink);
        Dot(p,side*150,-162,8,copper);
        Dot(p,side*150,-162,4,ink);
    }
    Plate(p,177,-181,42,42,.2f,(Color){142,52,38,255});
    TextAt(p,"YARATICI MOTOR",Point(p,0,-161),20,cream);
    if(Inside(v,174,-182,48,44)) Dot(p,198,-160,17,ink);
    for(int i=-1;i<=1;i+=2)
        DrawLineEx(Point(p,191,-160-7*i),Point(p,205,-160+7*i),2*p.unit,cream);
    // Enamel instrument with a curved calibrated scale and a weighted needle.
    Plate(p,-211,-139,422,192,.14f,ink);
    Plate(p,-207,-135,414,184,.13f,copper);
    Plate(p,-204,-132,408,178,.12f,cream);
    for(int side=-1;side<=1;side+=2){
        for(int j=0;j<6;j++) Plate(p,side*175-19+j*7,-123,4,10,0,(Color){135,91,48,255});
        for(int j=0;j<4;j++) Plate(p,side*175-13+j*7,22,4,10,0,(Color){135,91,48,255});
    }
    Panel gauge=p;
    gauge.y+=23*p.unit;
    for(int i=0;i<=64;i++){
        float n=i*8;
        Color tick=i>55?(Color){170,56,35,255}:ink;
        DrawLineEx(Polar(gauge,n,148),Polar(gauge,n,i%8==0?134:i%4==0?139:143),
                   p.unit*(i%8?1.3f:3),tick);
        if(i%8==0) TextAt(p,TextFormat("%d",i*8),Polar(gauge,n,116),15,tick);
    }
    Vector2 tip=Polar(gauge,rpm,139);
    DrawLineEx(Point(p,1,25),Vector2Add(tip,(Vector2){2,2}),4*p.unit,(Color){79,49,30,65});
    DrawLineEx(Point(p,0,23),tip,3.4f*p.unit,(Color){177,53,30,255});
    Dot(p,0,23,10,ink);
    Dot(p,0,23,6,copper);
    Plate(p,-68,36,136,39,.2f,ink);
    TextAt(p,TextFormat("%03d",rpm),Point(p,-18,55),30,cream);
    TextAt(p,"RPM",Point(p,36,56),16,copper);
    for(int side=-1;side<=1;side+=2){
        float x=side*194-24;
        Plate(p,x,76,48,48,.28f,Inside(v,x,76,48,48)?copper:ink);
        TextAt(p,side<0?"-":"+",Point(p,side*194,98),28,cream);
        x=side*163-55;
        Plate(p,x,137,110,45,.24f,Inside(v,x,137,110,45)?copper:ink);
        TextAt(p,side<0?"Durdur":"512 RPM",Point(p,side*163,159),17,cream);
    }
    float x=-152+304.f*rpm/MAX_MOTOR_RPM;
    Plate(p,-152,94,304,12,1,ink);
    if(x>-152) Plate(p,-152,97,x+152,6,1,copper);
    Dot(p,x,100,15,ink);
    Dot(p,x,100,12,copper);
    Dot(p,x-2,97,6,cream);
    TextAt(p,"Ok tuşları   ±1",Point(p,0,148),15,cream);
    TextAt(p,"Tab   Kapat",Point(p,0,170),15,(Color){168,205,191,255});
}
