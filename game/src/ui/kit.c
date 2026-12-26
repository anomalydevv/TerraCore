#include "ui/kit.h"
#include "raymath.h"

Ui UiBegin(void)
{
    return (Ui){{14,29,34,235},{236,245,230,255},{114,241,202,255},{154,185,180,255},
        Clamp(GetScreenHeight()/540.f,.8f,2.4f)};
}

void UiPanel(Rectangle r,float radius,Color fill)
{
    DrawRectangleRounded(r,Clamp(2*radius/fminf(r.width,r.height),0,1),8,fill);
}

void UiMeter(Ui ui,Rectangle r,float fraction,Color tint)
{
    UiPanel(r,r.height,ui.ink);
    r.x+=2; r.y+=2; r.height-=4;
    r.width=(r.width-4)*Clamp(fraction,0,1);
    if(r.width>0) UiPanel(r,r.height,tint);
}

void UiKey(Ui ui,Rectangle r,bool active)
{
    DrawRectangleRec(r,Fade(BLACK,active?.56f:.32f));
    if(active) DrawRectangle(r.x,r.y+r.height,r.width,2*ui.unit,ui.paper);
}

void UiTile(Rectangle r,Texture2D atlas,int tile,int count)
{
    float u=r.width/32;
    bool forest=tile>=5;
    Rectangle src={0,0,atlas.width,atlas.height};
    if(tile!=7){
        if(forest) tile-=5;
        forest=forest && atlas.width!=atlas.height;
        src=(Rectangle){(.07f+.5f*(tile%2))*atlas.width,(.07f+.5f*(tile/2))*atlas.height,
                        .36f*atlas.width,(forest?.86f:.36f)*atlas.height};
    }
    DrawTexturePro(atlas,src,(Rectangle){r.x+6*u,r.y+5*u,20*u,20*u},(Vector2){0},0,WHITE);
    if(count<=1) return;
    const char *n=TextFormat("%d",count);
    int size=10*u,x=r.x+r.width-MeasureText(n,size)-3*u,y=r.y+r.height-12*u;
    DrawText(n,x+1,y+1,size,BLACK);
    DrawText(n,x,y,size,WHITE);
}
