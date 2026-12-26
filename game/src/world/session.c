#include "world/session.h"
#include "save.h"
#include <math.h>
#include <string.h>

// Versioned records contain no linked-list pointers or GPU state.
typedef struct {
    char magic[4];
    uint32_t seed,changes,kilns;
    int ox,oz;
    Vector3 position;
    float yaw,pitch,clock;
    int flags;  // Bit 0 was the original first-person boolean.
} Header;
enum { FIRST_PERSON=1, CREATIVE=2, FLYING=4, WORKSHOP=8, STORAGE_BINS=16, STEAM_DATA=32 };
typedef struct { int x,y,z,id; } Edit;
typedef struct { int x,y,z,heat; Stack fuel,input,output; float progress; } Station;

static bool WriteWorld(FILE *file,const void *data)
{
    const RelayGame *g=data;
    const Terrain *t=&g->terrain;
    Header h={{'R','W','D',t->legacy?1:t->watersheds?3:2},t->seed,0,0,t->ox,t->oz,g->player.position,
              g->player.yaw,g->view.pitch,g->life.clock,g->player.firstPerson?FIRST_PERSON:0};
    h.flags|=WORKSHOP|STORAGE_BINS|STEAM_DATA;
    if(g->player.creative) h.flags|=CREATIVE|(g->player.flying?FLYING:0);
    for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next) h.changes++;
    for(Kiln *k=g->items.kilns;k;k=k->next) h.kilns++;
    if(fwrite(&h,sizeof h,1,file)!=1) return false;
    for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next){
        Edit record={e->x,e->y,e->z,e->id};
        if(fwrite(&record,sizeof record,1,file)!=1 || fwrite(&e->state,sizeof(float),1,file)!=1) return false;
        if(e->id==t->blocks.id[BOILER]){
            float fields[]={e->temperature,e->pressure};
            if(fwrite(fields,sizeof fields,1,file)!=1) return false;
        }
        if(e->id>0 && t->blocks.byId[e->id].role==CHEST){
            static const Stack empty[CHEST_SLOTS]={0};
            if(fwrite(e->storage?e->storage:empty,sizeof empty,1,file)!=1) return false;
        }
    }
    for(Kiln *k=g->items.kilns;k;k=k->next){
        Station record={k->x,k->y,k->z,k->heat,k->fuel,k->input,k->output,k->progress};
        if(fwrite(&record,sizeof record,1,file)!=1) return false;
    }
    return true;
}

bool SaveWorld(const RelayGame *g,const char *path)
{
    return WriteSave(path,WriteWorld,g);
}

static bool ValidCell(int x,int y,int z)
{
    return x>=-100000000 && x<=100000000 && z>=-100000000 && z<=100000000 && (unsigned)y<HEIGHT;
}

static bool ValidStack(Stack s)
{
    return (unsigned)s.id<=255 && (unsigned)s.count<=STACK && !!s.id==!!s.count;
}

