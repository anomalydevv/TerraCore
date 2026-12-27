#include "ui/inventory.h"
#include <stdio.h>
#include <string.h>
#include "persistence/save.h"
// The file contains only carried items. Never serialize the terrain or station contents.
typedef struct {
    unsigned char version[4],selected,equipped[4],stack[CAPACITY+10][2];
    unsigned char lists[CAPACITY+10][FILTER_SIZE];
    unsigned char extra[2][2+FILTER_SIZE];
} PocketFile;

static Stack *Pocket(RelayGame *g,int i)
{
    if(i<CAPACITY) return &g->items.slots[i];
    return i==CAPACITY?&g->inventory.hand:&g->inventory.grid[i-CAPACITY-1];
}

static PocketFile Snapshot(RelayGame *g)
{
    PocketFile data={.version={'R','L','Y',4},.selected=g->items.selected};
    for(int i=0;i<4;i++) data.equipped[i]=g->items.equipped[i];
    for(int i=0;i<CAPACITY+10;i++){
        Stack s=*Pocket(g,i);
        data.stack[i][0]=s.id;
        data.stack[i][1]=s.count;
        if(s.id==g->terrain.blocks.id[FILTER_LIST]) memcpy(data.lists[i],s.allow,FILTER_SIZE);
    }
    Stack extra[]={g->items.offhand,g->items.lifted};
    for(int i=0;i<2;i++){
        data.extra[i][0]=extra[i].id;
        data.extra[i][1]=extra[i].count;
        if(extra[i].count) memcpy(data.extra[i]+2,extra[i].allow,FILTER_SIZE);
    }
    return data;
}

bool ReadPockets(RelayGame *g,const char *path)
{
    FILE *file=fopen(path,"rb");
    if(!file) return false;
    PocketFile data={0};
    bool ok=fread(&data,sizeof data-sizeof data.lists-sizeof data.extra,1,file)==1;
    if(ok && data.version[3]>=3) ok=fread(data.lists,sizeof data.lists,1,file)==1;
    if(ok && data.version[3]==4) ok=fread(data.extra,sizeof data.extra,1,file)==1;
    ok=ok && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    if(!ok || (memcmp(data.version,"RLY\1",4) && memcmp(data.version,"RLY\2",4) && memcmp(data.version,"RLY\3",4) && memcmp(data.version,"RLY\4",4)) || data.selected>=SLOTS) return false;
    for(int i=0;i<4;i++) if(data.equipped[i] && ArmorIndex(data.equipped[i])!=i) return false;
    for(int i=0;i<CAPACITY+10;i++){
        int id=data.stack[i][0],n=data.stack[i][1];
        for(int j=0;j<FILTER_SIZE;j++) if(data.lists[i][j] &&
            (id!=g->terrain.blocks.id[FILTER_LIST] || !CatalogItem(&g->terrain.blocks,data.lists[i][j]))) return false;
        if(g->terrain.blocks.byId[id].role==STEAM_HEAD || g->terrain.blocks.byId[id].role==DOOR_TOP || g->terrain.blocks.byId[id].axis || !!id!=!!n || n>STACK || (IsTable(g->terrain.blocks.byId[id].role) && id!=g->terrain.blocks.id[BENCH]) ||
           (IsBed(g->terrain.blocks.byId[id].role) && id!=g->terrain.blocks.id[BED]) ||
           (id && !g->terrain.blocks.byId[id].name[0] && !(id>=9 && id<=19) && !(id>=27 && id<=54))) return false;
    }
    Stack extra[2]={0};
    for(int i=0;i<2;i++){
        int id=data.extra[i][0],n=data.extra[i][1];
        if(!!id!=!!n || n>(i?1:STACK) || (id && !CatalogItem(&g->terrain.blocks,id))) return false;
        extra[i]=ItemStack(id,n);
        for(int k=0;k<FILTER_SIZE;k++) if(data.extra[i][2+k]){
            if(id!=g->terrain.blocks.id[FILTER_LIST] || !CatalogItem(&g->terrain.blocks,data.extra[i][2+k])) return false;
            extra[i].allow[k]=data.extra[i][2+k];
        }
    }
    g->items.offhand=extra[0]; g->items.lifted=extra[1];
    g->player.leftItem=extra[0].id; g->player.lifted=extra[1].id;
    // Upgrade legacy coal ore stacks to portable fuel.
    for(int i=0;i<CAPACITY+10;i++)
        if(data.version[3]==1 && data.stack[i][0]==g->terrain.blocks.id[COAL]) data.stack[i][0]=g->terrain.blocks.id[LUMP];
    g->items.selected=data.selected;
    for(int i=0;i<4;i++) g->items.equipped[i]=data.equipped[i];
    for(int i=0;i<CAPACITY+10;i++){
        Stack *slot=Pocket(g,i);
        *slot=ItemStack(data.stack[i][0],data.stack[i][1]);
        memcpy(slot->allow,data.lists[i],FILTER_SIZE);
    }
    g->inventory.origin=-1;
    StowInventory(g);
    memcpy(g->player.armor,g->items.equipped,sizeof g->items.equipped);
    g->player.carried=g->items.slots[g->items.selected].id;
    return true;
}

static bool WriteInventory(FILE *file,const void *data)
{
    return fwrite(data,sizeof(PocketFile),1,file)==1;
}

static bool WritePockets(PocketFile data,const char *path)
{
    return WriteSave(path,WriteInventory,&data);
}

bool SavePockets(RelayGame *g,const char *path)
{
    return WritePockets(Snapshot(g),path);
}

bool AutosavePockets(RelayGame *g)
{
    if(g->saveBlocked) return false;
    static PocketFile last;
    PocketFile data=Snapshot(g);
    if(!memcmp(&data,&last,sizeof last)) return true;
    if(!WritePockets(data,g->valley?"valley-items.dat":"inventory.dat")){
        TraceLog(LOG_WARNING,"Inventory save failed");
        return false;
    }
    last=data;
    return true;
}
