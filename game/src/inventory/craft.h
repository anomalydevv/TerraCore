#pragma once
#include "inventory/items.h"

enum { STICK=9, SHOVEL, PICK, SWORD, ROCK_SHOVEL, ROCK_PICK, ROCK_SWORD,
       HELMET, VEST, LEGS, BOOTS, RECIPE_COUNT=197 };
typedef struct {
    int output,amount;
    bool bench;
    const char *pattern;
} Recipe;
extern const Recipe recipes[RECIPE_COUNT];
typedef struct {
    bool open,gear,near,crafting;
    int origin,hover,category,filter,page,family;
    Stack hand,grid[9];
    float angle,designNotice;
    Font font;
    RenderTexture2D preview;
} Inventory;
bool CatalogItem(const BlockFactory *f,int id);
const char *ItemName(const BlockFactory *f,int id);
int Ingredient(const BlockFactory *f,char c);
int Product(const BlockFactory *f,const Recipe *r);
int MatchRecipe(const int grid[9],const BlockFactory *f);
bool Craft(Items *it,const BlockFactory *f,const Recipe *r,bool bench,bool apply);
bool Wear(Items *it,int source);
bool TakeOff(Items *it,int index);
int ArmorIndex(int id);
int ToolKind(int id);
int Grade(int id);
int Smelt(const BlockFactory *f,int id);
int Fuel(const BlockFactory *f,int id);
Kiln *OpenKiln(Items *it,const Terrain *t,int x,int y,int z);
void StepKilns(Items *it,const BlockFactory *f,float dt);
void FreeKilns(Items *it);
bool NearbyBench(const Player *p);
