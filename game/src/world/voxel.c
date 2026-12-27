#include "world/voxel.h"
#include "raymath.h"
#include <string.h>

static float SmoothStep(float a,float b,float x)
{
    float u=Clamp((x-a)/(b-a),0,1);
    return u*u*(3-2*u);
}

static unsigned Hash(unsigned seed, int x, int z)
{
    unsigned h = seed ^ (unsigned)x*0x9e3779b9u ^ (unsigned)z*0x85ebca6bu;
    h = (h ^ (h >> 16))*0x7feb352du;
    h = (h ^ (h >> 15))*0x846ca68bu;
    return h ^ (h >> 16);
}

static float Noise(unsigned seed, int x, int z, int scale)
{
    int i=x/scale-(x%scale<0), j=z/scale-(z%scale<0);
    float u=SmoothStep(0,1,(float)(x-i*scale)/scale);
    float v=SmoothStep(0,1,(float)(z-j*scale)/scale);
    return Lerp(Lerp(Hash(seed,i,j),Hash(seed,i+1,j),u),
                Lerp(Hash(seed,i,j+1),Hash(seed,i+1,j+1),u),v)/4294967296.f;
}

// Interpolate independently seeded horizontal lattice planes in world space.
static float Noise3(unsigned seed,int x,int y,int z,int span,int rise)
{
    unsigned layer=seed+(unsigned)(y/rise)*0x632be59bu;
    return Lerp(Noise(layer,x,z,span),Noise(layer+0x632be59bu,x,z,span),
                SmoothStep(0,rise,y%rise));
}

static bool Cave(unsigned seed,int x,int y,int z,int h)
{
    if(y<3 || (y>=h-5 && (h<=SEA_LEVEL+7 || hypotf(x-SIDE/2,z-SIDE/2)<34))) return false;
    float a=Noise3(seed+1501,x,y,z,14,9)-.5f;
    if(fabsf(a)>.15f) return false;
    float b=Noise3(seed+1807,x,y,z,18,8)-.5f;
    float radius=.063f+.083f*Noise3(seed+2101,x,y,z,8,5);
    radius*=.58f+.42f*SmoothStep(1,8,h-y);
    return a*a+b*b<radius*radius;
}

static int LegacyGround(unsigned seed,int x,int z,bool *rocky)
{
    int c=SIDE/2,base=21+Hash(seed,c,c)%4;
    float dist=hypotf(x-c,z-c);
    float hill=23*Noise(seed,x,z,37)+8*Noise(seed+1,x,z,16)+3*Noise(seed+2,x,z,6);
    float clearing=(1-SmoothStep(12,36,dist))*SmoothStep(0,9,c-z);
    int h=roundf(Lerp(base,Lerp(4+hill,base-4,clearing),SmoothStep(6,30,dist)));
    *rocky=dist>10 && (h>25 || Noise(seed+3,x,z,10)>.73f);
    return h;
}

typedef struct {
    int height,surface,subsoil,depth;
    unsigned density;
    int river;
} Column;

static float Signed(unsigned seed,int x,int z,int size)
{
    return 2*Noise(seed,x,z,size)-1;
}

