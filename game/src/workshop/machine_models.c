#include "workshop/machines.h"
#include "workshop/machine_parts.h"
#include <string.h>

bool LoadMachineModels(Landscape *s)
{
    static const char *names[]={"Union","Socket","CopperSheet","SteelSheet","Dynamo","Spindle",
                                "Press","Ram","Kiln","Embers","Billet","Reservoir","HandCrank","Pane","TankCorner",
                                "Hatch","Liquid","Cog","LargeCog","Wheel","LargeWheel","Pump","GlassFrame",
                                "PumpRotor","PumpInlet","PumpOutlet","PumpFeet","Spanner","Kelp","DryKelp","Loop","Roller","Canvas","Cleats","Gate",
                                "Coffer","CofferLid","Intake","Flaps","Outlet","TankCap","Dripstone","Calcite","Glowcap","Cactus","BuildCrafter","Pillar00","Pillar01","Pillar02","Pillar03","Pillar04","Pillar05","Pillar06","Pillar07","Pillar08","Pillar09","Joinery00","Joinery01","Joinery02","Joinery03","Joinery04","Joinery05","Joinery06","Joinery07","Joinery08","Joinery09","Ashlar","StoneStairs","Balustrade","Plinth","Rosette","Firefly","Wing",
                                "BoilerWall","BoilerCap","SteamFrame","Flywheel","Conrod",
                                "Crosshead","TorchGrip","TorchFlame","HeaterBody","HeaterPlate","HeaterAxle","CactusStem","PineShoot","SawCase","SawBlade","Depot","EggZombie","EggVampire","EggCow","EggPig","EggSheep","EggRabbit","Launcher","Bloom","Stalk","Basin","MixerCase","Whisk","BasinLiquid","BasinSwirl","FilterCard","FlowArrow",
                                "ShearA","ShearB","WireSpool","Lead","Alternator","Breaker","Toggle","Lantern","FrostGlass","MixerWheel","BeltCollar","Fern","Coral","Toucan","FlightWing","ReefRay","RayFin","ZincCell","NanoTube","WindCage","WindRotor"};
    _Static_assert(sizeof names/sizeof names[0]==PART_COUNT,"Foundry name count");
    _Static_assert(sizeof s->foundry / sizeof(Model)==PART_COUNT,"Foundry part count");
    int length=0;
    unsigned char *data=LoadFileData("assets/forge/foundry.bin",&length);
    if(!data) return false;
    s->enamel=LoadTexture("assets/forge/enamel.png");
    if(!IsTextureValid(s->enamel)){ UnloadFileData(data); return false; }
    SetTextureFilter(s->enamel,TEXTURE_FILTER_POINT);
    int offset=4;
    bool ok=false;
    if(length<4 || memcmp(data,"FDR2",4)) goto done;
    for(int i=0;i<PART_COUNT;i++){
        if(length-offset<20 || strncmp((char*)data+offset,names[i],16)) goto done;
        uint32_t n;
        memcpy(&n,data+offset+16,4);
        offset+=20;
        if(!n || n%3 || n>65535 || n>(unsigned)(length-offset)/24) goto done;
        Mesh m={0};
        m.vertexCount=n; m.triangleCount=n/3;
        m.vertices=MemAlloc(n*12); m.colors=MemAlloc(n*4); m.texcoords=MemAlloc(n*8);
        if(!m.vertices || !m.colors || !m.texcoords){ MemFree(m.texcoords); MemFree(m.vertices); MemFree(m.colors); goto done; }
        for(unsigned j=0;j<n;j++,offset+=24){
            memcpy(m.vertices+j*3,data+offset,12);
            memcpy(m.colors+j*4,data+offset+12,4);
            memcpy(m.texcoords+j*2,data+offset+16,8);
        }
        UploadMesh(&m,false);
        if(!m.vaoId){ UnloadMesh(m); goto done; }
        s->foundry[i]=LoadModelFromMesh(m);
        if(!IsModelValid(s->foundry[i])) goto done;
        s->foundry[i].materials[0].maps[MATERIAL_MAP_DIFFUSE].texture=s->enamel;
    }
    if(offset!=length) goto done;
    s->pigment=LoadModel("assets/forge/pigment.glb");
    if(!IsModelValid(s->pigment) || !s->pigment.meshes[0].normals) goto done;
    s->powderShader=LoadShader("assets/shaders/pigment.vs","assets/shaders/pigment.fs");
    if(GetShaderLocation(s->powderShader,"keyLight")<0) goto done;
    s->pigment.materials[s->pigment.meshMaterial[0]].shader=s->powderShader;
    Vector3 key={-.45f,.78f,.43f};
    SetShaderValue(s->powderShader,GetShaderLocation(s->powderShader,"keyLight"),&key,SHADER_UNIFORM_VEC3);
    ok=true;
done:
    UnloadFileData(data);
    return ok;
}

void FreeMachineModels(Landscape *s)
{
    for(int i=0;i<PART_COUNT;i++) if(s->foundry[i].meshes) UnloadModel(s->foundry[i]);
    if(s->pigment.meshes) UnloadModel(s->pigment);
    if(s->powderShader.id) UnloadShader(s->powderShader);
    if(s->enamel.id) UnloadTexture(s->enamel);
}
