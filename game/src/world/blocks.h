#pragma once
#include <stdbool.h>
#define DEPOT_HEIGHT .70f
enum { AIR, GRASS, DIRT, STONE, COPPER, WOOD, NEEDLES, PLANK, BENCH, COAL, IRON, TITANIUM, DIAMOND, GOLD_ORE, FURNACE, TABLE_END,
       TABLE_Z, TABLE_Z_END, WOOL, BED, BED_HEAD, BED_W, BED_W_HEAD,
       BED_S, BED_S_HEAD, BED_N, BED_N_HEAD, TORCH, LUMP, TNT, LIGHTER, FLINT, BUCKET, WATER_BUCKET, SAND, GRAVEL, SNOW,
       SHAFT, COG, LARGE_COG, CRANK, WHEEL, LARGE_WHEEL, PUMP, MOTOR, PRESS, PIPE, TANK, GLASS, COPPER_PLATE, IRON_PLATE,
       WRENCH, KELP, DRIED_KELP, BELT, FUNNEL, CHEST, MASONRY, DOOR, DOOR_TOP, STALAGMITE, STALACTITE, CALCITE, GLOWCAP, CACTUS, BUILDER, PILLAR0, PILLAR1, PILLAR2, PILLAR3, PILLAR4, PILLAR5, PILLAR6, PILLAR7, PILLAR8, PILLAR9, JOINERY0, JOINERY1, JOINERY2, JOINERY3, JOINERY4, JOINERY5, JOINERY6, JOINERY7, JOINERY8, JOINERY9, ASHLAR, STONE_STAIRS, BALUSTRADE, PLINTH, ROSETTE, LAVA, LAVA_BUCKET, BOILER, STEAM_ENGINE, STEAM_HEAD, HEATER, IRON_BLOCK, TITANIUM_BLOCK, RAW_FISH, COOKED_FISH, SAPLING, SAW, DEPOT, ZOMBIE_EGG, VAMPIRE_EGG, COW_EGG, PIG_EGG, SHEEP_EGG, RABBIT_EGG, ROLE_COUNT };
typedef struct {
    char name[64];
    int role, top, side, drop, emission, axis;
    bool itemOnly,flammable;
    float seconds;
} BlockDef;
typedef struct {
    BlockDef byId[256];
    unsigned char id[ROLE_COUNT];
} BlockFactory;
bool LoadBlocks(BlockFactory *factory,const char *file);

enum { WALL_TORCH=190 };
// Outward direction from the supporting face. Axis zero stands on the floor.
static inline int TorchX(int axis){ return (axis==1)-(axis==2); }
static inline int TorchZ(int axis){ return (axis==3)-(axis==4); }
static inline bool SteamPart(int r){ return r==STEAM_ENGINE || r==STEAM_HEAD; }
static inline bool Reservoir(int r){ return r==TANK || r==BOILER; }
static inline bool IsMachine(int role){ return role==SAW || (role>=SHAFT && role<=GLASS) || role==BOILER || role==HEATER || SteamPart(role); }
static inline bool IsCog(int role){ return role==COG || role==LARGE_COG; }
// Orientation variants are internal world IDs. Inventory and drops always
// use the base ID. The extra crank variants put the grip on the other end.
static inline int MachineId(const BlockFactory *f,int role,int axis){
    if(role==SAW) return axis?144+axis:f->id[SAW];
    if(role==HEATER) return axis==2?138:f->id[role];
    if(SteamPart(role)) return axis==2?135+(role==STEAM_HEAD):f->id[role];
    return axis ? (role>=PUMP?170:160)+5*(role-SHAFT)+axis-1 : f->id[role];
}
static inline bool IsBed(int role){ return role>=BED && role<=BED_N_HEAD; }
static inline bool IsTable(int role){ return role==BENCH || role==TABLE_END || role==TABLE_Z || role==TABLE_Z_END; }
static inline bool IsDoor(int r){ return r==DOOR || r==DOOR_TOP; }
static inline bool IsFixture(int r){ return r==DEPOT || IsDoor(r) || r==BELT || r==CHEST || r==FUNNEL; }
static inline int OrientedId(const BlockFactory *f,int r,int facing){
    return facing ? 220+4*(r-BELT)+facing : f->id[r];
}
static inline bool CavePart(int role){ return role>=STALAGMITE && role<=GLOWCAP; }
static inline bool Decorative(int role){ return role>=CACTUS && role<=ROSETTE; }
static inline bool HasParts(int role){ return role==SAPLING || Decorative(role) || CavePart(role) || IsMachine(role) || IsFixture(role) || role==KELP || IsTable(role) || IsBed(role) || role==TORCH || role==LUMP; }
static inline bool IsEgg(int r){ return r>=ZOMBIE_EGG && r<=RABBIT_EGG; }
static inline bool CustomItem(int role){ return IsEgg(role) || role==RAW_FISH || role==COOKED_FISH || role==WRENCH || role==DRIED_KELP || role==FURNACE || role==COPPER_PLATE || role==IRON_PLATE || role==BUCKET || role==WATER_BUCKET || role==LAVA_BUCKET || role==FLINT || role==LIGHTER || role==WOOL || role==TNT || HasParts(role); }
static inline bool AlongZ(int role){ return role==TABLE_Z || role==TABLE_Z_END || (IsBed(role) && role>=BED_S); }
static inline bool SecondHalf(int role){ return role==TABLE_END || role==TABLE_Z_END || (IsBed(role) && (role-BED)%2); }
static inline bool ReversedBed(int role){ return role==BED_W || role==BED_W_HEAD || (IsBed(role) && role>=BED_N); }