// Sample in absolute coordinates. Coarse displacement bends the coast and
// ridge lines without introducing dependencies between neighboring chunks.
static Column Land(const Terrain *t,int x,int z)
{
    unsigned s=t->seed;
    if(t->legacy){
        bool rock;
        int h=LegacyGround(s,x,z,&rock);
        return (Column){h,rock?STONE:GRASS,DIRT,rock?0:3,rock?0:100,0};
    }
    int a=x-SIDE/2,b=z-SIDE/2;
    float dist=hypotf(a,b);
    int u=x+roundf(48*Signed(s+41,x,z,140)+11*Signed(s+42,x,z,33));
    int v=z+roundf(49*Signed(s+43,x,z,137)+12*Signed(s+44,x,z,36));
    float land=.68f*Signed(s+7,u,v,430)+.32f*Signed(s+8,u,v,154)
              +.14f*Signed(s+9,u,v,51)+.055f*Signed(s+10,u,v,17);
    float detail=Signed(s+11,x,z,9);
    float rough=Signed(s+12,u,v,27);
    if(t->watersheds){
        // Broad continental shelves, with low-relief meadows between mountain belts.
        float basin=SmoothStep(-.31f,.10f,land);
        float rain=Noise(s+52,u,v,247),temp=Noise(s+54,u,v,298);
        float arid=SmoothStep(.42f,.57f,temp)*SmoothStep(.38f,.57f,1-rain);
        float high=SmoothStep(.54f,.82f,Noise(s+28,u,v,204))*SmoothStep(.03f,.29f,land);
        float ridge=1-fabsf(Signed(s+26,u,v,81));
        float spur=1-fabsf(Signed(s+31,u,v,34));
        float hill=high*(10+28*ridge*ridge+10*spur+4*rough+2.4f*detail);
        float flat=SmoothStep(.32f,.72f,Noise(s+33,u,v,111));
        float dunes=arid*(1.7f*sinf(.132f*x+.069f*z+rough)+.65f*sinf(.23f*x+.1f*z));
        float height=3+20*basin+Clamp(land,0,.56f)*10+hill+
            basin*((1-.87f*flat)*(2.6f*rough+detail)+dunes);
        // Carve deep troughs between submerged ridges, retaining a solid base.
        float seafloor=1.85f+1.35f*rough+.57f*detail+1.85f*spur*spur;
        height+=(seafloor-3)*(1-SmoothStep(0,.55f,basin));
        float side=(Hash(s,5,7)&1)?a:-a;
        if(dist<136){
            float shore=side+5*rough+b*.15f;
            float coast=23+rough*1.5f+detail*.5f-19*SmoothStep(9,61,shore);
            coast+=SmoothStep(17,65,-side)*(6+12*ridge+3*rough+detail);
            height=Lerp(coast,height,SmoothStep(58,136,dist));
            height=Lerp(23,height,SmoothStep(8,21,dist));
            arid*=SmoothStep(35,80,dist);
        }
        // A continuous meandering channel cuts through raised terraces. A lip
        // leaves the last source exposed, so the existing fluid solver pours over it.
        float curve=side+44+11*sinf(b*.039f)+6*rough+15*Signed(s+73,x,z,139)*SmoothStep(50,140,dist);
        float bank=fabsf(remainderf(curve,319));
        float width=4.8f+1.4f*Signed(s+81,x,z,42);
        float valley=SmoothStep(width,33,bank);
        int level=SEA_LEVEL;
        if(bank<34 && dist>16){
            float inland=SmoothStep(20,34,height);
            float reach=cosf((b+65)*.016f)+.21f*Signed(s+119,x,z,100);
            // Keep falls in high catchments, cutting a plunge pool downstream.
            float brink=reach+.026f*Signed(s+273,x,z,9);
            // Select a whole reach, never individual cells. Boundaries between
            // reaches are at the trough of the cosine, away from any lip.
            float apron=1;
            if(t->rareFalls){
                int channel=(int)roundf(curve/319);
                int section=(int)roundf((b+65)*.016f/(2*PI));
                if(Hash(s+302,channel,section)%4) brink=-1;
                apron=SmoothStep(.60f,.85f,brink)*SmoothStep(.03f,.30f,inland);
                height+=apron*(1.25f+.7f*spur);
            }
            int lift=brink>.81f && inland>.22f && rough>-.78f ? 5:0;
            level+=lift;
            float basinDepth=lift?0:2.1f*SmoothStep(.65f,.82f,brink)*inland;
            float bed=level-3.8f+detail*.63f-basinDepth;
            if(t->rareFalls){
                width*=1-apron*(.27f-.12f*spur);
                bed+=apron*(1.3f+.47f*rough);
            }else if(lift) width*=.88f+.1f*spur;
            float slope=SmoothStep(width-1,width+4,bank);
            float cut=Lerp(bed,level+1.6f,slope);
            height=Lerp(fminf(height,cut),height,valley);
            if(lift && bank<width+4) height=Lerp(cut,height,SmoothStep(width+1,width+4,bank));
            if(t->rareFalls && apron>0){
                float shoulder=SmoothStep(width-1,width+3,bank)*(1-SmoothStep(width+3,width+12,bank));
                height=Lerp(height,fmaxf(height,SEA_LEVEL+6+rough*1.3f),shoulder*apron);
            }
        }
        int h=Clamp(roundf(height),2,HEIGHT-4);
        float scree=Noise(s+84,x,z,13)+.13f*detail;
        float snow=SmoothStep(35,54,h+rough*3+detail*2+5*(.5f-temp));
        float grain=.72f*Noise(s+376,x,z,5)+.28f*Noise(s+378,x,z,1);
        if(snow>grain) return (Column){h,SNOW,STONE,1,0,0};
        if(h<=level+1){
            int beach=scree>.61f || h<SEA_LEVEL-5?GRAVEL:SAND;
            return (Column){h,beach,beach,h<4?h-1:3,0,bank<width+2?level:SEA_LEVEL};
        }
        if(h>34+4*rough+grain*5) return (Column){h,scree>.68f?GRAVEL:STONE,STONE,1,0,0};
        if(arid>.27f+.36f*grain && bank>width+3) return (Column){h,SAND,SAND,4,0,0};
        unsigned trees=flat>.72f?10:rain>.52f?96:rain>.29f?49:15;
        if(dist<36 && trees<50) trees=50;
        return (Column){h,GRASS,DIRT,3,trees,0};
    }
    float shelf=SEA_LEVEL+Clamp(land*53,-14,16)+rough*2.1f+detail*.72f;
    // Isolated volcanic islands rise from the deep ocean in loose groups.
    float islands=Noise(s+71,u,v,45)*.69f+Noise(s+72,x,z,19)*.31f;
    float height=fmaxf(shelf,4+31*SmoothStep(.60f,.97f,islands)+detail);
    float ridge=1-fabsf(Signed(s+26,u,v,81));
    float belt=SmoothStep(.43f,.81f,Noise(s+28,u,v,183));
    float peaks=SmoothStep(.01f,.31f,land)*belt*ridge*ridge;
    height+=peaks*(35+9*rough+4*detail);
    float rain=Noise(s+52,u,v,106);
    float temp=Noise(s+54,u,v,173);
    bool dry=temp>.50f && rain<.46f;
    if(dry){
        float wave=.17f*x+.095f*z+rough*1.5f;
        height+=SmoothStep(18,26,height)*(2.25f*sinf(wave)+.72f*sinf(wave*2)+.55f*detail);
    }

    // A sheltered coastal meadow gives the player a dry starting point.
    // The bay opens on a seed-dependent side with a ridge on the inland side.
    if(dist<140){
        unsigned layout=Hash(s,5,7);
        float side=(layout&1)?a:-a;
        float along=b+((int)(layout%29)-14);
        float shore=side+8*rough+detail*2+along*.18f;
        float coast=23+rough*3+detail-16*SmoothStep(8,53,shore);
        float axis=side+43+14*rough+along*.24f;
        float spine=1-SmoothStep(0,37,fabsf(axis));
        float summit=1-SmoothStep(0,66,fabsf(along+34));
        coast+=spine*(13+27*summit+5*detail+6*rough);
        coast=fmaxf(coast,4+25*SmoothStep(.62f,.95f,islands));
        height=Lerp(coast,height,SmoothStep(56,140,dist));
        height=Lerp(23,height,SmoothStep(7,21,dist));
        if(dist<29) dry=false;
    }
    int h=Clamp(roundf(height),3,HEIGHT-4);
    float scree=Noise(s+84,x,z,13)+.13f*detail;
    float snowline=43+15*temp+3*rough;
    if(h>=snowline) return (Column){h,SNOW,STONE,1,0,0};
    if(h<=SEA_LEVEL+1 || (h<=SEA_LEVEL+2 && scree<.32f)){
        int beach=scree>.64f || h<SEA_LEVEL-6?GRAVEL:SAND;
        return (Column){h,beach,beach,3,0,0};
    }
    if(h>36+4*rough) return (Column){h,scree>.67f?GRAVEL:STONE,STONE,1,0,0};
    if(dry) return (Column){h,SAND,SAND,4,0,0};
    if(h>31 && scree>.64f) return (Column){h,GRAVEL,STONE,2,0,0};
    unsigned trees=rain>.52f?100:rain>.3f?45:13;
    if(dist<36 && trees<45) trees=45;
    return (Column){h,GRASS,DIRT,3,trees,0};
}

