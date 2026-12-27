#pragma once
#include "raylib.h"
#include <stdint.h>

enum { SIDE=192, HEIGHT=80, CHUNK=16, COUNT=SIDE/CHUNK };
#include "world/blocks.h"
static inline Color PigmentColor(int n){
    static const Color colors[]={{235,46,52,255},{67,132,255,255},{255,211,37,255},{160,87,226,255},{255,129,182,255},{251,116,28,255}};
    return colors[n];
}
#define BLOCK .5f
enum { SEA_LEVEL=18, WATER_SOURCE=9, WATER_JET=10, WATER_EDIT=-1 };
typedef unsigned char Grid[SIDE][SIDE][HEIGHT];
enum { CHEST_SLOTS=30, PLANTED_ROOT=900, PLANTED_TIMBER=901, PLANTED_CROWN=902 };
enum { FILTER_SIZE=10 };
typedef struct { int id,count; unsigned char allow[FILTER_SIZE]; } Stack;
static inline Stack ItemStack(int id,int count){ return (Stack){.id=id,.count=count}; }
typedef struct Change {
    int x,y,z,id;
    struct Change *next;
    float state;
    bool falling;
    bool connected,powered,shorted;
    int wireX,wireY,wireZ; // absolute destination, never a pointer into a streamed chunk
    Stack *storage;
    float temperature,pressure; // boiler only, degrees C and gauge pressure in bar
    unsigned jets; // transient outlet mask, never persisted
} Change;
enum { FALL_LIMIT=192 };
typedef struct {
    int x,y,z,id;
    float offset,speed,delay;
} FallingBlock;
typedef struct {
    FallingBlock falls[FALL_LIMIT];
    int fallCount;
    bool loose;
    int ox,oz;
    uint32_t seed,revision,waterRevision;
    bool legacy,watersheds,rareFalls;
    Change *changes[1024];
    Grid cells,water,flow,lava;
    float lavaTime;
    bool lavaActive[COUNT][COUNT],lavaDirty[COUNT][COUNT];
    struct { Vector3 pos,vel; float age; bool steam; } quench[192];
    unsigned particleCursor;
    float waterTime;
    bool flowing[COUNT][COUNT],waterDirty[COUNT][COUNT];
    Vector3 spawn;
    BlockFactory blocks;
} Terrain;

enum { LIGHT_CELLS=SIDE*SIDE*HEIGHT, LIGHT_WIDTH=SIDE*HEIGHT/4 };
typedef struct {
    Color *pixels;
    int *queue;
    bool dirty,upload;
    int active,sourceCount;
    int sources[81];
    float day,flicker;
} LightField;
bool UpdateLocalLight(LightField *l,const int *sources,int count,int *first,int *last);
Vector2 SampleLight(const LightField *l,Vector3 point);
Vector3 ObjectTint(const LightField *l,Vector3 point);
void BakeLight(LightField *l,const Terrain *t);
void BakeColumns(LightField *l,const Terrain *t,int start,int end,unsigned char *roof,int *tail);
void SpreadLight(LightField *l,const unsigned char *roof,int tail);
typedef struct { int count; Vector3 point[24]; } Spray;
typedef struct {
    struct StreamPlan *plan;
    LightField light;
    const Terrain *terrain;
    bool dirty[COUNT][COUNT];
    Model gear[55];
    Model foundry[126],pigment;
    Shader powderShader;
    Texture2D enamel;
    RenderTexture2D icons[256];
    Shader gearShader;
    Material shadowMaterial;
    RenderTexture2D shadow;
    Matrix shadowView;
    float shadowTime;
    int shadowX,shadowZ;
    uint32_t shadowRevision,shadowSeed;
    Material waterMaterial;
    Texture2D waveNoise;
    Texture2D mistSprite; // Borrowed from the fire system.
    Spray spray[COUNT][COUNT];
    Vector2 liquidY[2][COUNT][COUNT];
    Mesh waterChunks[COUNT][COUNT],lavaChunks[COUNT][COUNT];
    float caveFog;
    Mesh chunks[COUNT][COUNT];
    Vector2 boundsY[COUNT][COUNT];
    int faceEnds[COUNT][COUNT][7];
    bool fullFaces; // benchmark reference path
    Material material;
    int eye, feet, damage;
    Vector4 target;
} Landscape;

typedef struct { Vector3 offset,size; int fabric; } Part;
int FurnitureParts(int role,Part parts[6]);
bool GenerateTerrain(Terrain *t, uint32_t seed);
static inline int WaterAt(const Terrain *t,int x,int y,int z)
{
    if((unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE) return 0;
    return t->water[x][z][y];
}
static inline int LavaAt(const Terrain *t,int x,int y,int z)
{
    if((unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE) return 0;
    return t->cells[x][z][y]==t->blocks.id[LAVA] && t->cells[x][z][y]?9:t->lava[x][z][y];
}
void StepLava(Terrain *t,Landscape *s,float dt);
bool Submerged(const Terrain *t,Vector3 pos);
void WakeWater(Terrain *t,int x,int z);
void PrimeFalls(Terrain *t);
void StepWater(Terrain *t,float dt);
void DrawWater(Landscape *s,Terrain *t,Camera3D camera,float day,float clock);
int BlockAt(const Terrain *t, int x, int y, int z);
bool Occupied(const Terrain *t, Vector3 feet, float radius, float height);
void ClipCamera(const Terrain *t, Vector3 feet, bool firstPerson, Camera3D *camera);
bool LoadLandscape(Landscape *scene,Terrain *t);
void PrepareLiquids(Landscape *scene,Terrain *t);
void DrawChunkVAO(const Mesh *m,Shader shader,Matrix model,const Matrix *vp);
void DrawWorkshopShadows(const Landscape *scene,Shader depth);
void SyncLighting(Landscape *scene,const int *sources,int count);
bool VisibleRows(Camera3D camera,int x,int z,float limit,Vector2 rows);
bool ChunkVisible(Camera3D camera,int x,int z,float limit);
void UpdateShadows(Landscape *scene,float clock);
void DrawLandscape(Landscape *scene, Camera3D camera, Vector3 feet);
bool IsRoot(const Terrain *t,int x,int y,int z);
Change *CellEdit(const Terrain *t,int x,int y,int z);
bool Changed(const Terrain *t,int x,int y,int z);
void GenerateRegion(Terrain *t);
void GenerateChunk(Terrain *t,int ox,int oz);
void FreeTerrain(Terrain *t);
bool RecordChange(Terrain *t,int x,int y,int z,int id);
Vector3 StreamTerrain(Terrain *t,Landscape *s,Vector3 pos);
bool EditBlock(Landscape *s,Terrain *t,int x,int y,int z,int id);
void FlushEdits(Landscape *s,const Terrain *t);
bool SetBlock(Landscape *s,Terrain *t,int x,int y,int z,int id);

void FreeLandscape(Landscape *scene);
