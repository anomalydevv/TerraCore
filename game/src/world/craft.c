#include "world/craft.h"
#include <string.h>
#include <math.h>

// Nine cells, independent of their offset. Mirroring preserves handed recipes.
// Each material tier has the same seven shapes and consecutive gear IDs.
#define GEAR_SET(base,M) \
    {base,  1,true,"." M "." ".I." ".I."}, \
    {base+1,1,true,M M M     ".I." ".I."}, \
    {base+2,1,true,"." M "." "." M "." ".I."}, \
    {base+3,1,true,M M M     M "." M "..."}, \
    {base+4,1,true,M "." M   M M M    M M M}, \
    {base+5,1,true,M M M     M "." M  M "." M}, \
    {base+6,1,true,"..."     M "." M  M "." M}

const Recipe recipes[RECIPE_COUNT]={
    {PLANK,4,false,"..."".W." "..."},
    {BENCH,1,false,"PP.""PP.""..."},
    {STICK,4,true,".P."".P."".P."},
    {SHOVEL,1,true,".P."".I."".I."},
    {PICK,1,true,"PPP"".I."".I."},
    {SWORD,1,true,".P."".P."".I."},
    {ROCK_SHOVEL,1,true,".S."".I."".I."},
    {ROCK_PICK,1,true,"SSS"".I."".I."},
    {ROCK_SWORD,1,true,".S."".S."".I."},
    {HELMET,1,false,"LLL""L.L""..."},
    {VEST,1,false,"L.L""LLL""LLL"},
    {LEGS,1,false,"LLL""L.L""L.L"},
    {BOOTS,1,false,"...""L.L""L.L"},
    {-FURNACE,1,false,"SSSSCSSSS"},
    GEAR_SET(32,"F"),
    GEAR_SET(39,"T"),
    GEAR_SET(46,"D"),
    {-BED,1,true,"UUUPPP..."},
    {-TORCH,4,false,".C..I...."},
    {-LIGHTER,1,false,"KS......."},
    {-BUCKET,1,false,"F.F.F...."},
    {-SHAFT,1,false,".F..F...."},
    {-COG,1,false,"AP......."},
    {-LARGE_COG,1,false,"PAP......"},
    {-CRANK,1,false,"PPP.A...."},
    {-WHEEL,1,true,"PPP" "PAP" "PPP"},
    {-LARGE_WHEEL,1,true,"PPP" "POP" "PPP"},
    {-PRESS,1,true,"FGF" ".A." "FFF"},
    {-PIPE,4,true,"MMM" "..." "MMM"},
    {-PUMP,1,true,".G." "BNB" ".A."},
    {-TANK,1,true,"MMM" "H.H" "MMM"},
    {-BUILDER,1,false,"F.F" ".X." "..."},
    {-WRENCH,1,false,"F.F" ".F." ".I."},
    {-BELT,1,false,"YYY" "LLL" "..."},
    {-DEPOT,1,false,"FFF" ".P." "PPP"},
    {-FUNNEL,1,false,"Y.Y" "YLY" ".L."},
    {-CHEST,1,false,"PPP" "P.P" "PPP"},
    {-MASONRY,4,false,"SS." "SS." "..."},
    {-DOOR,1,false,"PP." "PP." "PP."},
    {-BOILER,1,true,"MMM" "N.N" "MMM"},
    {-STEAM_ENGINE,1,true,".A." "NGN" "MBM"},
    {-HEATER,1,true,"MMM" "SAS" "SSS"},
    {-IRON_BLOCK,1,true,"FFFFFFFFF"},
    {-TITANIUM_BLOCK,1,true,"TTTTTTTTT"},
    {28,9,false,"R........"},
    {29,9,false,"V........"},
    {BENCH,1,true,"PPP""P.P""..."},
    {STICK,3,false,"P..""P..""..."},
    {-SAW,1,true,"NNN""GAG""PPP"},
    {-SAPLING,1,false,"LL.""I..""..."}
};

