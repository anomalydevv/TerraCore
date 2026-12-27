#include "inventory/items.h"
#include "raymath.h"
#include "rlgl.h"
#include <string.h>

static float Level(int amount){ return amount>=8?.92f:amount*.115f; }

bool Submerged(const Terrain *t,Vector3 pos)
{
    int x=floorf(pos.x/BLOCK),y=floorf(pos.y/BLOCK),z=floorf(pos.z/BLOCK);
    int amount=WaterAt(t,x,y,z);
    return amount && (WaterAt(t,x,y+1,z) || pos.y/BLOCK-y<Level(amount));
}

bool UseBucket(Items *it,Terrain *t,int x,int y,int z)
{
    return UseBucketMode(it,t,x,y,z,false);
}

bool UseBucketMode(Items *it,Terrain *t,int x,int y,int z,bool creative)
{
    Stack *slot=&it->slots[it->selected];
    const unsigned char *id=t->blocks.id;
    bool fill=slot->id==id[BUCKET];
    if((!fill && slot->id!=id[WATER_BUCKET]) || !slot->count ||
       (unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE ||
       BlockAt(t,x,y,z) || fill!=(WaterAt(t,x,y,z)==WATER_SOURCE)) return false;
    int result=id[fill?WATER_BUCKET:BUCKET];
    int dest=it->selected;
    if(!creative && slot->count>1){
        dest=-1;
        for(int i=0;i<CAPACITY;i++){
            Stack a=it->slots[i];
            if(!a.count && dest<0) dest=i;
            if(a.id==result && a.count<STACK){dest=i;break;}
        }
        if(dest<0) return false;
    }
    if(!RecordChange(t,x,y,z,fill?AIR:WATER_EDIT)) return false;
    t->water[x][z][y]=fill?0:WATER_SOURCE;
    WakeWater(t,x,z);
    if(creative) return true;
    slot->count--;
    it->slots[dest].id=result;
    it->slots[dest].count++;
    return true;
}

static const int dx[]={-1,0,1,0},dz[]={0,1,0,-1};

// A change can affect surface corners and flow across a chunk boundary.
void WakeWater(Terrain *t,int x,int z)
{
    int x0=x>0?(x-1)/CHUNK:0,z0=z>0?(z-1)/CHUNK:0;
    for(int a=x0;a<COUNT && a<=(x+1)/CHUNK;a++)
        for(int b=z0;b<COUNT && b<=(z+1)/CHUNK;b++)
            t->lavaActive[a][b]=t->flowing[a][b]=t->waterDirty[a][b]=true;
}

static int NextLevel(const Terrain *t,int x,int y,int z)
{
    if(t->cells[x][z][y] && t->cells[x][z][y]!=t->blocks.id[CORAL] && t->cells[x][z][y]!=t->blocks.id[KELP]) return 0;
    if(t->water[x][z][y]==WATER_SOURCE) return WATER_SOURCE;
    if(t->water[x][z][y]==WATER_JET){
        for(int d=0;d<6;d++){
            int k=(d&1)?1:-1;
            int a=x+(d/2==0?k:0),b=y+(d/2==1?k:0),c=z+(d/2==2?k:0);
            if(BlockAt(t,a,b,c)!=t->blocks.id[PIPE]) continue;
            Change *e=CellEdit(t,a,b,c);
            if(e && (e->jets&(1u<<d))) return WATER_JET;
        }
    }
    if(WaterAt(t,x,y+1,z)) return 8;
    // Once a vertical stream has formed, the leading edge travels faster.
    if(y+2<HEIGHT && !t->cells[x][z][y+1] && t->water[x][z][y+2]==8) return 8;
    int level=0;
    for(int i=0;i<4;i++){
        int a=x+dx[i],b=z+dz[i],n=WaterAt(t,a,y,b);
        if(n<=level+1) continue;
        if(y && !t->cells[a][b][y-1] && t->water[a][b][y-1]!=WATER_SOURCE) continue;
        level=n>=WATER_SOURCE?7:n-1;
    }
    return level;
}

// Fill only the exposed headwater curtains before the first frame. Do not
// advance player pumps, buckets, lava or the general simulation clock.
void PrimeFalls(Terrain *t)
{
    if(!t->watersheds) return;
    for(int x=1;x<SIDE-1;x++) for(int z=1;z<SIDE-1;z++){
        int y=SEA_LEVEL+4;
        if(t->water[x][z][y]!=WATER_SOURCE || Changed(t,x,y,z)) continue;
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=z+dz[k];
            if(t->water[a][b][y] || t->cells[a][b][y]) continue;
            int h=y;
            while(h>=SEA_LEVEL && !t->cells[a][b][h] && !t->water[a][b][h]) h--;
            if(h>=y-1 || (!t->cells[a][b][h] && !t->water[a][b][h])) continue;
            t->water[a][b][y]=7;
            for(int j=y-1;j>h;j--) t->water[a][b][j]=8;
            WakeWater(t,a,b);
        }
    }
}

