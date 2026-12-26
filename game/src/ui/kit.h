#pragma once
#include "raylib.h"

typedef struct { Color ink,paper,accent,muted; float unit; } Ui;
Ui UiBegin(void);
void UiPanel(Rectangle rect,float radius,Color fill);
void UiMeter(Ui ui,Rectangle rect,float fraction,Color tint);
void UiKey(Ui ui,Rectangle rect,bool active);
void UiTile(Rectangle rect,Texture2D atlas,int tile,int count);
