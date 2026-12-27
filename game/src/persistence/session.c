#include "persistence/session.h"
#include "persistence/save.h"
#include "persistence/population.h"
#include <math.h>
#include "raymath.h"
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
enum { FIRST_PERSON=1, CREATIVE=2, FLYING=4, WORKSHOP=8, STORAGE_BINS=16, STEAM_DATA=32, SORTING=64, CREATURES=128, CIRCUITS=256 };
typedef struct { int x,y,z,id; } Edit;
// Keep kiln records in the original two-integer format.
typedef struct { int id,count; } LegacyStack;
typedef struct { int x,y,z,heat; LegacyStack fuel,input,output; float progress; } Station;

static int BinCount(int role)
{
    return role==CHEST?CHEST_SLOTS:role==BASIN?BOWL_SLOTS:role==FUNNEL?1:0;
}

static bool WriteBins(FILE *file,const Change *e,int count)
{
    for(int i=0;i<count;i++){
        Stack item=e->storage?e->storage[i]:(Stack){0};
        unsigned char record[2+FILTER_SIZE]={item.id,item.count};
        if(item.count) memcpy(record+2,item.allow,FILTER_SIZE);
        if(fwrite(record,sizeof record,1,file)!=1) return false;
    }
    return true;
}

static bool WriteWorld(FILE *file,const void *data)
{
    const RelayGame *g=data;
    const Terrain *t=&g->terrain;
    Header h={{'R','W','D',t->legacy?1:t->watersheds?(t->rareFalls?4:3):2},t->seed,0,0,t->ox,t->oz,g->player.position,
              g->player.yaw,g->view.pitch,g->life.clock,g->player.firstPerson?FIRST_PERSON:0};
    h.flags|=WORKSHOP|STORAGE_BINS|STEAM_DATA|SORTING|CIRCUITS;
    if(g->life.populationReady) h.flags|=CREATURES;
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
        if(e->id>0 && Electric(t->blocks.byId[e->id].role)){
            int link[4]={e->connected,e->wireX,e->wireY,e->wireZ};
            if(fwrite(link,sizeof link,1,file)!=1) return false;
        }
        if(e->id>0 && !WriteBins(file,e,BinCount(t->blocks.byId[e->id].role))) return false;
    }
    for(Kiln *k=g->items.kilns;k;k=k->next){
        Station record={k->x,k->y,k->z,k->heat,{k->fuel.id,k->fuel.count},{k->input.id,k->input.count},{k->output.id,k->output.count},k->progress};
        if(fwrite(&record,sizeof record,1,file)!=1) return false;
    }
    return !(h.flags&CREATURES) || WritePopulation(file,&g->life);
}

bool SaveWorld(const RelayGame *g,const char *path)
{
    return WriteSave(path,WriteWorld,g);
}

static bool ValidCell(int x,int y,int z)
{
    return x>=-100000000 && x<=100000000 && z>=-100000000 && z<=100000000 && (unsigned)y<HEIGHT;
}

static bool ValidStack(LegacyStack s)
{
    return (unsigned)s.id<=255 && (unsigned)s.count<=STACK && !!s.id==!!s.count;
}

