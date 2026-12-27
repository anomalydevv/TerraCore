#pragma once
#include "game_state.h"
bool InitInventory(RelayGame *g);
void FreeInventory(RelayGame *g);
void SelectTemplate(Inventory *a,const BlockFactory *f,int id,bool right);
void ClickCatalog(Inventory *a,int id,bool right);
void MoveStack(Stack *hand,Stack *slot,bool one);
bool BuildChoice(Items *it,Stack *input,const BlockFactory *f,int option);
bool MakeResult(Inventory *a,const BlockFactory *f,bool apply);
void StowInventory(RelayGame *g);
bool ReadPockets(RelayGame *g,const char *path);
bool SavePockets(RelayGame *g,const char *path);
bool AutosavePockets(RelayGame *g);
bool SetMotorSpeed(RelayGame *g,int rpm);
void UpdateMotorPanel(RelayGame *g);
void DrawMotorPanel(const RelayGame *g);
void UpdateInventory(RelayGame *g);
void DrawInspection(const RelayGame *g);
int CatalogGroup(const BlockFactory *f,int id);
void DrawInventory(RelayGame *g);
void RenderPodium(RelayGame *g);
void ItemIcon(const Landscape *s,const BlockFactory *f,Rectangle r,Stack stack);
