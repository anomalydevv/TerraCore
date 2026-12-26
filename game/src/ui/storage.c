#include "ui/inventory.h"
#include <stdio.h>
#include <string.h>
#include "save.h"
// The file contains only carried items. Never serialize the terrain or station contents.
typedef struct {
    unsigned char version[4],selected,equipped[4],stack[CAPACITY+10][2];
} PocketFile;

static Stack *Pocket(RelayGame *g,int i)
{
    if(i<CAPACITY) return &g->items.slots[i];
    return i==CAPACITY?&g->inventory.hand:&g->inventory.grid[i-CAPACITY-1];
}

static PocketFile Snapshot(RelayGame *g)
{
    PocketFile data={.version={'R','L','Y',2},.selected=g->items.selected};
    for(int i=0;i<4;i++) data.equipped[i]=g->items.equipped[i];
    for(int i=0;i<CAPACITY+10;i++){
        Stack s=*Pocket(g,i);
        data.stack[i][0]=s.id;
        data.stack[i][1]=s.count;
    }
    return data;
}

bool ReadPockets(RelayGame *g,const char *path)
{
    FILE *file=fopen(path,"rb");
    if(!file) return false;
    PocketFile data;
    bool ok=fread(&data,sizeof data,1,file)==1 && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    if(!ok || (memcmp(data.version,"RLY\1",4) && memcmp(data.version,"RLY\2",4)) || data.selected>=SLOTS) return false;
    for(int i=0;i<4;i++) if(data.equipped[i] && ArmorIndex(data.equipped[i])!=i) return false;
    for(int i=0;i<CAPACITY+10;i++){
        int id=data.stack[i][0],n=data.stack[i][1];
        if(g->terrain.blocks.byId[id].role==STEAM_HEAD || g->terrain.blocks.byId[id].role==DOOR_TOP || g->terrain.blocks.byId[id].axis || !!id!=!!n || n>STACK || (IsTable(g->terrain.blocks.byId[id].role) && id!=g->terrain.blocks.id[BENCH]) ||
           (IsBed(g->terrain.blocks.byId[id].role) && id!=g->terrain.blocks.id[BED]) ||
           (id && !g->terrain.blocks.byId[id].name[0] && !(id>=9 && id<=19) && !(id>=27 && id<=54))) return false;
    }
    // Upgrade legacy coal ore stacks to portable fuel.
    for(int i=0;i<CAPACITY+10;i++)
        if(data.version[3]==1 && data.stack[i][0]==g->terrain.blocks.id[COAL]) data.stack[i][0]=g->terrain.blocks.id[LUMP];
    g->items.selected=data.selected;
    for(int i=0;i<4;i++) g->items.equipped[i]=data.equipped[i];
    for(int i=0;i<CAPACITY+10;i++) *Pocket(g,i)=(Stack){data.stack[i][0],data.stack[i][1]};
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