static bool ReadWorld(FILE *file,RelayGame *g,Terrain *t,Items *items)
{
    Header h;
    if(fread(&h,sizeof h,1,file)!=1 || memcmp(h.magic,"RWD",3) || (h.magic[3]!=1 && h.magic[3]!=2 && h.magic[3]!=3) ||
       !ValidCell(h.ox,0,h.oz) || h.ox%CHUNK || h.oz%CHUNK ||
       !isfinite(h.yaw) || !isfinite(h.pitch) || !(h.clock>=0 && h.clock<=1) ||
       !(h.position.x>=BODY_RADIUS && h.position.x<=SIDE*BLOCK-BODY_RADIUS &&
         h.position.z>=BODY_RADIUS && h.position.z<=SIDE*BLOCK-BODY_RADIUS &&
         h.position.y>=0 && h.position.y<HEIGHT*BLOCK+10)) return false;
    if(!LoadBlocks(&t->blocks,"assets/blocks.json")) return false;
    t->seed=h.seed;
    t->legacy=h.magic[3]==1;
    t->watersheds=h.magic[3]==3;
    // Changes and stations use absolute coordinates. Apply before shifting the origin.
    for(uint32_t i=0;i<h.changes;i++){
        Edit e;
        if(fread(&e,sizeof e,1,file)!=1 || !ValidCell(e.x,e.y,e.z) ||
           (e.id!=WATER_EDIT && ((unsigned)e.id>255 || !t->blocks.byId[e.id].name[0] || t->blocks.byId[e.id].itemOnly)) ||
           !RecordChange(t,e.x,e.y,e.z,e.id)) return false;
        if(h.flags&WORKSHOP){
            float state;
            if(fread(&state,sizeof state,1,file)!=1 || !(state>=0 && state<=1000)) return false;
            Change *edit=CellEdit(t,e.x,e.y,e.z);
            edit->state=state;
            int r=e.id>0?t->blocks.byId[e.id].role:AIR;
            if((r==DOOR && state>1) || (r==PIPE && state>63) || (r==SHAFT && state>48)) return false;
            if(r==MOTOR && state>512+MOTOR_OFFSET) return false;
            if(r==BOILER && (h.flags&STEAM_DATA)){
                float fields[2];
                if(fread(fields,sizeof fields,1,file)!=1 || !(fields[0]>=0 && fields[0]<=100)
                   || !(fields[1]>=0 && fields[1]<=BURST_BAR)) return false;
                edit->temperature=fields[0];
                edit->pressure=fields[1];
            }
            if(r==CHEST && (h.flags&STORAGE_BINS)){
                if(!OpenChest(edit) || fread(edit->storage,sizeof(Stack),CHEST_SLOTS,file)!=CHEST_SLOTS) return false;
                for(int j=0;j<CHEST_SLOTS;j++){
                    Stack item=edit->storage[j];
                    if(!ValidStack(item) || (item.id && !CatalogItem(&t->blocks,item.id))) return false;
                }
            }
        }
    }
    for(uint32_t i=0;i<h.kilns;i++){
        Station s;
        if(fread(&s,sizeof s,1,file)!=1 || !ValidCell(s.x,s.y,s.z) ||
           !ValidStack(s.fuel) || !ValidStack(s.input) || !ValidStack(s.output) ||
           (unsigned)s.heat>8 || !(s.progress>=0 && s.progress<2)) return false;
        Kiln *k=OpenKiln(items,t,s.x,s.y,s.z);
        if(!k) return false;
        k->heat=s.heat; k->progress=s.progress;
        k->fuel=s.fuel; k->input=s.input; k->output=s.output;
    }
    if(fgetc(file)!=EOF || ferror(file)) return false;
    t->ox=h.ox; t->oz=h.oz;
    GenerateRegion(t);
    t->spawn=h.position;
    if(Occupied(t,t->spawn,BODY_RADIUS,BODY_HEIGHT)) return false;
    FreeMachines(&g->machines);
    FreeTerrain(&g->terrain);
    FreeKilns(&g->items);
    g->terrain=*t;
    g->items.chest=NULL;
    g->items.kilns=items->kilns;
    SpawnPlayer(g);
    g->player.heading=g->player.yaw=h.yaw;
    g->player.firstPerson=(h.flags&FIRST_PERSON)!=0;
    g->player.creative=(h.flags&CREATIVE)!=0;
    if(g->player.creative && (h.flags&FLYING)) SetFlight(&g->player,true);
    g->view.pitch=h.pitch;
    g->life.clock=h.clock;
    return true;
}

bool RestoreWorld(RelayGame *g,const char *path)
{
    FILE *file=fopen(path,"rb");
    if(!file) return false;
    Terrain *t=MemAlloc(sizeof *t);
    Items items={0};
    if(t) memset(t,0,sizeof *t);
    bool ok=t && ReadWorld(file,g,t,&items);
    if(!ok){
        if(t) FreeTerrain(t);
        FreeKilns(&items);
    }
    MemFree(t);
    fclose(file);
    return ok;
}