void StepWater(Terrain *t,float dt)
{
    t->waterTime+=dt;
    if(t->waterTime<.095f) return;
    t->waterTime=fmodf(t->waterTime,.095f);
    // Read only last tick's levels. Sleeping chunks need no scan or copy.
    bool active[COUNT][COUNT];
    memcpy(active,t->flowing,sizeof active);
    memset(t->flowing,0,sizeof t->flowing);
    for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) if(active[i][j]){
        for(int x=i*CHUNK;x<(i+1)*CHUNK;x++) for(int z=j*CHUNK;z<(j+1)*CHUNK;z++){
            for(int y=0;y<HEIGHT;y++){
                int n=NextLevel(t,x,y,z);
                t->flow[x][z][y]=n;
                if(n!=t->water[x][z][y]){ t->waterRevision++; WakeWater(t,x,z); }
            }
        }
    }
    for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) if(active[i][j] && t->flowing[i][j])
        for(int x=i*CHUNK;x<(i+1)*CHUNK;x++)
            memcpy(t->water[x][j*CHUNK],t->flow[x][j*CHUNK],CHUNK*HEIGHT);
}

static void WakeLava(Terrain *t,int x,int z)
{
    for(int a=x-1;a<=x+1;a++) for(int b=z-1;b<=z+1;b++)
        if((unsigned)a<SIDE && (unsigned)b<SIDE)
            t->lavaDirty[a/CHUNK][b/CHUNK]=t->lavaActive[a/CHUNK][b/CHUNK]=true;
}

static bool WetContact(const Terrain *t,int x,int y,int z)
{
    if(WaterAt(t,x,y,z) || WaterAt(t,x,y+1,z) || WaterAt(t,x,y-1,z)) return true;
    for(int k=0;k<4;k++) if(WaterAt(t,x+dx[k],y,z+dz[k])) return true;
    return false;
}

static void Quench(Terrain *t,Landscape *s,int x,int y,int z)
{
    if(!RecordChange(t,x,y,z,t->blocks.id[STONE])) return;
    t->cells[x][z][y]=t->blocks.id[STONE];
    t->lava[x][z][y]=t->water[x][z][y]=0;
    t->waterRevision++;
    WakeWater(t,x,z);
    WakeLava(t,x,z);
    s->light.dirty=true;
    for(int a=x-1;a<=x+1;a++) for(int b=z-1;b<=z+1;b++)
        if((unsigned)a<SIDE && (unsigned)b<SIDE) s->dirty[a/CHUNK][b/CHUNK]=true;
    for(int j=0;j<22;j++){
        unsigned k=t->particleCursor++%192;
        float angle=2.4f*j,spread=.14f+.085f*(j%6);
        t->quench[k].steam=j%3!=0;
        t->quench[k].age=.001f;
        t->quench[k].pos=(Vector3){(x+.5f)*BLOCK+.13f*cosf(angle),(y+1.02f)*BLOCK,(z+.5f)*BLOCK+.13f*sinf(angle)};
        t->quench[k].vel=(Vector3){spread*cosf(angle),j%3?.54f+.06f*(j%7):1.3f+.15f*(j%5),spread*sinf(angle)};
    }
}

