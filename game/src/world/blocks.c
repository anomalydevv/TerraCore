#include "world/blocks.h"
#include "raylib.h"
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "third_party/jsmn.h"

static const char *roles[]={"air","grass","dirt","stone","copper","wood","needles","plank","bench","coal","iron","titanium","diamond","gold","furnace","tableEnd","tableZ","tableZEnd","wool","bed","bedHead","bedW","bedWHead","bedS","bedSHead","bedN","bedNHead","torch","lump","tnt","lighter","flint","bucket","waterBucket","sand","gravel","snow","shaft","cogwheel","largeCogwheel","handCrank","waterWheel","largeWaterWheel","pump","motor","press","pipe","tank","glass","copperPlate","ironPlate","wrench","kelp","driedKelp","belt","funnel","chest","masonry","door","doorTop","stalagmite","stalactite","calcite","glowcap","cactus","buildCrafter","pillar0","pillar1","pillar2","pillar3","pillar4","pillar5","pillar6","pillar7","pillar8","pillar9","joinery0","joinery1","joinery2","joinery3","joinery4","joinery5","joinery6","joinery7","joinery8","joinery9","ashlar","stonestairs","balustrade","plinth","rosette","lava","lavaBucket","boiler","steamEngine","steamHead","frictionHeater","ironBlock","titaniumBlock","rawFish","cookedFish","sapling","saw","depot","zombieEgg","vampireEgg","cowEgg","pigEgg","sheepEgg","rabbitEgg","bloom0","bloom1","bloom2","bloom3","bloom4","bloom5","bloom6","bloom7","bloom8","bloom9","bloom10","bloom11","dye0","dye1","dye2","dye3","dye4","dye5","fleece0","fleece1","fleece2","fleece3","fleece4","fleece5","quilt0","quilt1","quilt2","quilt3","quilt4","quilt5","launcher","basin","whisk","mixer","filterList","shears","wire","coil","cable","breaker","bulb","oil","oilPail","kapok","canopy","fern","coral","jungle","zinc","crystalBlock","cell","nano","fan"};
_Static_assert(sizeof roles/sizeof roles[0]==ROLE_COUNT,"Missing block role");
static const char *tiles[]={"grass","soil","slate","copper","none","bark","pine","rings","boards","bench","coal","patina","iron","titanium","diamond","gold","oven","brick","sand","gravel","snow","masonry","lava","ironBlock","titaniumBlock"};

static int Index(const char **names,int count,const char *key)
{
    for(int i=0;i<count;i++) if(!strcmp(names[i],key)) return i;
    return -1;
}