static unsigned Bucket(int x,int z)
{
    return Hash(7,x/CHUNK-(x%CHUNK<0),z/CHUNK-(z%CHUNK<0))%1024;
}

bool RecordChange(Terrain *t,int x,int y,int z,int id)
{
    x+=t->ox; z+=t->oz;
    t->revision++;
    Change **slot=&t->changes[Bucket(x,z)];
    for(Change *e=*slot;e;e=e->next)
        if(e->x==x && e->y==y && e->z==z){MemFree(e->storage); e->storage=NULL; e->connected=e->powered=e->shorted=false; e->jets=0; e->temperature=e->pressure=0; e->id=id; e->state=0; e->falling=false; return true;}
    Change *e=MemAlloc(sizeof *e);
    if(!e) return false;
    *e=(Change){.x=x,.y=y,.z=z,.id=id,.next=*slot};
    *slot=e;
    return true;
}

void FreeTerrain(Terrain *t)
{
    for(int i=0;i<1024;i++) while(t->changes[i]){
        Change *e=t->changes[i];
        t->changes[i]=e->next;
        MemFree(e->storage);
        MemFree(e);
    }
}

Change *CellEdit(const Terrain *t,int x,int y,int z)
{
    x+=t->ox; z+=t->oz;
    for(Change *e=t->changes[Bucket(x,z)];e;e=e->next)
        if(e->x==x && e->y==y && e->z==z) return e;
    return NULL;
}