static bool ReadWorld(FILE *file,RelayGame *g,Terrain *t,Items *items)
{
    Header h;
    if(fread(&h,sizeof h,1,file)!=1 || memcmp(h.magic,"RWD",3) || (h.magic[3]!=1 && h.magic[3]!=2 && h.magic[3]!=3 && h.magic[3]!=4) ||
       !ValidCell(h.ox,0,h.oz) || h.ox%CHUNK || h.oz%CHUNK ||
       !isfinite(h.yaw) || !isfinite(h.pitch) || !(h.clock>=0 && h.clock<=1) ||
       !(h.position.x>=BODY_RADIUS && h.position.x<=SIDE*BLOCK-BODY_RADIUS &&
         h.position.z>=BODY_RADIUS && h.position.z<=SIDE*BLOCK-BODY_RADIUS &&
         h.position.y>=0 && h.position.y<HEIGHT*BLOCK+10)) return false;
    if(!LoadBlocks(&t->blocks,"assets/blocks.json")) return false;
    t->seed=h.seed;
    t->legacy=h.magic[3]==1;
    t->watersheds=h.magic[3]>=3;
    t->rareFalls=h.magic[3]==4;
    // Changes and stations use absolute coordinates. Apply before shifting the origin.
    for(uint32_t i=0;i<h.changes;i++){
        Edit e;
        if(fread(&e,sizeof e,1,file)!=1 || !ValidCell(e.x,e.y,e.z)) return false;
        // Door rendering and interaction derive facing from the bottom half.
        if(!(h.flags&CIRCUITS) && e.id>=241 && e.id<=243) e.id=t->blocks.id[DOOR_TOP];
        if(
           (e.id!=WATER_EDIT && ((unsigned)e.id>255 || !t->blocks.byId[e.id].name[0] || t->blocks.byId[e.id].itemOnly)) ||
           !RecordChange(t,e.x,e.y,e.z,e.id)) return false;
        if(h.flags&WORKSHOP){
            float state;
            if(fread(&state,sizeof state,1,file)!=1 || !(state>=0 && state<=1000)) return false;
            Change *edit=CellEdit(t,e.x,e.y,e.z);
            edit->state=state;
            int r=e.id>0?t->blocks.byId[e.id].role:AIR;
            if((r==BASIN && state!=0 && state!=1 && state!=2) || (r==DOOR && state>1) || (r==PIPE && state>63) || (r==SHAFT && state>48)) return false;
            if(r==MOTOR && state>512+MOTOR_OFFSET) return false;
            if(r==BOILER && (h.flags&STEAM_DATA)){
                float fields[2];
                if(fread(fields,sizeof fields,1,file)!=1 || !(fields[0]>=0 && fields[0]<=100)
                   || !(fields[1]>=0 && fields[1]<=BURST_BAR)) return false;
                edit->temperature=fields[0];
                edit->pressure=fields[1];
            }
            if((h.flags&CIRCUITS) && Electric(r)){
                int link[4];
                if(fread(link,sizeof link,1,file)!=1 || (unsigned)link[0]>1 ||
                   (Battery(r) && state>(r==NANO?900:15)) || (r==BREAKER && state!=0 && state!=1)) return false;
                if(link[0]){
                    if(r==BULB || !ValidCell(link[1],link[2],link[3]) ||
                       Vector3DistanceSqr((Vector3){e.x-link[1],e.y-link[2],e.z-link[3]},(Vector3){0})>576) return false;
                    edit->connected=true;
                    edit->wireX=link[1]; edit->wireY=link[2]; edit->wireZ=link[3];
                }
            }
            if(r==FUNNEL && state!=0 && state!=1) return false;
            int bins=h.flags&SORTING?BinCount(r):r==CHEST && (h.flags&STORAGE_BINS)?CHEST_SLOTS:0;
            if(bins && !OpenChest(edit)) return false;
            for(int j=0;j<bins;j++){
                Stack *slot=edit->storage+j;
                if(h.flags&SORTING){
                    unsigned char record[2+FILTER_SIZE];
                    if(fread(record,sizeof record,1,file)!=1 || record[1]>STACK || !!record[0]!=!!record[1]) return false;
                    *slot=ItemStack(record[0],record[1]);
                    for(int k=0;k<FILTER_SIZE;k++) if(record[k+2]){
                        if(slot->id!=t->blocks.id[FILTER_LIST] || !CatalogItem(&t->blocks,record[k+2])) return false;
                        slot->allow[k]=record[k+2];
                    }
                }else{
                    LegacyStack item;
                    if(fread(&item,sizeof item,1,file)!=1 || !ValidStack(item)) return false;
                    *slot=ItemStack(item.id,item.count);
                }
                if(!slot->count) continue;
                if(!CatalogItem(&t->blocks,slot->id) || (r==FUNNEL && slot->count!=1)) return false;
                int role=t->blocks.byId[slot->id].role;
                if(r==BASIN && (j==BOWL_DYE ? role<DYE0 || role>DYE5 :
                    !Fleece(role) && !(j==BOWL_WOOL && role==WOOL))) return false;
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
        k->fuel=ItemStack(s.fuel.id,s.fuel.count); k->input=ItemStack(s.input.id,s.input.count); k->output=ItemStack(s.output.id,s.output.count);
    }
    Population population={0};
    if((h.flags&CREATURES) && !ReadPopulation(file,&population)) return false;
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
    g->life.populationReady=(h.flags&CREATURES)!=0;
    if(g->life.populationReady) ApplyPopulation(&g->life,&population);
    else if(g->life.perch.meshes) ResetLife(&g->life,t);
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
