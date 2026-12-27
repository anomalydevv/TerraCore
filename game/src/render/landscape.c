#include "world/voxel.h"
#include "raymath.h"
#include "rlgl.h"
#include <string.h>
#include "world/stream.h"
#include "workshop/machines.h"

static const Vector3 normals[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static int Sample(const Terrain *t,Vector3 p)
{
    int x=p.x,y=p.y,z=p.z;
    if((unsigned)x>=SIDE || (unsigned)z>=SIDE || (unsigned)y>=HEIGHT) return AIR;
    return t->cells[x][z][y];
}

static void Face(Mesh *m,const Terrain *t,Vector3 p,Vector3 n,int kind,int ox,int oz,bool fringe)
{
    Vector3 u=n.y ? (Vector3){1,0,0} : (Vector3){n.z,0,-n.x};
    Vector3 v=Vector3CrossProduct(n,u);
    Vector3 outside=Vector3Add(p,n);
    const BlockDef *def=&t->blocks.byId[kind];
    int tile=n.y>0 || (n.y<0 && def->role==WOOD) ? def->top : def->side;
    if(tile>=10) tile=2;
    else if(tile>=5) tile=tile>=8?tile-8:tile==7?0:tile-5;
    static const int order[]={0,1,3,0,3,2};
    // A face has four distinct AO/UV corners. Share the diagonal vertices.
    if(m->indices){
        int offset=m->vertexCount/4*6;
        for(int i=0;i<6;i++) m->indices[offset+i]=m->vertexCount+order[i];
    }
    for(int i=0;i<(m->indices?4:6);i++){
        int cornerIndex=m->indices?i:order[i];
        int a=cornerIndex&1,b=cornerIndex>>1;
        Vector3 du=Vector3Scale(u,2*a-1),dv=Vector3Scale(v,2*b-1);
        Vector3 corner=Vector3Add(du,dv);
        Vector3 point=Vector3Scale(Vector3Add(Vector3AddValue(p,.5f),
            Vector3Scale(Vector3Add(n,corner),.5f)),BLOCK);
        // Sloped needle sprays extend from the crown, breaking its square silhouette.
        if(fringe){
            Vector3 tip=Vector3Scale(n,b?-.12f:.58f);
            tip=Vector3Add(tip,Vector3Scale(v,b?.05f:-.25f));
            tip=Vector3Add(tip,Vector3Scale(u,(a?1:-1)*.14f));
            point=Vector3Add(point,Vector3Scale(tip,BLOCK));
        }
        int occ=!!Sample(t,Vector3Add(outside,du))+!!Sample(t,Vector3Add(outside,dv))
               +!!Sample(t,Vector3Add(outside,corner));
        int k=m->vertexCount++;
        if(Oil(def->role) && n.y+corner.y>0 && !Sample(t,Vector3Add(p,(Vector3){0,1,0}))) point.y-=.09f*BLOCK;
        point.x-=ox*BLOCK; point.z-=oz*BLOCK;
        memcpy(m->vertices+3*k,&point,sizeof(point));
        memcpy(m->normals+3*k,&n,sizeof(n));
        m->texcoords[2*k]=.5f*(tile%2+.065f+.87f*a);
        m->texcoords[2*k+1]=.5f*(tile/2+.065f+.87f*b);
        m->colors[4*k]=255-44*occ;
        m->colors[4*k+1]=255;
        m->colors[4*k+2]=def->role==JUNGLE?91:def->role==CANOPY?92:def->role==KAPOK?93:Oil(def->role)?94:def->role==ZINC?95:def->role==CRYSTAL_BLOCK?96:fringe ? 20 : Fleece(def->role)?50+def->role-FLEECE0:def->role==WOOL?30:def->role==TNT?38:def->role;
        m->colors[4*k+3]=def->top;
    }
}

// All dimensions are in blocks, relative to a single occupied cell.
int FurnitureParts(int role,Part parts[6])
{
    if(role==TNT){
        parts[0]=(Part){{0,0,0},{1,1,1},37};
        parts[1]=(Part){{0,0,0},{1.015f,.33f,1.015f},30};
        parts[2]=(Part){{0,.54f,0},{.15f,.1f,.15f},34};
        return 3;
    }
    if(role==LUMP){
        parts[0]=(Part){{0,0,0},{.82f,.48f,.62f},34};
        parts[1]=(Part){{-.07f,.23f,.04f},{.51f,.26f,.46f},34};
        return 2;
    }
    bool bed=IsBed(role),head=SecondHalf(role);
    float sign=(head!=ReversedBed(role))?1:-1;
    float h=bed?.32f:.86f;
    parts[0]=(Part){{0,h-.43f,0},{1,.14f,1},0};
    for(int i=1;i<=2;i++) parts[i]=(Part){{sign*.38f,h*.5f-.5f,i==1?.365f:-.365f},{.13f,h,.13f},0};
    int n=3;
    if(bed){
        parts[n++]=(Part){{0,.064f,0},{1,.208f,.964f},30};
        float towardHead=ReversedBed(role)?-1:1;
        parts[n++]=(Part){{head?-.31f*towardHead:0,.19f,0},{head?.38f:1,.065f,.99f},31};
        if(head) parts[n++]=(Part){{.195f*towardHead,.228f,0},{.46f,.12f,.76f},30};
    }
    if(AlongZ(role)) for(int i=0;i<n;i++){
        Vector3 o=parts[i].offset,d=parts[i].size;
        parts[i].offset=(Vector3){o.z,o.y,o.x};
        parts[i].size=(Vector3){d.z,d.y,d.x};
    }
    return n;
}

static void FurnitureHalf(Mesh *m,const Terrain *t,Vector3 p,int kind,int ox,int oz)
{
    Part parts[6];
    int count=FurnitureParts(t->blocks.byId[kind].role,parts);
    if(IsBed(t->blocks.byId[kind].role)){
        Change *e=CellEdit(t,p.x,p.y,p.z);
        if(e && e->state>=1 && e->state<=6) parts[4].fabric=49+(int)e->state;
    }
    Vector3 base={(p.x+.5f-ox)*BLOCK,(p.y+.5f)*BLOCK,(p.z+.5f-oz)*BLOCK};
    for(int i=0;i<count;i++) for(int d=0;d<6;d++){
        int start=m->vertexCount;
        Face(m,t,p,normals[d],kind,ox,oz,false);
        Vector3 center=Vector3Add(base,Vector3Scale(parts[i].offset,BLOCK));
        for(int k=start;k<m->vertexCount;k++){
            Vector3 v;
            memcpy(&v,m->vertices+3*k,sizeof v);
            v=Vector3Add(center,Vector3Multiply(Vector3Subtract(v,base),parts[i].size));
            memcpy(m->vertices+3*k,&v,sizeof v);
            if(parts[i].fabric) m->colors[4*k+2]=parts[i].fabric;
        }
    }
}

// The flower geometry belongs to its grass chunk. Its position and colours
// are derived from world coordinates, independent of the camera and frame.
static void Wildflower(Mesh *m,Vector3 stem,unsigned seed)
{
    const int order[]={0,1,3,0,3,2};
    stem.x+=.12f+.26f*((seed>>8)&255)/255;
    stem.z+=.12f+.26f*((seed>>16)&255)/255;
    for(int axis=0;axis<4;axis++){
        if(m->indices){
            int base=m->vertexCount/4*6;
            for(int i=0;i<6;i++) m->indices[base+i]=m->vertexCount+order[i];
        }
        Vector3 n=normals[axis<2?axis:axis+2];
        for(int i=0;i<(m->indices?4:6);i++){
            int j=m->indices?i:order[i];
            float d=(j&1)?.128f:-.128f;
            Vector3 v={stem.x+n.z*d,stem.y+(j>>1)*(.235f+.035f*(seed%3)+.075f*(seed%12>=6)),stem.z-n.x*d};
            int k=m->vertexCount++;
            memcpy(m->vertices+k*3,&v,sizeof v);
            memcpy(m->normals+k*3,&n,sizeof n);
            m->texcoords[k*2]=j&1;m->texcoords[k*2+1]=j>>1;
            m->colors[k*4]=255;m->colors[k*4+1]=255;
            m->colors[k*4+2]=0;m->colors[k*4+3]=70+seed%12;
        }
    }
}

// Group axis-aligned quads once, keeping tilted foliage in a separate range.
// The shadow pass still consumes the entire mesh.
static int FaceGroup(const Mesh *m,int i)
{
    if(m->colors[4*i+2]==20 || m->colors[4*i+3]>=70) return 6;
    const float *n=m->normals+i*3;
    return n[0]?n[0]<0:n[1]?2+(n[1]<0):4+(n[2]<0);
}

static void GroupFaces(Mesh *m,int ends[7])
{
    int cursor[7]={0};
    int size=m->triangleCount*3;
    unsigned short *ordered=MemAlloc(size*sizeof *ordered);
    memset(ends,0,sizeof(int)*7);
    if(!ordered){ends[6]=size;return;}
    for(int i=0;i<m->vertexCount;i+=4) ends[FaceGroup(m,i)]+=6;
    for(int i=1;i<7;i++){cursor[i]=ends[i-1];ends[i]+=cursor[i];}
    for(int i=0;i<size;i+=6){
        int group=FaceGroup(m,m->indices[i]);
        memcpy(ordered+cursor[group],m->indices+i,6*sizeof *ordered);
        cursor[group]+=6;
    }
    MemFree(m->indices);
    m->indices=ordered;
}

static bool BuildChunk(Mesh *m,Vector2 *bounds,int ends[7],const Terrain *t,int ox,int oz)
{
    int low=HEIGHT,high=0;
    int size=0;
    unsigned char visible[CHUNK][CHUNK][HEIGHT]={0};
    for(int pass=0;pass<2;pass++){
        for(int x=ox;x<ox+CHUNK;x++) for(int z=oz;z<oz+CHUNK;z++)
        for(int y=0;y<HEIGHT;y++){
            unsigned char *mask=&visible[x-ox][z-oz][y];
            if(pass){
                if(!*mask) continue;
                if(y<low) low=y;
                if(y>high) high=y;
            }
            int kind=t->cells[x][z][y];
            if(!kind) continue;
            Vector3 p={x,y,z};
            int role=t->blocks.byId[kind].role;
            if(t->fallCount && (role==SAND || role==GRAVEL)){
                Change *e=CellEdit(t,x,y,z);
                if(e && e->falling) continue;
            }
            if(Flower(role)){
                *mask=64;
                unsigned seed=t->seed+92837111u*(x+t->ox)+689287499u*(z+t->oz);
                if(pass) Wildflower(m,(Vector3){(x-ox)*BLOCK,y*BLOCK,(z-oz)*BLOCK},(seed%1000000)*12+role-BLOOM0);
                else size+=24;
                continue;
            }
            if(role==FERN || role==CORAL || role==SAPLING || role==LAVA || role==TORCH || Decorative(role) || CavePart(role) || IsMachine(role) || IsFixture(role) || role==KELP || role==FURNACE) continue;
            if(HasParts(role)){
                *mask=64;
                Part parts[6];
                if(pass) FurnitureHalf(m,t,p,kind,ox,oz); else size+=36*FurnitureParts(role,parts);
                continue;
            }
            for(int d=0;d<6;d++){
                Vector3 n=normals[d];
                if(pass){
                    if(!(*mask&(1<<d))) continue;
                }else{
                    int other=Sample(t,Vector3Add(p,n));
                    if(other==t->blocks.id[FERN] || other==t->blocks.id[CORAL] || Flower(t->blocks.byId[other].role) || other==t->blocks.id[LAVA] || HasParts(t->blocks.byId[other].role) || t->blocks.byId[other].role==FURNACE) other=0;
                    if((!y && n.y<0) || (other && (other!=t->blocks.id[NEEDLES] || other==kind))) continue;
                    *mask|=1<<d;
                }
                bool fringe=kind==t->blocks.id[NEEDLES] && n.y==0;
                if(pass){
                    Face(m,t,p,n,kind,ox,oz,false);
                    if(fringe) Face(m,t,p,n,kind,ox,oz,true);
                }else size+=fringe?12:6;
            }
        }
        if(!size) return true;
        if(!pass){
            // Keep a non-indexed fallback for highly fragmented user builds.
            if(size/6*4<=65535) m->indices=MemAlloc(size*sizeof(unsigned short));
            int count=m->indices?size/6*4:size;
            m->vertices=MemAlloc(count*3*sizeof(float));
            m->normals=MemAlloc(count*3*sizeof(float));
            m->texcoords=MemAlloc(count*2*sizeof(float));
            m->colors=MemAlloc(count*4);
            if(!m->vertices || !m->normals || !m->texcoords || !m->colors) return false;
        }
    }
    // Pad the occupied rows to include foliage fringe and angled fixtures.
    *bounds=(Vector2){(low-1)*BLOCK,(high+2)*BLOCK};
    m->triangleCount=size/3;
    if(m->indices) GroupFaces(m,ends);
    UploadMesh(m,false);
    return m->vaoId!=0;
}

static float Grain(int x,int z,unsigned seed)
{
    unsigned h=seed+92837111u*x+689287499u*z;
    h=(h^(h>>16))*2246822519u;
    return ((h^(h>>13))&65535)/65535.f;
}

// Rows 0-1 contain ore colours, rows 4-5 store tangent XY and mineral coverage.
static void OreTiles(Image image,int side)
{
    static const Vector3 pigment[]={{32,36,43},{203,103,55},{196,153,124},
                                    {157,160,207},{52,216,225},{246,182,46}};
    Color *pixels=image.data;
    float *height=MemAlloc(side*side*sizeof(float));
    if(!height) return;
    for(int ore=0;ore<6;ore++){
        int start=ore%3*side+ore/3*side*image.width;
        unsigned seed=9137+ore*781;
        for(int y=0;y<side;y++) for(int x=0;x<side;x++){
            float u=(float)x/side,v=(float)y/side;
            float dust=Grain(x,y,seed)-.5f;
            float grain=Grain(x/4,y/4,seed+72)-.5f;
            float seam=v-.52f+.19f*sinf(6.28f*u+ore)+.035f*sinf(19*u);
            float px=9*u+.14f*sinf(31*v),py=10*v+.12f*sinf(27*u);
            float peak=-1,hue=0;
            for(int i=(int)px-1;i<=(int)px+1;i++)
            for(int j=(int)py-1;j<=(int)py+1;j++){
                float a=px-i-Grain(i,j,seed),b=py-j-Grain(i,j,seed+1);
                float r=Grain(i,j,seed+2);
                float d=fmaxf(fabsf(a+.32f*b),fmaxf(fabsf(b-.18f*a),.71f*(fabsf(a)+fabsf(b))));
                float q=.24f+.34f*r-d-.93f*fabsf(seam);
                if(q>peak){ peak=q; hue=r; }
            }
            peak+=grain*.055f+dust*.025f;
            float mask=Clamp(peak*47+.5f,0,1);
            float layer=sinf(64*v+4*sinf(8*u)+2*sinf(13*v));
            float rock=106+layer*7+grain*23+dust*29+17*(Grain(x/15,y/12,81)-.5f);
            rock*=.65f+.35f*Clamp(-peak*20,0,1);
            Vector3 tint=pigment[ore];
            if(ore==1 && hue<.38f) tint=(Vector3){61,151,131};
            float gain=.62f+.39f*hue+.38f*peak+grain*.18f+dust*.09f;
            Vector3 c=Vector3Lerp((Vector3){rock-4,rock,rock+4},Vector3Scale(tint,gain),mask);
            int k=start+y*image.width+x;
            pixels[k]=(Color){Clamp(c.x,0,255),Clamp(c.y,0,255),Clamp(c.z,0,255),255};
            height[y*side+x]=.38f*grain+.18f*dust+.5f*layer+mask*(1.4f+side*.064f*peak);
            pixels[k+4*side*image.width]=(Color){128,128,255*mask,255};
        }
        for(int y=1;y<side-1;y++) for(int x=1;x<side-1;x++){
            int i=y*side+x;
            Vector3 n=Vector3Normalize((Vector3){height[i-1]-height[i+1],height[i-side]-height[i+side],2});
            Color *out=&pixels[start+(y+4*side)*image.width+x];
            out->r=128+127*n.x;
            out->g=128+127*n.y;
        }
    }
    MemFree(height);
}

// Keep the furnace art in row two.
static bool PasteTile(Image *atlas,const char *name,int x,int y)
{
    Image image=LoadImage(TextFormat("assets/textures/%s.png",name));
    if(!image.data) return false;
    ImageDraw(atlas,image,(Rectangle){0,0,image.width,image.height},(Rectangle){x,y,256,256},WHITE);
    UnloadImage(image);
    return true;
}

static Texture BoardsAtlas(const char *path)
{
    Image atlas=LoadImage(path);
    if(!atlas.data) return (Texture){0};
    ImageResizeCanvas(&atlas,512,512,0,0,BLANK);
    bool ok=PasteTile(&atlas,"plank",0,0) && PasteTile(&atlas,"plank_normal",0,256)
         && PasteTile(&atlas,"bricks_normal",256,256);
    Texture tex=ok?LoadTextureFromImage(atlas):(Texture){0};
    UnloadImage(atlas);
    return tex;
}

static Texture MineralAtlas(const char *path)
{
    Image image=LoadImage(path);
    if(!image.data) return (Texture){0};
    int side=image.width/3;
    ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageResizeCanvas(&image,image.width,7*side,0,0,BLANK);
    if(!PasteTile(&image,"bricks",2*side,3*side)){UnloadImage(image);return (Texture){0};}
    OreTiles(image,side);
    Color *pixels=image.data;
    for(int y=0;y<side;y++) for(int x=0;x<side;x++){
        float u=x/(float)side,v=y/(float)side;
        float dust=Grain(x,y,37)-.5f;
        // Two rolled sheet finishes with a recessed border and countersunk rivets.
        for(int alloy=0;alloy<2;alloy++){
            float a=fminf(u,1-u),b=fminf(v,1-v),edge=fminf(a,b);
            float r=hypotf(a-.085f,b-.085f);
            float grain=Grain(x/39,y,39)*7+Grain(x/8,y,17)*4+dust*7;
            float tone=grain+13*cosf(8*v+3*u)+(alloy?12*sinf(19*u+7*v):0);
            if(edge<.012f) tone-=76;
            else if(edge<.024f) tone+=u+v<1?41:-27;
            else if(edge<.04f) tone-=24;
            if(r<.032f) tone=r>.024f?-83:(a+b<.17f?34:-28);
            if(alloy && fabsf(a+b-.145f)<.007f && edge>.04f) tone-=38;
            pixels[(6*side+y)*image.width+alloy*side+x]=(Color){
                Clamp((alloy?113:161)+tone,0,255),Clamp((alloy?137:168)+tone,0,255),
                Clamp((alloy?187:174)+tone,0,255),255};
        }
        float ripple=sinf(PI*2*(v*5+.29f*sinf(u*PI*4)));
        int sand=194+31*dust+6*ripple+9*Grain(x/4,y/4,16);
        pixels[(2*side+y)*image.width+2*side+x]=(Color){sand+19,sand,sand-52,255};
        int snow=219+15*dust+6*ripple;
        pixels[(3*side+y)*image.width+side+x]=(Color){snow,snow+9,snow+16,255};
        float px=u*14,py=v*18,nearest=99,second=99,hue=0,light=0;
        for(int i=(int)px-1;i<=(int)px+1;i++) for(int j=(int)py-1;j<=(int)py+1;j++){
            float a=px-i-Grain(i,j,41),b=py-j-Grain(i,j,71);
            float d=a*a+b*b;
            if(d<nearest){
                second=nearest; nearest=d; hue=Grain(i,j,31);
                light=-24*a-37*b;
            }else if(d<second) second=d;
        }
        int grey=Clamp((87+73*hue+light+30*dust)*(.48f+.52f*Clamp((second-nearest)*8,0,1)),24,230);
        pixels[(3*side+y)*image.width+x]=(Color){grey+8,grey,grey-8,255};
    }
    Texture atlas=LoadTextureFromImage(image);
    UnloadImage(image);
    return atlas;
}

// Raylib 5.5 reserves twelve material slots. Slots 7-9 bind cubemaps,
// 10 holds the light volume, and the last 2D slot holds sun depth.
enum { SUN_MAP=MATERIAL_MAP_BRDF+1 };

bool LoadLandscape(Landscape *s,Terrain *t)
{
    s->terrain=t;
    if(!LoadMachineModels(s)) return false;
    PrimeFalls(t);
    PrepareLiquids(s,t);
    s->waterMaterial=LoadMaterialDefault();
    s->waterMaterial.shader=LoadShader("assets/shaders/water.vs","assets/shaders/water.fs");
    if(GetShaderLocation(s->waterMaterial.shader,"eye")<0) return false;
    s->light.pixels=MemAlloc(LIGHT_CELLS*sizeof(Color));
    s->light.queue=MemAlloc(LIGHT_CELLS*sizeof(int));
    if(!s->light.pixels || !s->light.queue) return false;
    BakeLight(&s->light,t);
    s->material=LoadMaterialDefault();
    Shader sh=LoadShader("assets/shaders/terrain.vs","assets/shaders/terrain.fs");
    s->material.shader=sh;
    Image image={s->light.pixels,LIGHT_WIDTH,LIGHT_CELLS/LIGHT_WIDTH,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture lut=LoadTextureFromImage(image);
    if(!lut.id) return false;
    SetMaterialTexture(&s->material,MATERIAL_MAP_BRDF,lut);
    SetMaterialTexture(&s->waterMaterial,MATERIAL_MAP_ALBEDO,lut);
    Shader water=s->waterMaterial.shader;
    SetShaderValue(water,GetShaderLocation(water,"gridSize"),(int[]){SIDE,HEIGHT},SHADER_UNIFORM_IVEC2);
    sh.locs[SHADER_LOC_MAP_BRDF]=GetShaderLocation(sh,"voxels");
    if(sh.locs[SHADER_LOC_MAP_BRDF]<0) return false;
    int dims[]={SIDE,HEIGHT};
    SetShaderValue(sh,GetShaderLocation(sh,"gridSize"),dims,SHADER_UNIFORM_IVEC2);
    s->shadow=LoadRenderTexture(1536,1536);
    s->shadowMaterial=LoadMaterialDefault();
    s->shadowMaterial.shader=LoadShader("assets/shaders/sun.vs","assets/shaders/sun.fs");
    s->shadowTime=-1;
    sh.locs[SHADER_LOC_MAP_ALBEDO+SUN_MAP]=GetShaderLocation(sh,"sunMap");
    if(!s->shadow.id || sh.locs[SHADER_LOC_MAP_ALBEDO+SUN_MAP]<0 ||
       GetShaderLocation(s->shadowMaterial.shader,"sunView")<0) return false;
    SetMaterialTexture(&s->material,SUN_MAP,s->shadow.texture);
    s->eye=GetShaderLocation(sh,"eye");
    s->feet=GetShaderLocation(sh,"feet");
    s->damage=GetShaderLocation(sh,"damage");
    if(s->damage<0 || s->eye<0 || s->feet<0) return false;
    const char *paths[]={"assets/textures/albedo.png","assets/textures/metallic.png","assets/textures/normal.png","assets/textures/forest.png","assets/textures/rings.png","assets/textures/worktop.png","assets/textures/minerals.png"};
    for(int i=0;i<7;i++){
        Texture tex=i==6?MineralAtlas(paths[i]):i==5?BoardsAtlas(paths[i]):LoadTexture(paths[i]);
        if(!tex.id) return false;
        GenTextureMipmaps(&tex);
        SetTextureFilter(tex,TEXTURE_FILTER_TRILINEAR);
        SetMaterialTexture(&s->material,i,tex);
        sh.locs[SHADER_LOC_MAP_ALBEDO+i]=GetShaderLocation(sh,TextFormat("texture%d",i));
    }
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        if(!BuildChunk(&s->chunks[x][z],&s->boundsY[x][z],s->faceEnds[x][z],t,x*CHUNK,z*CHUNK)) return false;
    return true;
}

// Conservative box/frustum test. Keep the entire vertical build range.
bool VisibleRows(Camera3D camera,int x,int z,float limit,Vector2 rows)
{
    float half=CHUNK*BLOCK*.5f,h=(rows.y-rows.x)*.5f;
    Vector3 d=Vector3Subtract((Vector3){(2*x+1)*half,rows.x+h,(2*z+1)*half},camera.position);
    if(d.x*d.x+d.z*d.z>limit*limit) return false;
    Vector3 dir=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    Vector3 right=Vector3Normalize(Vector3CrossProduct(dir,camera.up));
    Vector3 up=Vector3CrossProduct(right,dir);
    float v=tanf(camera.fovy*DEG2RAD*.5f),u=v*GetRenderWidth()/GetRenderHeight();
    Vector3 a=Vector3Scale(dir,u),b=Vector3Scale(dir,v);
    Vector3 planes[]={dir,Vector3Add(a,right),Vector3Subtract(a,right),Vector3Add(b,up),Vector3Subtract(b,up)};
    for(int i=0;i<5;i++){
        Vector3 n=planes[i];
        if(Vector3DotProduct(d,n)+half*(fabsf(n.x)+fabsf(n.z))+h*fabsf(n.y)<0) return false;
    }
    return true;
}

bool ChunkVisible(Camera3D camera,int x,int z,float limit)
{
    return VisibleRows(camera,x,z,limit,(Vector2){0,HEIGHT*BLOCK});
}

// All chunks share one shader and texture set. The OpenGL 3.3 VAOs
// already contain the attribute and element bindings for each mesh.
void DrawChunkVAO(const Mesh *m,Shader shader,Matrix model,const Matrix *vp)
{
    rlSetUniformMatrix(shader.locs[SHADER_LOC_MATRIX_MODEL],model);
    if(vp) rlSetUniformMatrix(shader.locs[SHADER_LOC_MATRIX_MVP],MatrixMultiply(model,*vp));
    rlEnableVertexArray(m->vaoId);
    if(m->indices) rlDrawVertexArrayElements(0,m->triangleCount*3,NULL);
    else rlDrawVertexArray(0,m->vertexCount);
}

// The orthographic sun projection covers the diagonal of the loaded region.
// Keep the last projection and its depth texture together between updates.
void UpdateShadows(Landscape *s,float clock)
{
    const Terrain *t=s->terrain;
    if(clock>=.5f) return;
    bool same=s->shadowSeed==t->seed && s->shadowRevision==t->revision;
    bool shifted=s->shadowX!=t->ox || s->shadowZ!=t->oz;
    if(same && !shifted && fabsf(clock-s->shadowTime)<.00070f) return;
    // Reproject the previous depth map during a streaming step. Refresh
    // on the next frame, when the terrain upload no longer competes with it.
    if(same && shifted && fabsf(clock-s->shadowTime)<.001f){
        Matrix delta=MatrixTranslate((t->ox-s->shadowX)*BLOCK,0,(t->oz-s->shadowZ)*BLOCK);
        Shader terrain=s->material.shader;
        SetShaderValueMatrix(terrain,GetShaderLocation(terrain,"sunView"),MatrixMultiply(delta,s->shadowView));
        s->shadowTime=-1;
        return;
    }
    s->shadowTime=clock;
    s->shadowX=t->ox; s->shadowZ=t->oz;
    s->shadowRevision=t->revision; s->shadowSeed=t->seed;
    Vector3 sun=Vector3Normalize((Vector3){cosf(2*PI*clock),sinf(2*PI*clock),-.38f});
    Vector3 center={SIDE*BLOCK/2,HEIGHT*BLOCK/2,SIDE*BLOCK/2};
    Matrix view=MatrixLookAt(Vector3Add(center,Vector3Scale(sun,80)),center,(Vector3){0,1,0});
    Matrix projection=MatrixMultiply(view,MatrixOrtho(-72,72,-72,72,1,160));
    s->shadowView=projection;
    Shader depth=s->shadowMaterial.shader,sh=s->material.shader;
    SetShaderValueMatrix(depth,GetShaderLocation(depth,"sunView"),projection);
    SetShaderValueMatrix(sh,GetShaderLocation(sh,"sunView"),projection);
    BeginTextureMode(s->shadow);
    ClearBackground(WHITE);
    rlEnableDepthTest();
    rlEnableShader(depth.id);
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++){
        Mesh m=s->chunks[x][z];
        if(m.vertexCount) DrawChunkVAO(&m,depth,MatrixTranslate(x*CHUNK*BLOCK,0,z*CHUNK*BLOCK),NULL);
    }
    DrawWorkshopShadows(s,depth);
    rlDisableVertexArray();
    rlDisableShader();
    rlDisableDepthTest();
    EndTextureMode();
}

void DrawLandscape(Landscape *s,Camera3D camera,Vector3 feet)
{
    Shader sh=s->material.shader;
    SetShaderValue(sh,s->damage,&s->target,SHADER_UNIFORM_VEC4);
    SetShaderValue(sh,s->eye,&camera.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(sh,s->feet,&feet,SHADER_UNIFORM_VEC3);
    Vector2 origin={s->terrain->ox*BLOCK,s->terrain->oz*BLOCK};
    SetShaderValue(sh,GetShaderLocation(sh,"rockOrigin"),&origin,SHADER_UNIFORM_VEC2);
    // Near-to-far bins: opaque foreground rejects the hills and caves behind it.
    int head[COUNT*2],next[COUNT*COUNT];
    memset(head,-1,sizeof head);
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++){
        if(!s->chunks[x][z].vertexCount || !VisibleRows(camera,x,z,s->fullFaces?55:49,s->boundsY[x][z])) continue;
        float dx=x+.5f-camera.position.x/(CHUNK*BLOCK),dz=z+.5f-camera.position.z/(CHUNK*BLOCK);
        int ring=(int)(2*sqrtf(dx*dx+dz*dz));
        int index=x*COUNT+z;
        next[index]=head[ring];
        head[ring]=index;
    }
    rlDrawRenderBatchActive();
    rlEnableShader(sh.id);
    const int units[]={0,1,2,3,4,5,6,MATERIAL_MAP_BRDF,SUN_MAP};
    for(unsigned j=0;j<sizeof units/sizeof *units;j++){
        int i=units[j];
        rlActiveTextureSlot(i);
        rlEnableTexture(s->material.maps[i].texture.id);
        rlSetUniform(sh.locs[SHADER_LOC_MAP_ALBEDO+i],&i,RL_SHADER_UNIFORM_INT,1);
    }
    Matrix vp=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
    for(int k=0;k<COUNT*2;k++) for(int i=head[k];i>=0;i=next[i]){
        int x=i/COUNT,z=i%COUNT;
        Mesh *mesh=&s->chunks[x][z];
        float span=CHUNK*BLOCK;
        Matrix model=MatrixTranslate(x*span,0,z*span);
        if(!mesh->indices || s->fullFaces){DrawChunkVAO(mesh,sh,model,&vp);continue;}
        rlSetUniformMatrix(sh.locs[SHADER_LOC_MATRIX_MODEL],model);
        rlSetUniformMatrix(sh.locs[SHADER_LOC_MATRIX_MVP],MatrixMultiply(model,vp));
        rlEnableVertexArray(mesh->vaoId);
        Vector3 p=camera.position;
        bool draw[]={p.x>=x*span-.5f,p.x<=(x+1)*span+.5f,p.y>=s->boundsY[x][z].x,
                     p.y<=s->boundsY[x][z].y,p.z>=z*span-.5f,p.z<=(z+1)*span+.5f,true};
        int first=0,end=0;
        for(int j=0;j<7;j++){
            int nextEnd=s->faceEnds[x][z][j];
            if(!draw[j]){
                if(end>first) rlDrawVertexArrayElements(first,end-first,NULL);
                first=nextEnd;
            }
            end=nextEnd;
        }
        if(end>first) rlDrawVertexArrayElements(first,end-first,NULL);
    }
    rlDisableVertexArray();
    for(int j=(int)(sizeof units/sizeof *units)-1;j>=0;j--){
        rlActiveTextureSlot(units[j]);
        rlDisableTexture();
    }
    rlDisableShader();
}

void FreeLandscape(Landscape *s)
{
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        UnloadMesh(s->chunks[x][z]);
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        if(s->waterChunks[x][z].vaoId) UnloadMesh(s->waterChunks[x][z]);
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        if(s->lavaChunks[x][z].vaoId) UnloadMesh(s->lavaChunks[x][z]);
    FreeMachineModels(s);
    if(s->waterMaterial.maps){
        // The terrain owns the shared light texture.
        s->waterMaterial.maps[MATERIAL_MAP_ALBEDO].texture=(Texture){0};
        UnloadMaterial(s->waterMaterial);
    }
    if(s->material.maps) s->material.maps[SUN_MAP].texture=(Texture){0};
    if(s->shadow.id) UnloadRenderTexture(s->shadow);
    if(s->shadowMaterial.maps) UnloadMaterial(s->shadowMaterial);
    FreePlan(s->plan);
    MemFree(s->light.queue);
    MemFree(s->light.pixels);
    if(s->material.maps) UnloadMaterial(s->material);
}


static bool Refresh(Landscape *s,const Terrain *t,int x,int z)
{
    Mesh next={0};
    if(!BuildChunk(&next,&s->boundsY[x][z],s->faceEnds[x][z],t,x*CHUNK,z*CHUNK)){UnloadMesh(next); return false;}
    UnloadMesh(s->chunks[x][z]);
    s->chunks[x][z]=next;
    s->dirty[x][z]=false;
    return true;
}

static void ShiftGrid(Grid grid,int dx,int dz)
{
    if(dx) memmove(grid+(dx<0?CHUNK:0),grid+(dx>0?CHUNK:0),(SIDE-CHUNK)*sizeof grid[0]);
    if(dz) for(int x=0;x<SIDE;x++)
        memmove(grid[x]+(dz<0?CHUNK:0),grid[x]+(dz>0?CHUNK:0),(SIDE-CHUNK)*HEIGHT);
}

// Keep physics and GPU coordinates local. Only incoming strips need generation.
Vector3 StreamTerrain(Terrain *t,Landscape *s,Vector3 pos)
{
    const float span=CHUNK*BLOCK,center=SIDE*BLOCK*.5f;
    int dx=pos.x>center+.75f*span ? 1 : pos.x<center-.75f*span ? -1 : 0;
    int dz=pos.z>center+.75f*span ? 1 : pos.z<center-.75f*span ? -1 : 0;
    if(dx || dz){
        const Terrain *prepared=ConsumePlan(s,t,dx,dz);
        s->light.dirty=!prepared;
        int skip=dx*CHUNK,shift=dz*CHUNK;
        ShiftGrid(t->cells,dx,dz);
        ShiftGrid(t->water,dx,dz);
        ShiftGrid(t->lava,dx,dz);
        for(unsigned k=0;k<192;k++){
            t->quench[k].pos.x-=skip*BLOCK;
            t->quench[k].pos.z-=shift*BLOCK;
        }
        Vector2 heights[2][COUNT][COUNT]={0};
        Spray spray[COUNT][COUNT]={0};
        Mesh molten[COUNT][COUNT]={0};
        bool hot[COUNT][COUNT]={0},rebuild[COUNT][COUNT]={0};
        t->ox+=skip; t->oz+=shift;
        t->spawn.x-=skip*BLOCK; t->spawn.z-=shift*BLOCK;
        Mesh moved[COUNT][COUNT]={0},wet[COUNT][COUNT]={0};
        bool active[COUNT][COUNT]={0},refresh[COUNT][COUNT]={0};
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++){
            int a=x+dx,b=z+dz;
            if((unsigned)a<COUNT && (unsigned)b<COUNT){
                molten[x][z]=s->lavaChunks[a][b];
                s->lavaChunks[a][b]=(Mesh){0};
                hot[x][z]=t->lavaActive[a][b];
                rebuild[x][z]=t->lavaDirty[a][b];
                for(int l=0;l<2;l++) heights[l][x][z]=s->liquidY[l][a][b];
                spray[x][z]=s->spray[a][b];
                for(int j=0;j<spray[x][z].count;j++){
                    spray[x][z].point[j].x-=skip*BLOCK;
                    spray[x][z].point[j].z-=shift*BLOCK;
                }
                wet[x][z]=s->waterChunks[a][b];
                s->waterChunks[a][b]=(Mesh){0};
                active[x][z]=t->flowing[a][b];
                refresh[x][z]=t->waterDirty[a][b];
            }
            else for(int u=x*CHUNK;u<(x+1)*CHUNK;u++) memset(t->lava[u][z*CHUNK],0,CHUNK*HEIGHT);
            if((dx && (x<2 || x>=COUNT-2)) || (dz && (z<2 || z>=COUNT-2)))
                hot[x][z]=rebuild[x][z]=true;
            // The former border now has neighbours, and the opposite strip
            // just lost them. Only existing streams need a simulation tick.
            if((dx && (x==(dx>0?COUNT-2:1) || x==(dx>0?0:COUNT-1))) ||
               (dz && (z==(dz>0?COUNT-2:1) || z==(dz>0?0:COUNT-1)))){
                refresh[x][z]=true;
                for(int i=x*CHUNK;i<(x+1)*CHUNK && !active[x][z];i++)
                    for(int j=z*CHUNK;j<(z+1)*CHUNK && !active[x][z];j++)
                        for(int y=0;y<HEIGHT;y++){
                            unsigned level=t->water[i][j][y];
                            if(level && level!=WATER_SOURCE){ active[x][z]=true; break; }
                        }
            }
        }
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
            if(s->waterChunks[x][z].vaoId) UnloadMesh(s->waterChunks[x][z]);
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
            if(s->lavaChunks[x][z].vaoId) UnloadMesh(s->lavaChunks[x][z]);
        memcpy(s->lavaChunks,molten,sizeof molten);
        memcpy(t->lavaActive,hot,sizeof hot);
        memcpy(t->lavaDirty,rebuild,sizeof rebuild);
        memcpy(s->liquidY,heights,sizeof heights);
        memcpy(s->spray,spray,sizeof spray);
        memcpy(s->waterChunks,wet,sizeof wet);
        memcpy(t->flowing,active,sizeof active);
        memcpy(t->waterDirty,refresh,sizeof refresh);
        Vector2 bounds[COUNT][COUNT]={0};
        int groups[COUNT][COUNT][7]={0};
        bool dirty[COUNT][COUNT]={0};
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++){
            int a=x+dx,b=z+dz;
            if((unsigned)a<COUNT && (unsigned)b<COUNT){
                moved[x][z]=s->chunks[a][b];
                bounds[x][z]=s->boundsY[a][b];
                memcpy(groups[x][z],s->faceEnds[a][b],sizeof groups[x][z]);
                dirty[x][z]=s->dirty[a][b];
                s->chunks[a][b]=(Mesh){0};
            }else{
                for(int u=x-1;u<=x+1;u++) for(int v=z-1;v<=z+1;v++)
                    if((unsigned)u<COUNT && (unsigned)v<COUNT)
                        t->lavaActive[u][v]=t->lavaDirty[u][v]=true;
                if(prepared){
                    t->loose=true;
                    for(int i=x*CHUNK;i<(x+1)*CHUNK;i++){
                        memcpy(t->cells[i][z*CHUNK],prepared->cells[i][z*CHUNK],CHUNK*HEIGHT);
                        memcpy(t->water[i][z*CHUNK],prepared->water[i][z*CHUNK],CHUNK*HEIGHT);
                    }
                    t->waterDirty[x][z]=true;
                    for(int u=x-1;u<=x+1;u++) for(int v=z-1;v<=z+1;v++)
                        if((unsigned)u<COUNT && (unsigned)v<COUNT && prepared->flowing[u][v])
                            t->flowing[u][v]=true;
                }else GenerateChunk(t,x*CHUNK,z*CHUNK);
                int nx=x-dx,nz=z-dz;
                if((dx && (unsigned)nx<COUNT && t->flowing[nx][z]) ||
                   (dz && (unsigned)nz<COUNT && t->flowing[x][nz]))
                    t->flowing[x][z]=true;
                dirty[x][z]=true;
            }
            // Only the two rows whose neighbours changed need new edge faces.
            if((dx && (x==(dx>0?COUNT-2:1) || x==(dx>0?0:COUNT-1))) ||
               (dz && (z==(dz>0?COUNT-2:1) || z==(dz>0?0:COUNT-1)))) dirty[x][z]=true;
        }
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++) if(s->chunks[x][z].vaoId) UnloadMesh(s->chunks[x][z]);
        memcpy(s->chunks,moved,sizeof moved);
        memcpy(s->boundsY,bounds,sizeof bounds);
        memcpy(s->faceEnds,groups,sizeof groups);
        memcpy(s->dirty,dirty,sizeof dirty);
    }
    else PreparePlan(s,t,pos.x-center,pos.z-center);
    // Upload one queued mesh per frame, nearest first.
    for(int budget=0;budget<1;budget++){
        float best=1e9f;
        int a=-1,b=-1;
        for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++) if(s->dirty[x][z]){
            float u=(x+.5f+dx)*span-pos.x,v=(z+.5f+dz)*span-pos.z;
            if(u*u+v*v<best){best=u*u+v*v; a=x; b=z;}
        }
        if(a<0) break;
        Refresh(s,t,a,b);
    }
    return (Vector3){dx*span,0,dz*span};
}