bool Changed(const Terrain *t,int x,int y,int z){ return CellEdit(t,x,y,z)!=NULL; }

bool IsRoot(const Terrain *t,int x,int y,int z)
{
    if(BlockAt(t,x,y,z)!=t->blocks.id[WOOD]) return false;
    Change *e=CellEdit(t,x,y,z);
    return e?e->state==PLANTED_ROOT:y==Land(t,t->ox+x,t->oz+z).height;
}

// Compare world-space priorities on both sides of chunk boundaries.
static bool TreeSite(unsigned seed,int x,int z,unsigned rank)
{
    if(rank%85) return false;
    for(int i=-9;i<=9;i++) for(int j=-9;j<=9;j++){
        if(i*i+j*j>=81 || (!i && !j)) continue;
        unsigned other=Hash(seed+13,x+i,z+j);
        if(other%85==0 && (other<rank || (other==rank && (i<0 || (!i && j<0))))) return false;
    }
    return true;
}

// A chamber fits inside its world-space district, including the rough rim.
// Evaluate once per column and keep a rock seal under oceans and the surface.
static float Chamber(unsigned seed,int x,int z)
{
    int i=x/112-(x%112<0),j=z/112-(z%112<0);
    unsigned r=Hash(seed+3719,i,j);
    if(r%100>=44) return -1;
    float dx=(x-112*i-38-(int)((r>>8)%37))/(24.f+(r>>17)%8);
    float dz=(z-112*j-38-(int)((r>>12)%37))/(18.f+(r>>22)%9);
    float radius=1-dx*dx-dz*dz;
    if(radius<-.18f) return -1;
    float rim=.22f*Signed(seed+3721,x,z,7)+.09f*Signed(seed+3722,x,z,3);
    // Exposed ribs and narrow stone bridges break up the dome.
    float rib=SmoothStep(.63f,.88f,Noise(seed+3723,x,z,6));
    return radius+rim-rib*1.18f;
}

