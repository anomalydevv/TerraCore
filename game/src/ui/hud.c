#include "ui/hud.h"
#include "ui/kit.h"
#include "ui/inventory.h"

void DrawHud(const Player *p,const Items *it,const Landscape *scene)
{
    int width=GetScreenWidth(),height=GetScreenHeight();
    Ui ui=UiBegin();
    float u=ui.unit,x=16*u,y=height-49*u;
    int aim=width/2+(p->firstPerson?0:(int)(height*AIM_OFFSET));
    DrawCircle(aim,height/2,3*u,Fade(BLACK,.52f));
    DrawCircle(aim,height/2,1.8f*u,ui.paper);
    Vector2 center={aim,height*.5f};
    if(p->blocking || p->parryTime>0){
        Color edge=p->blockTime>0 || p->parryTime>0?SKYBLUE:GOLD;
        DrawRing(center,12*u,14*u,22,158,24,edge);
    }
    if(p->hitTime>0){
        float r=(14-p->hitTime*32)*u;
        for(int x=-1;x<=1;x+=2) for(int y=-1;y<=1;y+=2)
            DrawLineEx((Vector2){aim+x*r,center.y+y*r},(Vector2){aim+x*(r+4*u),center.y+y*(r+4*u)},2*u,p->chain==3?ORANGE:WHITE);
    }
    if(p->chainTime>0 && p->chain>0) for(int i=0;i<3;i++)
        DrawRectangle(aim+(i-1)*10*u-4*u,height/2+21*u,8*u,3*u,i<p->chain?GOLD:Fade(BLACK,.6f));
    if(p->chainTime>0 && p->chain){
        DrawText(TextFormat("%dx %s",p->chain,p->precision>0?"PERFECT":p->chain==3?"FINISH":"COMBO"),
            aim-34*u,height/2+31*u,13*u,p->precision>0?SKYBLUE:GOLD);
        DrawRectangle(aim-36*u,height/2+47*u,72*u*p->chainTime/1.04f,2*u,WHITE);
    }
    if(it->offhand.count || it->lifted.count){
        Rectangle left={x+248*u,y,34*u,34*u};
        UiKey(ui,left,true);
        ItemIcon(scene,&p->terrain->blocks,left,it->lifted.count?it->lifted:it->offhand);
        DrawText(it->lifted.count?"RMB":"E",left.x,left.y-14*u,12*u,WHITE);
    }
    const float levels[]={Defense(p),p->hunger,p->health};
    const char *labels[]={"DEF","FOOD","HP"};
    if(p->creative) DrawText(p->flying?"CREATIVE  /  FLY":"CREATIVE",x+3*u,y-17*u,13*u,ui.paper);
    for(int row=0;!p->creative && row<3;row++){
        float top=y-(3-row)*13*u;
        DrawRectangle(x,top,185*u,12*u,Fade(BLACK,.39f));
        DrawText(labels[row],x+3*u,top+u,10*u,ui.paper);
        for(int j=0;j<25;j++) DrawRectangle(x+(34+6*j)*u,top+3*u,4*u,6*u,
            Fade(ui.paper,j<levels[row]*25?1:.17f));
    }
    for(int i=0;i<SLOTS;i++){
        Rectangle r={x+i*34*u,y,32*u,32*u};
        UiKey(ui,r,i==it->selected);
        Stack stack=it->slots[i];
        if(!stack.count) continue;
        ItemIcon(scene,&p->terrain->blocks,r,stack);
    }
}