bool OilBucket(Items *it,Terrain *t,Landscape *s,int x,int y,int z,bool creative)
{
    Stack *slot=it->slots+it->selected;
    const unsigned char *ids=t->blocks.id;
    bool take=slot->id==ids[BUCKET];
    if(!slot->count || (unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE ||
       (take?(BlockAt(t,x,y,z)!=ids[OIL]):slot->id!=ids[OIL_PAIL] || BlockAt(t,x,y,z))) return false;
    Change *source=CellEdit(t,x,y,z);
    if(take && source && source->state>1) return false;
    int result=ids[take?OIL_PAIL:BUCKET];
    Stack next[CAPACITY];
    memcpy(next,it->slots,sizeof next);
    if(!creative){
        if(!--next[it->selected].count) next[it->selected].id=0;
        if(!next[it->selected].count) next[it->selected]=ItemStack(result,1);
        else if(FillSlots(next,result,1)) return false;
    }
    if(!take && (WaterAt(t,x,y,z) || LavaAt(t,x,y,z))) return false;
    if(!EditBlock(s,t,x,y,z,take?AIR:ids[OIL])) return false;
    if(!take) CellEdit(t,x,y,z)->state=1;
    if(s->material.shader.id) FlushEdits(s,t);
    WakeWater(t,x,z);
    memcpy(it->slots,next,sizeof next);
    return true;
}

bool LavaBucket(Items *it,Terrain *t,Landscape *s,int x,int y,int z,bool creative)
{
    Stack *slot=it->slots+it->selected;
    const unsigned char *ids=t->blocks.id;
    bool take=slot->id==ids[BUCKET];
    if(!slot->count || (unsigned)x>=SIDE || (unsigned)y>=HEIGHT || (unsigned)z>=SIDE ||
       (take?BlockAt(t,x,y,z)!=ids[LAVA]:slot->id!=ids[LAVA_BUCKET] || BlockAt(t,x,y,z))) return false;
    int result=ids[take?LAVA_BUCKET:BUCKET];
    Stack next[CAPACITY];
    memcpy(next,it->slots,sizeof next);
    if(!creative){
        if(!--next[it->selected].count) next[it->selected].id=0;
        if(!next[it->selected].count) next[it->selected]=ItemStack(result,1);
        else if(FillSlots(next,result,1)) return false;
    }
    bool wet=!take && WetContact(t,x,y,z);
    if(!EditBlock(s,t,x,y,z,take?AIR:ids[LAVA])) return false;
    if(wet) Quench(t,s,x,y,z);
    WakeWater(t,x,z);
    memcpy(it->slots,next,sizeof next);
    return true;
}

// A full column falls before spreading. On a ledge molten rock advances
// fewer cells per tick than water, and drains when the supply is removed.
static int NextLava(const Terrain *t,int x,int y,int z)
{
    if(t->cells[x][z][y]) return 0;
    if(LavaAt(t,x,y+1,z)) return 8;
    int level=0;
    for(int k=0;k<4;k++){
        int a=x+dx[k],b=z+dz[k],v=LavaAt(t,a,y,b);
        if(v<=level+2) continue;
        if(y && !BlockAt(t,a,y-1,b) && LavaAt(t,a,y-1,b)!=9) continue;
        level=v-2;
    }
    return level;
}

void StepLava(Terrain *t,Landscape *s,float dt)
{
    for(int k=0;k<192;k++){
        if(!t->quench[k].age) continue;
        t->quench[k].age+=dt;
        if(t->quench[k].age>(t->quench[k].steam?1.12f:.5f)){t->quench[k].age=0;continue;}
        if(!t->quench[k].steam) t->quench[k].vel.y-=7*dt;
        t->quench[k].pos=Vector3Add(t->quench[k].pos,Vector3Scale(t->quench[k].vel,dt));
    }
    t->lavaTime+=dt;
    if(t->lavaTime<.23f) return;
    t->lavaTime=fmodf(t->lavaTime,.23f);
    bool active[COUNT][COUNT];
    memcpy(active,t->lavaActive,sizeof active);
    memset(t->lavaActive,0,sizeof active);
    // Skip cold chunks, including their one-cell inflow border.
    static const unsigned char empty[HEIGHT]={0};
    for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) if(active[i][j]){
        active[i][j]=false;
        for(int x=i*CHUNK-1;x<=(i+1)*CHUNK && !active[i][j];x++)
        for(int z=j*CHUNK-1;z<=(j+1)*CHUNK;z++){
            if((unsigned)x>=SIDE || (unsigned)z>=SIDE) continue;
            if(memchr(t->cells[x][z],t->blocks.id[LAVA],HEIGHT) || memcmp(t->lava[x][z],empty,HEIGHT)){
                active[i][j]=true;
                break;
            }
        }
    }
    // StepWater has committed its grid, so its scratch buffer is free.
    for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) if(active[i][j])
        for(int x=i*CHUNK;x<(i+1)*CHUNK;x++) for(int z=j*CHUNK;z<(j+1)*CHUNK;z++)
        for(int y=0;y<HEIGHT;y++){
            int n=NextLava(t,x,y,z);
            bool hot=LavaAt(t,x,y,z)>0;
            if(hot && WetContact(t,x,y,z)) n=255;
            else if(n && WaterAt(t,x,y,z)) n=0;
            t->flow[x][z][y]=n;
        }
    for(int i=0;i<COUNT;i++) for(int j=0;j<COUNT;j++) if(active[i][j])
        for(int x=i*CHUNK;x<(i+1)*CHUNK;x++) for(int z=j*CHUNK;z<(j+1)*CHUNK;z++)
        for(int y=0;y<HEIGHT;y++){
            int n=t->flow[x][z][y];
            if(n==255){Quench(t,s,x,y,z);continue;}
            if(n==t->lava[x][z][y]) continue;
            t->lava[x][z][y]=n;
            WakeLava(t,x,z);
        }
}