// Offset successive layers to make inclined, broken veins rather than cubes.
static int Mineral(unsigned seed,int x,int y,int z)
{
    if(y<1 || y>36) return STONE;
    int u=x+y/2,v=z-y/3;
    unsigned vein=Hash(seed+271+(y/3)*97,u/3-(u%3<0),v/3-(v%3<0))%1000;
    if(vein>=153 && vein<181 && y>=4 && y<24 && Hash(seed+y*79,x,z)%100<61) return ZINC;
    if(vein>=153 || Hash(seed+y*79,x,z)%100>=57) return STONE;
    if(vein<57) return y>=7?COAL:STONE;
    if(vein<95) return y>=5 && y<=28?COPPER:STONE;
    if(vein<130) return y<=22?IRON:STONE;
    if(vein<142) return y<=13?GOLD_ORE:STONE;
    if(vein<149) return y<=9?TITANIUM:STONE;
    return y<=6?DIAMOND:STONE;
}

static void CavernDetails(unsigned char *col,const unsigned char *id,unsigned seed,int x,int z,int h)
{
    for(int y=2;y<h-4;y++){
        if(col[y]) continue;
        int low=y;
        while(y<h && !col[y]) y++;
        if(y>=h-2 || y-low<3) continue;
        unsigned r=Hash(seed+4357+low,x,z);
        if(low<=5 && y-low>=4 && Noise(seed+735,x,z,11)>.65f){
            // Replace the solid floor, leaving headroom and saved player positions intact.
            col[low-1]=id[LAVA];
        }
        else if(y-low>=4 && r%43==0) col[low]=id[GLOWCAP];
        else if(r%17==0) col[low]=id[CALCITE];
        else if(r%12==0) col[low]=id[STALAGMITE];
        if((r>>9)%10==0) col[y-1]=id[STALACTITE];
    }
}

static bool JungleSite(const Terrain *t,int x,int z)
{
    return !t->legacy && hypotf(x-SIDE/2,z-SIDE/2)>29 && Noise(t->seed+394,x,z,77)>.63f;
}