bool EditBlock(Landscape *s,Terrain *t,int x,int y,int z,int id)
{
    if((unsigned)x>=SIDE || (unsigned)z>=SIDE || (unsigned)y>=HEIGHT ||
       (unsigned)id>255 || t->blocks.byId[id].itemOnly || !t->blocks.byId[id].name[0]) return false;
    int old=BlockAt(t,x,y,z);
    if((old!=0)==(id!=0) || !RecordChange(t,x,y,z,id)) return false;
    if(old && (Electric(t->blocks.byId[old].role) || old==t->blocks.id[TNT])){
        for(int i=0;i<1024;i++) for(Change *e=t->changes[i];e;e=e->next)
            if(e->connected && e->wireX==x+t->ox && e->wireY==y && e->wireZ==z+t->oz) e->connected=false;
        s->light.dirty=true;
    }
    t->cells[x][z][y]=id;
    int loose=id?id:BlockAt(t,x,y+1,z);
    if(loose==t->blocks.id[SAND] || loose==t->blocks.id[GRAVEL]) t->loose=true;
    t->lava[x][z][y]=0;
    for(int a=x-1;a<=x+1;a++) for(int b=z-1;b<=z+1;b++)
        if((unsigned)a<SIDE && (unsigned)b<SIDE)
            t->lavaActive[a/CHUNK][b/CHUNK]=t->lavaDirty[a/CHUNK][b/CHUNK]=true;
    if((old==t->blocks.id[KELP] || (old==t->blocks.id[CORAL] && WaterAt(t,x,y,z))) && !id) RecordChange(t,x,y,z,WATER_EDIT);
    else if(id!=t->blocks.id[KELP] && id!=t->blocks.id[CORAL]){
        if(t->water[x][z][y] || WaterAt(t,x,y+1,z) || WaterAt(t,x-1,y,z) ||
           WaterAt(t,x+1,y,z) || WaterAt(t,x,y,z-1) || WaterAt(t,x,y,z+1)){
            t->water[x][z][y]=0;
            WakeWater(t,x,z);
        }
    }
    int role=t->blocks.byId[id?id:old].role;
    if(role==BASIN || role==CHEST || role==BOILER) s->light.dirty=true;
    // Shafts and gears have dynamic meshes and do not obstruct light.
    if(IsFixture(t->blocks.byId[id?id:old].role) || (id?id:old)==t->blocks.id[KELP] || IsMachine(t->blocks.byId[id?id:old].role)) return true;
    s->light.dirty=true;
    for(int a=x-1;a<=x+1;a++) for(int b=z-1;b<=z+1;b++)
        if((unsigned)a<SIDE && (unsigned)b<SIDE)
            s->dirty[a/CHUNK][b/CHUNK]=true;
    return true;
}

void FlushEdits(Landscape *s,const Terrain *t)
{
    for(int x=0;x<COUNT;x++) for(int z=0;z<COUNT;z++)
        if(s->dirty[x][z]) Refresh(s,t,x,z);
}

bool SetBlock(Landscape *s,Terrain *t,int x,int y,int z,int id)
{
    int old=BlockAt(t,x,y,z),water=WaterAt(t,x,y,z);
    if(!EditBlock(s,t,x,y,z,id)) return false;
    if(IsFixture(t->blocks.byId[id?id:old].role) || (id?id:old)==t->blocks.id[KELP] || IsMachine(t->blocks.byId[id?id:old].role) || Refresh(s,t,x/CHUNK,z/CHUNK)) return true;
    EditBlock(s,t,x,y,z,old);
    t->water[x][z][y]=water;
    if(water==WATER_SOURCE) RecordChange(t,x,y,z,WATER_EDIT);
    return false;
}