static const int cx[]={0,0,1,1},cz[]={0,1,1,0};

// Share the corner height between adjacent columns, including chunk seams.
static int Amount(const Terrain *t,int x,int y,int z,bool lava)
{
    return lava?LavaAt(t,x,y,z):WaterAt(t,x,y,z);
}

static float Corner(const Terrain *t,int x,int y,int z,bool lava)
{
    float sum=0;
    int n=0,spills=0;
    for(int a=x-1;a<=x;a++) for(int b=z-1;b<=z;b++){
        int v=Amount(t,a,y,b,lava);
        if(!v) continue;
        if(Amount(t,a,y+1,b,lava)) return 1;
        if(!lava && v<8 && WaterAt(t,a,y-1,b)==8) spills++;
        sum+=Level(v);
        n++;
    }
    // Shared corners roll over the lip into the falling sheet.
    if(spills && spills==n) return .39f;
    return n?sum/n:0;
}

// Move shared rim vertices, not individual faces. Equal positions on
// adjoining cells keep the sheet watertight across chunk boundaries.
static Vector3 FlowCorner(const Terrain *t,int x,int y,int z,Vector3 point)
{
    int dxSum=0,dzSum=0,wet=0;
    bool falling=false;
    for(int a=x-1;a<=x;a++) for(int b=z-1;b<=z;b++){
        int v=WaterAt(t,a,y,b);
        if(!v) continue;
        wet++;
        dxSum+=a==x?-1:1;
        dzSum+=b==z?-1:1;
        falling|=(v==8 && WaterAt(t,a,y+1,b)) || (v<8 && WaterAt(t,a,y-1,b)==8);
    }
    if(!falling || wet==4) return point;
    // Inset convex corners, round concave steps, then fan out as water drops.
    int rise=0;
    while(rise<5){
        int h=y+rise+1;
        if(!WaterAt(t,x-1,h,z-1) && !WaterAt(t,x,h,z-1) &&
           !WaterAt(t,x-1,h,z) && !WaterAt(t,x,h,z)) break;
        rise++;
    }
    float drift=.116f*sqrtf(rise*.2f);
    float d=(wet==1?-.082f:wet==3?.077f:0)+(drift-.046f)*(wet==2?.5f:1);
    point.x+=dxSum*d;
    point.z+=dzSum*d;
    return point;
}