void GenerateChunk(Terrain *t,int ox,int oz)
{
    const unsigned char *id=t->blocks.id;
    unsigned seed=t->seed;
    int wx=t->ox+ox,wz=t->oz+oz;
    for(int i=0;i<CHUNK;i++) for(int j=0;j<CHUNK;j++){
        int x=wx+i,z=wz+j;
        Column land=Land(t,x,z);
        int h=land.height;
        unsigned char *col=t->cells[ox+i][oz+j];
        memset(col,0,HEIGHT);
        unsigned char *water=t->water[ox+i][oz+j];
        memset(water,0,HEIGHT);
        memset(t->lava[ox+i][oz+j],0,HEIGHT);
        int level=land.river?land.river:SEA_LEVEL;
        if(h<level) memset(water+h,WATER_SOURCE,level-h);
        if(level>SEA_LEVEL && h<level) WakeWater(t,ox+i,oz+j);
        float chamber=t->legacy?-1:Chamber(seed,x,z);
        for(int y=0;y<h;y++){
            if(!t->legacy){
                float dy=(y-8)*.16f;
                if((y>=2 && y<h-5 && dy*dy<chamber) || Cave(seed,x,y,z,h)) continue;
                col[y]=id[y<h-land.depth?Mineral(seed,x,y,z):(y==h-1?land.surface:land.subsoil)];
                continue;
            }
            unsigned vein=Hash(seed+271+y/2,x/2-(x%2<0),z/2-(z%2<0))%1000;
            int mineral=STONE;
            if(Hash(seed+y,x,z)%5){
                if(vein<64) mineral=COAL;
                else if(vein<102) mineral=COPPER;
                else if(vein<140 && y<=21) mineral=IRON;
                else if(vein<162 && y<=13) mineral=GOLD_ORE;
                else if(vein<179 && y<=10) mineral=TITANIUM;
                else if(vein<193 && y<=7) mineral=DIAMOND;
            }

            col[y]=id[y<h-land.depth ? mineral : (y==h-1 ? land.surface : land.subsoil)];
        }
        if(!t->legacy){
            CavernDetails(col,id,seed,x,z,h);
            if(Noise(seed+339,x,z,10)>.835f){
                int bed=4+(int)(Noise(seed+340,x,z,22)*8);
                for(int y=bed;y<bed+2 && y<h-3;y++) if(col[y]==id[STONE]) col[y]=id[OIL];
            }
            if(h<=SEA_LEVEL-3){
                if(Noise(seed+342,x,z,8)>.855f){col[h-1]=id[OIL];continue;}
                if(Noise(seed+345,x,z,11)>.58f && Hash(seed+343,x,z)%6==0){col[h]=id[CORAL];continue;}
            }
            if(h>level && hypotf(x-SIDE/2,z-SIDE/2)>32 && Hash(seed+341,x,z)%(land.surface==SAND?1800:9900)==0){
                col[h-1]=id[OIL];continue;
            }
            if(h>=level && col[h-1]==id[GRASS] && JungleSite(t,x,z)){
                col[h-1]=id[JUNGLE];
                if(Hash(seed+344,x,z)%7==0) col[h]=id[FERN];
            }
        }
        if(!t->legacy && land.surface==SAND && land.depth==4 && h>SEA_LEVEL+2 && col[h-1]==id[SAND] &&
           Hash(seed+312,x,z)%39==0){
            int tall=t->watersheds?1+Hash(seed+313,x,z)%4:1;
            memset(col+h,id[CACTUS],tall);
        }
        // Keep even the tallest kelp below the surface.
        if(h+1<SEA_LEVEL && Hash(seed+112,x/4,z/4)%100<39 && Hash(seed+93,x,z)%100<23)
        {
            int tall=t->watersheds?1+Hash(seed+99,x,z)%5:1;
            if(tall>SEA_LEVEL-h-1) tall=SEA_LEVEL-h-1;
            memset(col+h,id[KELP],tall);
        }
    }
    // Include trees rooted outside the chunk so crossing a seam preserves the crown.
    int c=SIDE/2;
    for(int x=wx-4;x<wx+CHUNK+4;x++) for(int z=wz-4;z<wz+CHUNK+4;z++){
        unsigned r=Hash(seed+13,x,z);
        if(!TreeSite(seed,x,z,r) || hypotf(x-c,z-c)<11 || (z<c && c-z<24 && fabsf((float)(x-c))<6)) continue;
        Column land=Land(t,x,z);
        bool broad=land.surface==GRASS && JungleSite(t,x,z);
        if(Hash(seed+77,x,z)%100>=(broad?96:land.density)) continue;
        int h=land.height;
        int tip=h+10+(r>>9)%7;
        if(h<SEA_LEVEL || tip>=(t->legacy?47:HEIGHT-1)) continue;
        for(int y=h;y<=tip;y++){
            int d=tip-y;
            float radius=y<h+4 ? 0 : .45f+2.95f*powf((float)d/(tip-h-4),.79f);
            if(broad) radius=d<5?(d==0?1.5f:d==4?2.5f:3.85f):0;
            else if(d%3==1) radius*=.69f;
            for(int i=-4;i<=4;i++) for(int j=-4;j<=4;j++){
                int a=x+i-wx,b=z+j-wz;
                if((unsigned)a>=CHUNK || (unsigned)b>=CHUNK) continue;
                unsigned char *cell=&t->cells[ox+a][oz+b][y];
                if(t->water[ox+a][oz+b][y] || (*cell && *cell!=id[NEEDLES] && *cell!=id[CANOPY] && *cell!=id[FERN])) continue;
                if(!i && !j && d>1){ *cell=id[broad?KAPOK:WOOD]; continue; }
                unsigned noise=Hash(seed+y,x+i,z+j);
                float branch=.42f*cosf(5*atan2f(j,i)+.72f*d+(r%71));
                if(radius && hypotf(i,j)<=fminf(3.95f,radius+branch+(noise%101)*.009f-.36f))
                    *cell=id[broad?CANOPY:NEEDLES];
            }
        }
    }
    for(int a=0;a<CHUNK;a++) for(int b=0;b<CHUNK;b++){
        unsigned seedling=Hash(seed+424,wx+a,wz+b);
        if(seedling%28) continue;
        unsigned char *col=t->cells[ox+a][oz+b];
        for(int h=HEIGHT-2;h>0;h--) if(col[h]){
            if(col[h]==id[GRASS] && !t->water[ox+a][oz+b][h+1])
                col[h+1]=id[BLOOM0+(seedling/28)%12];
            break;
        }
    }
    for(Change *e=t->changes[Bucket(wx,wz)];e;e=e->next)
        if((unsigned)(e->x-wx)<CHUNK && (unsigned)(e->z-wz)<CHUNK){
            int x=e->x-t->ox,z=e->z-t->oz;
            t->cells[x][z][e->y]=e->id==WATER_EDIT?AIR:e->id;
            t->water[x][z][e->y]=(e->id==WATER_EDIT || e->id==id[CORAL] || e->id==id[KELP])?WATER_SOURCE:0;
            WakeWater(t,x,z);
            t->loose=true;
        }
    t->lavaActive[ox/CHUNK][oz/CHUNK]=t->lavaDirty[ox/CHUNK][oz/CHUNK]=true;
    t->waterDirty[ox/CHUNK][oz/CHUNK]=true;
}