static bool Parse(BlockFactory *f,char *src)
{
    jsmn_parser parser;
    jsmn_init(&parser);
    jsmntok_t tok[4096];
    int count=jsmn_parse(&parser,src,strlen(src),tok,4096);
    if(count<1 || tok[0].type!=JSMN_ARRAY || tok[0].size!=ROLE_COUNT) return false;
    bool seen[ROLE_COUNT]={0};
    int i=1;
    for(int row=0;row<ROLE_COUNT;row++){
        if(i>=count || tok[i].type!=JSMN_OBJECT) return false;
        int fields=tok[i++].size;
        BlockDef b={.role=-1,.top=-1,.side=-1,.seconds=-1};
        int id=-1;
        for(int j=0;j<fields;j++){
            if(i+1>=count || tok[i].type!=JSMN_STRING) return false;
            jsmntok_t k=tok[i++],v=tok[i++];
            src[k.end]=src[v.end]=0;
            char *key=src+k.start,*val=src+v.start,*end;
            if(v.type==JSMN_PRIMITIVE){
                if(!strcmp(key,"id")){
                    long n=strtol(val,&end,10);
                    if(n<0 || n>255) return false;
                    id=(int)n;
                }else if(!strcmp(key,"drop") || !strcmp(key,"emission") || !strcmp(key,"flammable") || !strcmp(key,"itemOnly")){
                    long n=strtol(val,&end,10);
                    if(n<0 || n>255) return false;
                    if(!strcmp(key,"drop")) b.drop=n;
                    else if(!strcmp(key,"emission")){
                        if(n>15) return false;
                        b.emission=n;
                    }else if(!strcmp(key,"flammable")) b.flammable=n!=0;
                    else b.itemOnly=n!=0;
                }else if(!strcmp(key,"breakSeconds")) b.seconds=strtof(val,&end);
                else return false;
                if(*end || end==val) return false;
            }else if(v.type==JSMN_STRING){
                if(!strcmp(key,"role")) b.role=Index(roles,ROLE_COUNT,val);
                else if(!strcmp(key,"name") && strlen(val)<sizeof b.name) strcpy(b.name,val);
                else if(!strcmp(key,"texture")) b.top=Index(tiles,sizeof tiles/sizeof tiles[0],val);
                else if(!strcmp(key,"side")){
                    b.side=Index(tiles,sizeof tiles/sizeof tiles[0],val);
                    if(b.side<0 || b.side==4) return false;
                }else return false;
            }else return false;
        }
        if(id<0 || (id>=9 && id<=19) || (id>=27 && id<=54) || f->byId[id].name[0] || b.role<0 || seen[b.role] || !b.name[0] ||
           b.top<0 || !isfinite(b.seconds) || (id==0)!=(b.role==AIR) ||
           (id==0 ? b.top!=4 || b.seconds!=0 : b.top==4 || b.seconds<=0)) return false;
        if(!b.drop) b.drop=id;
        if(b.side<0) b.side=b.top;
        seen[b.role]=true;
        f->id[b.role]=(unsigned char)id;
        f->byId[id]=b;
    }
    for(int r=0;r<ROLE_COUNT;r++)
        if(!f->byId[f->byId[f->id[r]].drop].name[0]) return false;
    for(int r=SHAFT;r<=PRESS;r++) for(int axis=1;axis<(r==CRANK?6:3);axis++){
        int id=MachineId(f,r,axis);
        if(f->byId[id].name[0]) return false;
        f->byId[id]=f->byId[f->id[r]];
        f->byId[id].axis=axis;
    }
    for(int axis=2;axis<=8;axis++) if(axis%3!=1){
        BlockDef *b=&f->byId[MachineId(f,SAW,axis)];
        if(b->name[0]) return false;
        *b=f->byId[f->id[SAW]];
        b->axis=axis;
    }
    for(int axis=1;axis<=2;axis++){
        BlockDef *b=&f->byId[MachineId(f,COIL,axis)];
        if(b->name[0]) return false;
        *b=f->byId[f->id[COIL]];
        b->axis=axis;
    }
    for(int r=STEAM_ENGINE;r<=MIXER;r++){
        if(r>HEATER && r!=MIXER) continue;
        BlockDef *b=&f->byId[MachineId(f,r,2)];
        if(b->name[0]) return false;
        *b=f->byId[f->id[r]];
        b->axis=2;
    }
    for(int axis=1;axis<=4;axis++){
        BlockDef *wall=&f->byId[WALL_TORCH+axis];
        if(wall->name[0]) return false;
        *wall=f->byId[f->id[TORCH]];
        wall->axis=axis;
    }
    for(int r=BELT;r<DOOR_TOP;r++) if(IsFixture(r)){
        for(int i=1;i<4;i++){
            BlockDef *b=&f->byId[OrientedId(f,r,i)];
            if(b->name[0]) return false;
            *b=f->byId[f->id[r]];
            b->axis=i;
        }
    }
    return i==count;
}

bool LoadBlocks(BlockFactory *f,const char *path)
{
    char *src=LoadFileText(path);
    if(!src) return false;
    BlockFactory temp={0};
    bool ok=Parse(&temp,src);
    UnloadFileText(src);
    if(ok) *f=temp;
    return ok;
}