static float CornerDepth(const Terrain *t,int x,int y,int z)
{
    int sum=0,n=0;
    for(int a=x-1;a<=x;a++) for(int b=z-1;b<=z;b++){
        if(!WaterAt(t,a,y,b)) continue;
        int depth=1;
        while(depth<8 && WaterAt(t,a,y-depth,b)) depth++;
        sum+=depth;
        n++;
    }
    return n?(float)sum/n:1;
}

static void WaterQuad(Mesh *m,int cell,const float depth[4],bool side,Vector3 a,Vector3 b,Vector3 c,Vector3 d)
{
    const int corner[]={0,1,2,0,2,3};
    Vector3 points[]={a,b,c,d};
    if(m->indices){
        int base=m->vertexCount/4*6;
        for(int i=0;i<6;i++) m->indices[base+i]=m->vertexCount+corner[i];
    }
    for(int i=0;i<(m->indices?4:6);i++){
        int j=m->indices?i:corner[i];
        int k=m->vertexCount++;
        memcpy(m->vertices+3*k,points+j,3*sizeof(float));
        m->texcoords[2*k]=cell;
        m->texcoords[2*k+1]=side ? -depth[0] : depth[j];
    }
}

static bool CacheLiquid(Mesh *dest,Vector2 *bounds,const Terrain *t,int ox,int oz,bool lava)
{
    unsigned char faces[CHUNK][CHUNK][HEIGHT]={0};
    int count=0,lo=HEIGHT,hi=0;
    for(int i=0;i<CHUNK;i++) for(int j=0;j<CHUNK;j++){
        int x=ox+i,z=oz+j;
        for(int y=0;y<HEIGHT;y++){
            if(!Amount(t,x,y,z,lava)) continue;
            unsigned mask=0;
            if(!Amount(t,x,y+1,z,lava)){ mask=16; count++; }
            for(int k=0;k<4;k++){
                int a=x+dx[k],b=z+dz[k];
                if((unsigned)a<SIDE && (unsigned)b<SIDE && !Amount(t,a,y,b,lava) && !BlockAt(t,a,y,b)){ mask|=1<<k; count++; }
            }
            if(mask){ if(y<lo) lo=y; if(y>hi) hi=y; }
            faces[i][j][y]=mask;
        }
    }
    Mesh m={0};
    if(count){
        if(count*4<=65535) m.indices=MemAlloc(count*6*sizeof(unsigned short));
        int vertices=count*(m.indices?4:6);
        m.vertices=MemAlloc(vertices*3*sizeof(float));
        m.texcoords=MemAlloc(vertices*2*sizeof(float));
        if(!m.vertices || !m.texcoords){ MemFree(m.indices); MemFree(m.vertices); MemFree(m.texcoords); return false; }
        for(int i=0;i<CHUNK;i++) for(int j=0;j<CHUNK;j++) for(int y=0;y<HEIGHT;y++){
            unsigned mask=faces[i][j][y];
            if(!mask) continue;
            int x=ox+i,z=oz+j,cell=(i*SIDE+j)*HEIGHT+y;
            float depth[4];
            Vector3 top[4],bottom[4];
            for(int k=0;k<4;k++){
                depth[k]=lava?1:CornerDepth(t,x+cx[k],y,z+cz[k]);
                bottom[k]=(Vector3){(i+cx[k])*BLOCK,y*BLOCK,(j+cz[k])*BLOCK};
                top[k]=bottom[k];
                top[k].y+=Corner(t,x+cx[k],y,z+cz[k],lava)*BLOCK;
                if(!lava){
                    top[k]=FlowCorner(t,x+cx[k],y,z+cz[k],top[k]);
                    if(mask&15) bottom[k]=FlowCorner(t,x+cx[k],y-1,z+cz[k],bottom[k]);
                }
            }
            if(mask&16) WaterQuad(&m,cell,depth,false,top[0],top[1],top[2],top[3]);
            for(int k=0;k<4;k++) if(mask&(1<<k)){
                int b=(k+1)%4;
                WaterQuad(&m,cell,depth,true,bottom[k],bottom[b],top[b],top[k]);
            }
        }
        m.triangleCount=count*2;
        UploadMesh(&m,false);
    }
    if(dest->vaoId) UnloadMesh(*dest);
    *bounds=(Vector2){lo*BLOCK-.04f,(hi+1)*BLOCK+.04f};
    *dest=m;
    return true;
}