const char *ItemName(const BlockFactory *f,int id)
{
    static const char *names[]={"Stick","Wood shovel","Wood pick","Wood sword","Stone shovel","Stone pick","Stone sword","Leaf helm","Leaf vest","Leaf guards","Leaf boots","Iron shovel","Iron pick","Iron sword","Iron helm","Iron vest","Iron guards","Iron boots","Titanium shovel","Titanium pick","Titanium sword","Titanium helm","Titanium vest","Titanium guards","Titanium boots","Diamond shovel","Diamond pick","Diamond sword","Diamond helm","Diamond vest","Diamond guards","Diamond boots"};
    static const char *bars[]={"Copper ingot","Iron ingot","Titanium ingot","Diamond ingot","Gold ingot"};
    if(id>=9 && id<=19) return names[id-9];
    if(id>=27 && id<=31) return bars[id-27];
    if(id>=32 && id<=52) return names[id-32+11];
    if(id==53 || id==54) return id==53?"Raw meat":"Roast";
    return f->byId[id].name;
}

bool CatalogItem(const BlockFactory *f,int id)
{
    if(id<=0 || id>255 || f->byId[id].axis || !*ItemName(f,id)) return false;
    int role=f->byId[id].role;
    return role!=LAVA && role!=STEAM_HEAD && role!=DOOR_TOP && (!IsBed(role) || role==BED) && (!IsTable(role) || role==BENCH);
}

int Grade(int id)
{
    if(id>=32 && id<=52) return 2+(id-32)/7;
    return id>=13 && id<=15 ? 1 : 0;
}

int ToolKind(int id)
{
    if(id>=10 && id<=15) return 1+(id-10)%3;
    if(id>=32 && id<=52 && (id-32)%7<3) return 1+(id-32)%7;
    return 0;
}

int ArmorIndex(int id)
{
    if(id>=16 && id<=19) return id-16;
    if(id>=32 && id<=52 && (id-32)%7>=3) return (id-32)%7-3;
    return -1;
}

int Ingredient(const BlockFactory *f,char c)
{
    switch(c){
    case 'R':return f->id[IRON_BLOCK];
    case 'V':return f->id[TITANIUM_BLOCK];
    case 'X':return f->id[BENCH];
    case 'Y':return f->id[DRIED_KELP];
    case 'G':return f->id[COG];
    case 'B':return f->id[PIPE];
    case 'M':return f->id[COPPER_PLATE];
    case 'N':return f->id[IRON_PLATE];
    case 'H':return f->id[GLASS];
    case 'A':return f->id[SHAFT];
    case 'O':return f->id[WHEEL];
    case 'U':return f->id[WOOL];
    case 'W':return f->id[WOOD];
    case 'P':return f->id[PLANK];
    case 'L':return f->id[NEEDLES];
    case 'S':return f->id[STONE];
    case 'K':return f->id[FLINT];
    case 'I':return STICK;
    case 'C':return f->id[LUMP];
    case 'F':return 28;
    case 'T':return 29;
    case 'D':return 30;
    default:return 0;
    }
}

int Product(const BlockFactory *f,const Recipe *r)
{
    if(r->output<0) return f->id[-r->output];
    return r->output<STICK ? f->id[r->output] : r->output;
}

static void Normalize(const int src[9],int dst[9],bool flip)
{
    int x0=3,y0=3,x1=0;
    for(int i=0;i<9;i++) if(src[i]){
        if(i%3<x0) x0=i%3;
        if(i%3>x1) x1=i%3;
        if(i/3<y0) y0=i/3;
    }
    memset(dst,0,sizeof(int)*9);
    for(int i=0;i<9;i++) if(src[i])
        dst[3*(i/3-y0)+(flip?x1-i%3:i%3-x0)]=src[i];
}

int MatchRecipe(const int grid[9],const BlockFactory *f)
{
    int actual[9],want[9],pattern[9];
    // The two cog sizes accept their ingredients anywhere in the grid.
    int shafts=0,planks=0,other=0;
    for(int j=0;j<9;j++){
        if(grid[j]==f->id[SHAFT]) shafts++;
        else if(grid[j]==f->id[PLANK]) planks++;
        else if(grid[j]) other++;
    }
    if(shafts==1 && !other && (planks==1 || planks==2)){
        for(int i=0;i<RECIPE_COUNT;i++)
            if(recipes[i].output==-(planks==1?COG:LARGE_COG)) return i;
    }
    Normalize(grid,actual,false);
    for(int i=0;i<RECIPE_COUNT;i++){
        for(int j=0;j<9;j++) pattern[j]=Ingredient(f,recipes[i].pattern[j]);
        for(int flip=0;flip<2;flip++){
            Normalize(pattern,want,flip);
            if(!memcmp(actual,want,sizeof actual)) return i;
        }
    }
    return -1;
}

