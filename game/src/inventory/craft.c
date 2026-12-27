#include "inventory/craft.h"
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
    {-FUNNEL,1,true,"F.F" "FFF" ".F."},
    {-FILTER_LIST,1,true,"III" "IUI" "III"},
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
    {-SAPLING,1,false,"LL.""I..""..."},
    {-GRASS,1,false,"L..d....."},
    {-DIRT,1,false,"LL.S....."},
    {-STONE,1,false,"gg.gg...."},
    {-COPPER,1,false,"mS......."},
    {-WOOD,1,false,"PP.PI...."},
    {-NEEDLES,1,false,"lL......."},
    {-COAL,1,false,"CS......."},
    {-IRON,1,false,"FS......."},
    {-TITANIUM,1,false,"TS......."},
    {-DIAMOND,1,false,"DS......."},
    {-GOLD_ORE,1,false,"oS......."},
    {-WOOL,1,false,"LY.YL...."},
    {-LUMP,1,false,"WI......."},
    {-TNT,1,true,"CgCgCgCgC"},
    {-FLINT,1,false,"gg.S....."},
    {-WATER_BUCKET,1,false,"ss..b...."},
    {-SAND,1,false,"zK......."},
    {-GRAVEL,1,false,"SK.S....."},
    {-SNOW,1,false,"UU.HH...."},
    {-MOTOR,1,true,"NDNGAGNVN"},
    {-GLASS,1,false,"gC......."},
    {-COPPER_PLATE,1,false,"mm.K....."},
    {-IRON_PLATE,1,false,"FF.K....."},
    {-KELP,1,false,"Ls......."},
    {-DRIED_KELP,1,false,"kC......."},
    {-STALAGMITE,1,false,".S.SS...."},
    {-STALACTITE,1,false,"SS..K...."},
    {-CALCITE,1,false,"SS.ss...."},
    {-GLOWCAP,1,false,"LC.s....."},
    {-CACTUS,1,false,"Lg.LL...."},
    {-LAVA_BUCKET,1,false,"CC.bK...."},
    {-RAW_FISH,1,false,"kk.s....."},
    {-COOKED_FISH,1,false,"fC......."},
    {27,1,false,"cC......."},
    {28,1,false,"iC......."},
    {29,1,false,"tC......."},
    {30,1,false,"jC......."},
    {31,1,false,"qC......."},
    {53,1,false,"LY.L....."},
    {54,1,false,"aC......."},
    {-BASIN,1,true,"...F.FFFF"},
    {-WHISK,1,true,".F.NFNNNN"},
    {-MIXER,1,true,".G..P..Q."},
    {-LAUNCHER,1,true,"NNNBxBIF."},
    {-ZOMBIE_EGG,1,true,"ULULCLUaU"},
    {-VAMPIRE_EGG,1,true,"ULULKLUaU"},
    {-COW_EGG,1,true,"ULULWLUaU"},
    {-PIG_EGG,1,true,"ULULPLUaU"},
    {-SHEEP_EGG,1,true,"ULULYLUaU"},
    {-RABBIT_EGG,1,true,"ULULsLUaU"},
    {-PILLAR0,1,true,"SSSSHIS.."},
    {-PILLAR1,1,true,"SSSSHI.S."},
    {-PILLAR2,1,true,"SSSSHISS."},
    {-PILLAR3,1,true,"SSSSHI..S"},
    {-PILLAR4,1,true,"SSSSHIS.S"},
    {-PILLAR5,1,true,"SSSSHI.SS"},
    {-PILLAR6,1,true,"SSSSHISSS"},
    {-PILLAR7,1,true,"SSSSHIKI."},
    {-PILLAR8,1,true,"SSSSHIKP."},
    {-PILLAR9,1,true,"SSSSHIKS."},
    {-JOINERY0,1,true,"PPPPHIP.."},
    {-JOINERY1,1,true,"PPPPHI.P."},
    {-JOINERY2,1,true,"PPPPHIPP."},
    {-JOINERY3,1,true,"PPPPHI..P"},
    {-JOINERY4,1,true,"PPPPHIP.P"},
    {-JOINERY5,1,true,"PPPPHI.PP"},
    {-JOINERY6,1,true,"PPPPHIPPP"},
    {-JOINERY7,1,true,"PPPPHIKI."},
    {-JOINERY8,1,true,"PPPPHIKP."},
    {-JOINERY9,1,true,"PPPPHIKS."},
    {-ASHLAR,1,true,"SSSSHIFI."},
    {-STONE_STAIRS,1,true,"SSSSHIFP."},
    {-BALUSTRADE,1,true,"SSSSHIFS."},
    {-PLINTH,1,true,"SSSSHIFK."},
    {-ROSETTE,1,true,"SSSSHIFC."},
    {-BLOOM6,1,false,"LC.dd...."},
    {-DYE0,2,false,"!........"},
    {-BLOOM7,1,false,"LK.dd...."},
    {-DYE1,2,false,"@........"},
    {-BLOOM8,1,false,"LP.dd...."},
    {-DYE2,2,false,"$........"},
    {-BLOOM9,1,false,"LS.dd...."},
    {-DYE3,2,false,"%........"},
    {-BLOOM10,1,false,"LY.dd...."},
    {-DYE4,2,false,"&........"},
    {-BLOOM11,1,false,"LI.dd...."},
    {-DYE5,2,false,"?........"},
    {-BLOOM0,1,false,"LC.d....."},
    {-DYE0,2,false,"0........"},
    {-FLEECE0,1,false,"Ue......."},
    {-QUILT0,1,true,"666PPP..."},
    {-BLOOM1,1,false,"LK.d....."},
    {-DYE1,2,false,"1........"},
    {-FLEECE1,1,false,"Uv......."},
    {-QUILT1,1,true,"777PPP..."},
    {-BLOOM2,1,false,"LP.d....."},
    {-DYE2,2,false,"2........"},
    {-FLEECE2,1,false,"Uh......."},
    {-QUILT2,1,true,"888PPP..."},
    {-BLOOM3,1,false,"LS.d....."},
    {-DYE3,2,false,"3........"},
    {-FLEECE3,1,false,"Un......."},
    {-QUILT3,1,true,"999PPP..."},
    {-BLOOM4,1,false,"LY.d....."},
    {-DYE4,2,false,"4........"},
    {-FLEECE4,1,false,"Up......."},
    {-QUILT4,1,true,"ZZZPPP..."},
    {-BLOOM5,1,false,"LI.d....."},
    {-DYE5,2,false,"5........"},
    {-FLEECE5,1,false,"Ur......."},
    {-QUILT5,1,true,"JJJPPP..."},
    {-QUILT0,1,false,"Ee......."},
    {-QUILT1,1,false,"Ev......."},
    {-QUILT2,1,false,"Eh......."},
    {-QUILT3,1,false,"En......."},
    {-QUILT4,1,false,"Ep......."},
    {-QUILT5,1,false,"Er......."},
    {-SHEARS,1,false,".F.F....."},
    {-COIL,1,true,"wwwFAFwww"},
    {-CABLE,4,true,".U.UwU.U."},
    {-BREAKER,1,true,".I.FwF.S."},
    {-BULB,1,true,"HHHHwH.F."},
    {-CRYSTAL_BLOCK,1,true,"DDDDDDDDD"},
    {30,9,false,"~........"},
    {-CELL,1,true,".w.m#m.F."},
    {-NANO,1,true,"HwH#~#HTH"},
    {-FAN,1,true,".F.FAF.G."},
    {PLANK,4,false,".u......."}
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
    return !Oil(role) && role!=LAVA && role!=STEAM_HEAD && role!=DOOR_TOP && (!IsBed(role) || role==BED) && (!IsTable(role) || role==BENCH);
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
    case 'd':return f->id[DIRT];
    case 'l':return f->id[SAPLING];
    case 'z':return f->id[GRAVEL];
    case 'g':return f->id[SAND];
    case 'm':return 27;
    case 'o':return 31;
    case 's':return f->id[SNOW];
    case 'b':return f->id[BUCKET];
    case 'k':return f->id[KELP];
    case 'f':return f->id[RAW_FISH];
    case 'c':return f->id[COPPER];
    case 'i':return f->id[IRON];
    case 't':return f->id[TITANIUM];
    case 'j':return f->id[DIAMOND];
    case 'q':return f->id[GOLD_ORE];
    case 'a':return 53;
    case 'x':return f->id[TNT];
    case '!':return f->id[BLOOM6];
    case '@':return f->id[BLOOM7];
    case '$':return f->id[BLOOM8];
    case '%':return f->id[BLOOM9];
    case '&':return f->id[BLOOM10];
    case '?':return f->id[BLOOM11];
    case '0':return f->id[BLOOM0];
    case 'e':return f->id[DYE0];
    case '6':return f->id[FLEECE0];
    case '1':return f->id[BLOOM1];
    case 'v':return f->id[DYE1];
    case '7':return f->id[FLEECE1];
    case '2':return f->id[BLOOM2];
    case 'h':return f->id[DYE2];
    case '8':return f->id[FLEECE2];
    case '3':return f->id[BLOOM3];
    case 'n':return f->id[DYE3];
    case '9':return f->id[FLEECE3];
    case '4':return f->id[BLOOM4];
    case 'p':return f->id[DYE4];
    case 'Z':return f->id[FLEECE4];
    case '5':return f->id[BLOOM5];
    case 'r':return f->id[DYE5];
    case 'J':return f->id[FLEECE5];
    case 'R':return f->id[IRON_BLOCK];
    case 'V':return f->id[TITANIUM_BLOCK];
    case 'X':return f->id[BENCH];
    case 'Y':return f->id[DRIED_KELP];
    case 'Q':return f->id[WHISK];
    case 'G':return f->id[COG];
    case 'B':return f->id[PIPE];
    case 'M':return f->id[COPPER_PLATE];
    case 'N':return f->id[IRON_PLATE];
    case 'H':return f->id[GLASS];
    case 'A':return f->id[SHAFT];
    case 'O':return f->id[WHEEL];
    case 'E':return f->id[BED];
    case 'U':return f->id[WOOL];
    case 'u':return f->id[KAPOK];
    case 'W':return f->id[WOOD];
    case 'P':return f->id[PLANK];
    case 'L':return f->id[NEEDLES];
    case 'S':return f->id[STONE];
    case 'K':return f->id[FLINT];
    case 'I':return STICK;
    case 'C':return f->id[LUMP];
    case '#':return f->id[ZINC];
    case '~':return f->id[CRYSTAL_BLOCK];
    case 'w':return f->id[WIRE];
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
    if((unsigned)grid[4]<256 && Fleece(f->byId[grid[4]].role)){
        bool frame=true;
        for(int j=0;j<9;j++) if(j!=4 && grid[j]!=STICK) frame=false;
        if(frame) for(int j=0;j<RECIPE_COUNT;j++) if(recipes[j].output==-FILTER_LIST) return j;
    }
    int cable[9];
    for(int j=0;j<9;j++) cable[j]=grid[j]==f->id[WIRE] && j==4 ? 1 :
        (j%2 && (grid[j]==f->id[WOOL] || ((unsigned)grid[j]<256 && Fleece(f->byId[grid[j]].role)))) ? 1 : !grid[j] && j!=4 && !(j%2);
    int matches=0;
    for(int j=0;j<9;j++) matches+=cable[j];
    if(matches==9) for(int j=0;j<RECIPE_COUNT;j++) if(recipes[j].output==-CABLE) return j;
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
    return id==f->id[LUMP]?8:(id==f->id[WOOD] || id==f->id[KAPOK])?3:id==f->id[PLANK]?1:0;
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