static void RefreshLiquid(Landscape *s,Terrain *t,int lava,int x,int z)
{
    bool *dirty=lava?&t->lavaDirty[x][z]:&t->waterDirty[x][z];
    Mesh *mesh=lava?&s->lavaChunks[x][z]:&s->waterChunks[x][z];
    if(!*dirty || !CacheLiquid(mesh,&s->liquidY[lava][x][z],t,x*CHUNK,z*CHUNK,lava)) return;
    *dirty=false;
    if(lava) return;
    s->spray[x][z].count=0;
    if(!mesh->vertexCount) return;
    for(int i=x*CHUNK;i<(x+1)*CHUNK;i++) for(int j=z*CHUNK;j<(z+1)*CHUNK;j++){
        for(int y=1;y<HEIGHT-2;y++){
            if(t->water[i][j][y+1]!=8 || !t->water[i][j][y+2]) continue;
            int fill=t->water[i][j][y];
            if(fill!=WATER_SOURCE && !(fill && t->cells[i][j][y-1])) continue;
            int n=s->spray[x][z].count++;
            s->spray[x][z].point[n]=(Vector3){(i+.5f)*BLOCK,(y+.91f)*BLOCK,(j+.5f)*BLOCK};
            if(n==23) return;
        }
    }
}

// Build the initial surfaces once, before the player can turn the camera.
// Later only incoming strips and actual fluid changes need new meshes.
void PrepareLiquids(Landscape *s,Terrain *t)
{
    for(int lava=0;lava<=1;lava++) for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        RefreshLiquid(s,t,lava,x,z);
}