bool Craft(Items *it,const BlockFactory *f,const Recipe *r,bool bench,bool apply)
{
    if(!bench){
        if(r->bench) return false;
        int x0=3,x1=0,y0=3,y1=0;
        for(int i=0;i<9;i++) if(r->pattern[i]!='.'){
            if(i%3<x0) x0=i%3;
            if(i%3>x1) x1=i%3;
            if(i/3<y0) y0=i/3;
            if(i/3>y1) y1=i/3;
        }
        if(x1-x0>=2 || y1-y0>=2) return false;
    }
    Stack backup[CAPACITY];
    memcpy(backup,it->slots,sizeof backup);
    bool ok=true;
    for(int i=0;i<9;i++){
        int id=Ingredient(f,r->pattern[i]);
        if(!id) continue;
        int k=0;
        while(k<CAPACITY && it->slots[k].id!=id) k++;
        if(k==CAPACITY){ok=false;break;}
        if(!--it->slots[k].count) it->slots[k].id=0;
    }
    if(ok) ok=Collect(it,Product(f,r),r->amount)==0;
    if(!apply || !ok) memcpy(it->slots,backup,sizeof backup);
    return ok;
}

bool Wear(Items *it,int src)
{
    if((unsigned)src>=CAPACITY) return false;
    Stack *s=&it->slots[src];
    int index=ArmorIndex(s->id);
    if((unsigned)index>=4 || it->equipped[index] || !s->count) return false;
    it->equipped[index]=s->id;
    if(!--s->count) s->id=0;
    return true;
}

bool TakeOff(Items *it,int i)
{
    if((unsigned)i>=4 || !it->equipped[i] || Collect(it,it->equipped[i],1)) return false;
    it->equipped[i]=0;
    return true;
}

bool NearbyBench(const Player *p)
{
    Vector3 v=p->position;
    int x=floorf(v.x/BLOCK),y=floorf(v.y/BLOCK),z=floorf(v.z/BLOCK);
    for(int i=-4;i<=4;i++) for(int j=-4;j<=4;j++) for(int k=-3;k<=3;k++)
        if(i*i+j*j+k*k<=16){
            int id=BlockAt(p->terrain,x+i,y+k,z+j);
            if(IsTable(p->terrain->blocks.byId[id].role)) return true;
        }
    return false;
}

int Smelt(const BlockFactory *f,int id)
{
    if(id==53) return 54;
    switch(f->byId[id].role){
    case RAW_FISH:return f->id[COOKED_FISH];
    case KELP:return f->id[DRIED_KELP];
    case SAND:return f->id[GLASS];
    case COPPER:return 27;
    case IRON:return 28;
    case TITANIUM:return 29;
    case DIAMOND:return 30;
    case GOLD_ORE:return 31;
    default:return 0;
    }
}
int Fuel(const BlockFactory *f,int id)
{
    return id==f->id[LUMP]?8:id==f->id[WOOD]?3:id==f->id[PLANK]?1:0;
}

Kiln *OpenKiln(Items *it,const Terrain *t,int x,int y,int z)
{
    x+=t->ox; z+=t->oz;
    for(Kiln *k=it->kilns;k;k=k->next)
        if(k->x==x && k->y==y && k->z==z) return k;
    Kiln *k=MemAlloc(sizeof *k);
    if(k){
        *k=(Kiln){.x=x,.y=y,.z=z,.next=it->kilns};
        it->kilns=k;
    }
    return k;
}

void StepKilns(Items *it,const BlockFactory *f,float dt)
{
    for(Kiln *k=it->kilns;k;k=k->next){
        int out=Smelt(f,k->input.id);
        if(!out || !k->input.count || k->output.count>=STACK || (k->output.count && k->output.id!=out)) continue;
        if(!k->heat){
            if(!k->fuel.count || !Fuel(f,k->fuel.id)) continue;
            k->heat=Fuel(f,k->fuel.id);
            if(!--k->fuel.count) k->fuel.id=0;
        }
        k->progress+=dt;
        if(k->progress>=2.f){
            k->progress-=2.f;
            k->heat--;
            if(!--k->input.count){k->input.id=0;k->progress=0;}
            k->output.id=out;
            k->output.count++;
        }
    }
}

void FreeKilns(Items *it)
{
    while(it->kilns){
        Kiln *next=it->kilns->next;
        MemFree(it->kilns);
        it->kilns=next;
    }
    it->active=NULL;
}
