#pragma once
#include <stdbool.h>
#define DEPOT_HEIGHT .70f
enum { AIR, GRASS, DIRT, STONE, COPPER, WOOD, NEEDLES, PLANK, BENCH, COAL, IRON, TITANIUM, DIAMOND, GOLD_ORE, FURNACE, TABLE_END,
       TABLE_Z, TABLE_Z_END, WOOL, BED, BED_HEAD, BED_W, BED_W_HEAD,
       BED_S, BED_S_HEAD, BED_N, BED_N_HEAD, TORCH, LUMP, TNT, LIGHTER, FLINT, BUCKET, WATER_BUCKET, SAND, GRAVEL, SNOW,
       SHAFT, COG, LARGE_COG, CRANK, WHEEL, LARGE_WHEEL, PUMP, MOTOR, PRESS, PIPE, TANK, GLASS, COPPER_PLATE, IRON_PLATE,
       WRENCH, KELP, DRIED_KELP, BELT, FUNNEL, CHEST, MASONRY, DOOR, DOOR_TOP, STALAGMITE, STALACTITE, CALCITE, GLOWCAP, CACTUS, BUILDER, PILLAR0, PILLAR1, PILLAR2, PILLAR3, PILLAR4, PILLAR5, PILLAR6, PILLAR7, PILLAR8, PILLAR9, JOINERY0, JOINERY1, JOINERY2, JOINERY3, JOINERY4, JOINERY5, JOINERY6, JOINERY7, JOINERY8, JOINERY9, ASHLAR, STONE_STAIRS, BALUSTRADE, PLINTH, ROSETTE, LAVA, LAVA_BUCKET, BOILER, STEAM_ENGINE, STEAM_HEAD, HEATER, IRON_BLOCK, TITANIUM_BLOCK, RAW_FISH, COOKED_FISH, SAPLING, SAW, DEPOT, ZOMBIE_EGG, VAMPIRE_EGG, COW_EGG, PIG_EGG, SHEEP_EGG, RABBIT_EGG,
       BLOOM0, BLOOM1, BLOOM2, BLOOM3, BLOOM4, BLOOM5, BLOOM6, BLOOM7, BLOOM8, BLOOM9, BLOOM10, BLOOM11, DYE0, DYE1, DYE2, DYE3, DYE4, DYE5, FLEECE0, FLEECE1, FLEECE2, FLEECE3, FLEECE4, FLEECE5, QUILT0, QUILT1, QUILT2, QUILT3, QUILT4, QUILT5, LAUNCHER, BASIN, WHISK, MIXER, FILTER_LIST,
       SHEARS, WIRE, COIL, CABLE, BREAKER, BULB, OIL, OIL_PAIL, KAPOK, CANOPY, FERN, CORAL, JUNGLE, ZINC, CRYSTAL_BLOCK, CELL, NANO, FAN, ROLE_COUNT };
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
static inline bool Oil(int r){return r==OIL;}
static inline bool Battery(int r){return r==CELL || r==NANO;}
static inline bool Electric(int r){return Battery(r) || r==COIL || r==BREAKER || r==BULB;}
static inline bool IsMachine(int role){ return role==FAN || Electric(role) || role==BASIN || role==MIXER || role==SAW || (role>=SHAFT && role<=GLASS) || role==BOILER || role==HEATER || SteamPart(role); }
static inline bool IsCog(int role){ return role==MIXER || role==COG || role==LARGE_COG; }
// Orientation variants are internal world IDs. Inventory and drops always
// use the base ID. The extra crank variants put the grip on the other end.
static inline int MachineId(const BlockFactory *f,int role,int axis){
    if(role==COIL) return axis==1?232:axis==2?236:f->id[role];
    if(role==FAN || Battery(role) || role==BREAKER || role==BULB) return f->id[role];
    if(role==MIXER) return axis==2?167:f->id[role];
    if(role==BASIN) return f->id[role];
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
    return facing && r!=DOOR_TOP ? 220+4*(r-BELT)+facing : f->id[r];
}
static inline bool CavePart(int role){ return role>=STALAGMITE && role<=GLOWCAP; }
static inline bool Decorative(int role){ return role>=CACTUS && role<=ROSETTE; }
static inline bool Flower(int r){return r>=BLOOM0 && r<=BLOOM11;}
static inline bool DyedBed(int r){return r>=QUILT0 && r<=QUILT5;}
static inline bool Fleece(int r){return r>=FLEECE0 && r<=FLEECE5;}
static inline bool HasParts(int role){ return role==SAPLING || Decorative(role) || CavePart(role) || IsMachine(role) || IsFixture(role) || role==KELP || IsTable(role) || IsBed(role) || role==TORCH || role==LUMP; }
static inline bool IsEgg(int r){ return r>=ZOMBIE_EGG && r<=RABBIT_EGG; }
static inline bool CustomItem(int role){ return (role>=BLOOM0 && role<=OIL_PAIL) || role==FERN || role==CORAL || IsEgg(role) || role==RAW_FISH || role==COOKED_FISH || role==WRENCH || role==DRIED_KELP || role==FURNACE || role==COPPER_PLATE || role==IRON_PLATE || role==BUCKET || role==WATER_BUCKET || role==LAVA_BUCKET || role==FLINT || role==LIGHTER || role==WOOL || role==TNT || HasParts(role); }
static inline bool AlongZ(int role){ return role==TABLE_Z || role==TABLE_Z_END || (IsBed(role) && role>=BED_S); }
static inline bool SecondHalf(int role){ return role==TABLE_END || role==TABLE_Z_END || (IsBed(role) && (role-BED)%2); }
static inline bool ReversedBed(int role){ return role==BED_W || role==BED_W_HEAD || (IsBed(role) && role>=BED_N); }