void DrawWater(Landscape *s,Terrain *t,Camera3D camera,float day,float clock)
{
    Shader sh=s->waterMaterial.shader;
    float time=fmod(GetTime(),4096);
    Vector2 offset={t->ox*BLOCK,t->oz*BLOCK};
    SetShaderValue(sh,GetShaderLocation(sh,"eye"),&camera.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(sh,GetShaderLocation(sh,"offset"),&offset,SHADER_UNIFORM_VEC2);
    SetShaderValue(sh,GetShaderLocation(sh,"time"),&time,SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh,GetShaderLocation(sh,"day"),&day,SHADER_UNIFORM_FLOAT);
    Vector3 sun=Vector3Normalize((Vector3){cosf(clock*2*PI),sinf(clock*2*PI),-.38f});
    SetShaderValue(sh,GetShaderLocation(sh,"sun"),&sun,SHADER_UNIFORM_VEC3);
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    SetShaderValue(sh,GetShaderLocation(sh,"caveFog"),&s->caveFog,SHADER_UNIFORM_FLOAT);
    for(int lava=1;lava>=0;lava--){
        rlEnableShader(sh.id);
        rlSetUniform(GetShaderLocation(sh,"molten"),&lava,SHADER_UNIFORM_INT,1);
        rlActiveTextureSlot(1);
        rlEnableTexture(s->waveNoise.id);
        rlSetUniform(GetShaderLocation(sh,"waveNoise"),(int[]){1},RL_SHADER_UNIFORM_INT,1);
        rlActiveTextureSlot(2);
        rlEnableTexture(s->shadow.texture.id);
        rlSetUniform(GetShaderLocation(sh,"sunMap"),(int[]){2},RL_SHADER_UNIFORM_INT,1);
        Matrix shadowView=s->shadowView;
        if(s->shadowX!=t->ox || s->shadowZ!=t->oz){
            Matrix delta=MatrixTranslate((t->ox-s->shadowX)*BLOCK,0,(t->oz-s->shadowZ)*BLOCK);
            shadowView=MatrixMultiply(delta,shadowView);
        }
        rlSetUniformMatrix(GetShaderLocation(sh,"sunView"),shadowView);
        rlActiveTextureSlot(0);
        rlEnableTexture(s->waterMaterial.maps[MATERIAL_MAP_ALBEDO].texture.id);
        rlSetUniform(sh.locs[SHADER_LOC_MAP_ALBEDO],(int[]){0},SHADER_UNIFORM_INT,1);
        Matrix vp=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
        if(!lava) rlDisableDepthMask();
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++){
            Mesh *mesh=lava?&s->lavaChunks[x][z]:&s->waterChunks[x][z];
            bool *dirty=lava?&t->lavaDirty[x][z]:&t->waterDirty[x][z];
            if(!*dirty && !mesh->vertexCount) continue;
            Vector2 *bounds=&s->liquidY[lava][x][z];
            if(*dirty){
                if(!ChunkVisible(camera,x,z,50)) continue;
                RefreshLiquid(s,t,lava,x,z);
            }
            if(!VisibleRows(camera,x,z,50,*bounds)) continue;
            if(mesh->vertexCount)
                DrawChunkVAO(mesh,sh,MatrixTranslate(x*CHUNK*BLOCK,0,z*CHUNK*BLOCK),&vp);
        }
        rlDisableVertexArray();
        rlActiveTextureSlot(2); rlDisableTexture();
        rlActiveTextureSlot(1); rlDisableTexture();
        rlActiveTextureSlot(0); rlDisableTexture();
        rlDisableShader();
    }
    int budget=1800;
    for(int x=0;x<COUNT && budget;x++) for(int z=0;z<COUNT && budget;z++)
    for(int i=0;i<s->spray[x][z].count && budget;i++){
        Vector3 p=s->spray[x][z].point[i];
        float distance=Vector3Distance(p,camera.position);
        if(distance>33) continue;
        float fade=Clamp((33-distance)/10,0,1);
        fade=fade*fade*(3-2*fade);
        Vector3 light=ObjectTint(&s->light,p);
        Color mist={201*light.x,236*light.y,255*light.z,255};
        // Spend most of the spray budget at nearby impact points.
        int clouds=distance<14?12:distance<24?6:3;
        for(int k=0;k<clouds*4 && budget;k++,budget--){
            float a=(i*7+k)*2.4f+x*1.7f+z*.63f;
            float u=fmodf(time*((k<clouds?.58f:1.65f)+.04f*(k%7))+a,1);
            float r=.06f+u*(.48f+.095f*(k%6));
            Vector3 q={p.x+r*cosf(a),p.y,p.z+r*sinf(a)};
            if(k<clouds){
                q.y+=.12f+(.84f+.23f*(k%5))*u;
                DrawBillboard(camera,s->mistSprite,q,.8f+1.38f*u,Fade(mist,fade*.7f*(1-u)));
            }else{
                q.y+=(1.23f+.31f*(k%6))*u*(1-u);
                DrawCube(q,.024f,.049f,.024f,Fade(mist,fade*.92f*(1-u)));
            }
        }
    }
    for(int i=0;i<192;i++){
        float age=t->quench[i].age;
        if(!age) continue;
        Vector3 p=t->quench[i].pos;
        if(t->quench[i].steam){
            float u=age/1.12f;
            p.x+=.06f*sinf(i+age*7);
            DrawSphereEx(p,.038f+.13f*u,5,8,Fade((Color){218,223,219,255},.38f*(1-u)));
        }else{
            DrawCubeV(p,(Vector3){.014f,.032f,.014f},Fade((Color){255,154,39,255},1-2*age));
        }
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}