void GenerateRegion(Terrain *t)
{
    for(int x=0;x<SIDE;x+=CHUNK) for(int z=0;z<SIDE;z+=CHUNK) GenerateChunk(t,x,z);
}

bool GenerateTerrain(Terrain *t,uint32_t seed)
{
    memset(t,0,sizeof(*t));
    if(!LoadBlocks(&t->blocks,"assets/blocks.json")) return false;
    t->seed=seed;
    t->watersheds=t->rareFalls=true;
    GenerateRegion(t);
    int c=SIDE/2;
    int y=HEIGHT;
    while(y && (!t->cells[c][c][y-1] || Flower(t->blocks.byId[t->cells[c][c][y-1]].role))) --y;
    t->spawn=(Vector3){(c+.5f)*BLOCK,y*BLOCK,(c+.5f)*BLOCK};
    return true;
}

int BlockAt(const Terrain *t,int x,int y,int z)
{
    if((unsigned)x>=SIDE || (unsigned)z>=SIDE || (unsigned)y>=HEIGHT) return AIR;
    return t->cells[x][z][y];
}

bool Occupied(const Terrain *t,Vector3 p,float r,float height)
{
    if(p.x<r || p.z<r || p.x>SIDE*BLOCK-r || p.z>SIDE*BLOCK-r || p.y<0) return true;
    const float eps=.00001f;
    for(int x=floorf((p.x-r+eps)/BLOCK);x<=floorf((p.x+r-eps)/BLOCK);x++)
    for(int z=floorf((p.z-r+eps)/BLOCK);z<=floorf((p.z+r-eps)/BLOCK);z++)
    for(int y=floorf((p.y+eps)/BLOCK);y<=floorf((p.y+height-eps)/BLOCK);y++)
    {
        int id=BlockAt(t,x,y,z);
        if(!id) continue;
        int role=t->blocks.byId[id].role;
        if(Flower(role) || role==SAPLING || role==LAVA || CavePart(role) || role==TORCH || Oil(role) || role==FERN || role==CORAL || role==KELP) continue;
        if(role==DEPOT && p.y+eps>=(y+DEPOT_HEIGHT)*BLOCK) continue;
        if(IsDoor(role)){
            Change *base=CellEdit(t,x,y-(role==DOOR_TOP),z);
            if(base && base->state>0) continue;
        }
        return true;
    }
    return false;
}

void ClipCamera(const Terrain *t,Vector3 feet,bool first,Camera3D *cam)
{
    Vector3 start=first ? (Vector3){feet.x,cam->position.y,feet.z} : cam->target;
    Vector3 look=Vector3Subtract(cam->target,cam->position);
    Vector3 end=cam->position;
    int steps=ceilf(Vector3Distance(start,end)/.04f);
    cam->position=start;
    for(int i=1;i<=steps;i++){
        Vector3 pos=Vector3Lerp(start,end,(float)i/steps);
        if(Occupied(t,(Vector3){pos.x,pos.y-.06f,pos.z},.06f,.12f)) break;
        cam->position=pos;
    }
    if(first) cam->target=Vector3Add(cam->position,look);
}
