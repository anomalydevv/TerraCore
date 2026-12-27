#include "game_state.h"
#include "inventory/craft.h"
#include <stdio.h>

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(640,480,"TerraCore catalog");
    RelayGame *g=RelayCreate(false);
    if(!g) return 1;
    const BlockFactory *f=&g->terrain.blocks;
    Image atlas=GenImageColor(1024,1024,BLANK);
    FILE *list=fopen("build/items.tsv","wb");
    if(!list) return 2;
    for(int id=1;id<=255;id++) if(CatalogItem(f,id)){
        Image icon=LoadImageFromTexture(g->landscape.icons[id].texture);
        if(!icon.data) return 3;
        ImageFlipVertical(&icon);
        ImageDraw(&atlas,icon,(Rectangle){0,0,icon.width,icon.height},(Rectangle){id%16*64,id/16*64,64,64},WHITE);
        UnloadImage(icon);
        fprintf(list,"%d\t%s",id,ItemName(f,id));
        for(int j=0;j<RECIPE_COUNT;j++) if(Product(f,recipes+j)==id){
            fprintf(list,"\t%d",recipes[j].amount);
            for(int k=0;k<9;k++) fprintf(list,"\t%d",Ingredient(f,recipes[j].pattern[k]));
            break;
        }
        fprintf(list,"\n");
    }
    fclose(list);
    int success=ExportImage(atlas,"build/icons.png");
    UnloadImage(atlas);
    RelayDestroy(g);
    CloseWindow();
    return !success;
}
