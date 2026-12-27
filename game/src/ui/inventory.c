#include "ui/inventory.h"
#include "ui/kit.h"
#include "raymath.h"
#include <string.h>
#include <stdio.h>

static const Color paper={245,241,220,255},dim={175,181,172,255},gold={235,194,121,255};
static float unit,ox,oy;
static Vector2 cursor;
static Font face;

static bool wide;
static void Layout(Inventory *inv,bool catalog)
{
    wide=catalog;
    float width=wide?1000:816,height=wide?550:448;
    float margin=wide?20:44;
    unit=fminf(GetScreenWidth()/(width+margin),GetScreenHeight()/(height+margin));
    ox=(GetScreenWidth()-width*unit)/2;
    oy=(GetScreenHeight()-height*unit)/2;
    Vector2 mouse=GetMousePosition();
    cursor=(Vector2){(mouse.x-ox)/unit,(mouse.y-oy)/unit};
    face=inv->font;
}
static Rectangle Box(float x,float y,float w,float h){return (Rectangle){ox+x*unit,oy+y*unit,w*unit,h*unit};}
static bool Over(float x,float y,float w,float h){return CheckCollisionPointRec(cursor,(Rectangle){x,y,w,h});}
static void Rect(float x,float y,float w,float h,Color c){DrawRectangleRec(Box(x,y,w,h),c);}
static void Label(const char *txt,float x,float y,float size,Color c)
{
    DrawTextEx(face,txt,(Vector2){ox+x*unit,oy+y*unit},size*unit,.38f*unit,c);
}

bool InitInventory(RelayGame *g)
{
    Landscape *s=&g->landscape;
    Inventory *a=&g->inventory;
    int codes[352];
    for(int i=0;i<352;i++) codes[i]=32+i;
    a->font=LoadFontEx("C:/Windows/Fonts/segoeui.ttf",40,codes,352);
    if(!a->font.texture.id) a->font=GetFontDefault();
    SetTextureFilter(a->font.texture,TEXTURE_FILTER_BILINEAR);
    for(int role=1;role<ROLE_COUNT;role++){
        if(!CustomItem(role) && s->terrain->blocks.byId[s->terrain->blocks.id[role]].itemOnly) continue;
        if(role==STEAM_HEAD || role==DOOR_TOP || SecondHalf(role) || role==TABLE_Z || (IsBed(role) && role!=BED)) continue;
        int id=g->terrain.blocks.id[role];
        s->icons[id]=LoadRenderTexture(112,112);
        if(!s->icons[id].id) return false;
        BeginTextureMode(s->icons[id]);
        ClearBackground(BLANK);
        BeginMode3D((Camera3D){{1.65f,1.65f,3},{0,0,0},{0,1,0},2.48f,CAMERA_ORTHOGRAPHIC});
        Quaternion view=IsEgg(role)?QuaternionFromEuler(-.32f,.32f,0):role==PIPE?QuaternionFromEuler(0,-PI/2,0):
                        role==CRANK?QuaternionMultiply(QuaternionFromEuler(0,-.5f,0),QuaternionFromEuler(0,0,1.28f)):
                        role==MOTOR?QuaternionFromEuler(0,-.48f,0):
                        role==PRESS?QuaternionFromEuler(0,1.29f,0):QuaternionIdentity();
        if(role==LAVA){
            DrawCube(Vector3Zero(),1.42f,1.42f,1.42f,(Color){225,61,12,255});
            for(int i=-2;i<=2;i++) DrawCube((Vector3){i*.26f,.714f,.13f*sinf(i*5)},.23f,.025f,1.1f,(Color){255,145+i*33,12,255});
        }else DrawItemBlock(s,&g->terrain.blocks.byId[id],Vector3Zero(),view,role==PIPE?.67f:role==PRESS?.445f:CustomItem(role)?.5f:.73f,-1);
        EndMode3D();
        EndTextureMode();
        SetTextureFilter(s->icons[id].texture,TEXTURE_FILTER_BILINEAR);
    }
    a->origin=-1;
    a->preview=LoadRenderTexture(640,640);
    s->gearShader=LoadShader("assets/shaders/gear.vs","assets/shaders/gear.fs");
    Vector3 light={1,1,1};
    SetShaderValue(s->gearShader,GetShaderLocation(s->gearShader,"objectTint"),&light,SHADER_UNIFORM_VEC3);
    if(!a->preview.id || !IsShaderValid(s->gearShader)) return false;
    for(int i=9;i<=54;i++){
        if(i>=20 && i<=26) continue;
        char path[64];
        snprintf(path,sizeof path,"assets/gear/%d.glb",i);
        Model m=LoadModel(path);
        s->gear[i]=m;
        if(!IsModelValid(m)) return false;
        for(int j=0;j<m.materialCount;j++) m.materials[j].shader=s->gearShader;
        BoundingBox b=GetModelBoundingBox(m);
        Vector3 mid=Vector3Scale(Vector3Add(b.max,b.min),.5f);
        Vector3 range=Vector3Subtract(b.max,b.min);
        float size=fmaxf(range.y,fmaxf(range.x,range.z));
        Camera3D cam={Vector3Add(mid,(Vector3){.42f,.28f,2}),mid,{0,1,0},size*1.18f,CAMERA_ORTHOGRAPHIC};
        s->icons[i]=LoadRenderTexture(112,112);
        BeginTextureMode(s->icons[i]);
        ClearBackground(BLANK);
        BeginMode3D(cam);
        DrawModel(m,Vector3Zero(),1,WHITE);
        EndMode3D();
        EndTextureMode();
        SetTextureFilter(s->icons[i].texture,TEXTURE_FILTER_BILINEAR);
    }
    return true;
}
void FreeInventory(RelayGame *g)
{
    Landscape *s=&g->landscape;
    for(int id=0;id<256;id++)
        if(s->icons[id].id) UnloadRenderTexture(s->icons[id]);
    if(g->inventory.font.texture.id) UnloadFont(g->inventory.font);
    if(g->inventory.preview.id) UnloadRenderTexture(g->inventory.preview);
    for(int i=9;i<=54;i++){
        if(i>=20 && i<=26) continue;
        if(s->gear[i].meshes) UnloadModel(s->gear[i]);
    }
    if(s->gearShader.id) UnloadShader(s->gearShader);
}

void RenderPodium(RelayGame *g)
{
    Player p=NewPlayer();
    p.terrain=&g->terrain;
    p.heading=PI+g->inventory.angle;
    p.idlePhase=fmod(GetTime()/3.2,1);
    memcpy(p.armor,g->items.equipped,sizeof p.armor);
    ViewRig rig=NewViewRig();
    Camera3D cam={{0,.75f,2.45f},{0,.425f,0},{0,1,0},1.30f,CAMERA_ORTHOGRAPHIC};
    BeginTextureMode(g->inventory.preview);
    ClearBackground(BLANK);
    BeginMode3D(cam);
    DrawCylinder((Vector3){0,-.085f,0},.45f,.455f,.078f,64,(Color){61,67,64,255});
    DrawCylinder((Vector3){0,-.012f,0},.445f,.445f,.012f,64,(Color){140,143,125,255});
    DrawAvatar(&g->avatar,&p,&rig,&g->landscape);
    EndMode3D();
    EndTextureMode();
}

void ItemIcon(const Landscape *s,const BlockFactory *f,Rectangle r,Stack stack)
{
    if(!stack.count || !stack.id) return;
    int id=stack.id;
    if(s->icons[id].id){
        Texture2D tex=s->icons[id].texture;
        DrawTexturePro(tex,(Rectangle){0,0,112,-112},r,(Vector2){0},0,WHITE);
        if(stack.count>1) DrawText(TextFormat("%d",stack.count),r.x+2,r.y+r.height*.68f,10,WHITE);
    }else{
        int tile=f->byId[id].top;
        if(tile>=10){
            Texture2D tex=s->material.maps[6].texture;
            int i=tile>=23?tile-23+18:tile-10;
            Rectangle src={(i%3+.06f)*tex.width/3,(i/3+.06f)*tex.height/7,.88f*tex.width/3,.88f*tex.height/7};
            DrawTexturePro(tex,src,(Rectangle){r.x+r.width*.14f,r.y+r.height*.12f,r.width*.72f,r.height*.72f},(Vector2){0},0,WHITE);
            if(stack.count>1) DrawText(TextFormat("%d",stack.count),r.x+1,r.y+r.height*.67f,11,WHITE);
            return;
        }
        int map=tile>=8?5:tile==7?4:tile>=5?3:0;
        UiTile(r,s->material.maps[map].texture,map==5?tile-3:tile,stack.count);
    }
}
static Vector2 Slot(int i)
{
    if(wide){
        if(i<SLOTS) return (Vector2){22+45*i,402};
        return (Vector2){22+52*((i-SLOTS)%6),111+52*((i-SLOTS)/6)};
    }
    if(i<SLOTS) return (Vector2){24+41*i,352};
    i-=SLOTS;
    return (Vector2){24+47*(i%6),103+47*(i/6)};
}
static int Candidate(const Items *it,int index)
{
    for(int i=0;i<CAPACITY;i++) if(ArmorIndex(it->slots[i].id)>=0 && !index--) return i;
    return -1;
}
static int UnderSlot(void)
{
    for(int i=0;i<CAPACITY;i++){
        Vector2 q=Slot(i);
        if(Over(q.x,q.y,wide?(i<SLOTS?44:50):i<SLOTS?38:44,wide?(i<SLOTS?44:50):i<SLOTS?38:44)) return i;
    }
    return -1;
}

void MoveStack(Stack *hand,Stack *slot,bool one)
{
    if(!hand->count){
        if(!one){ *hand=*slot; *slot=(Stack){0}; }
        return;
    }
    if(slot->count && !SameStack(*slot,*hand)){
        if(!one){ Stack temp=*slot; *slot=*hand; *hand=temp; }
        return;
    }
    int n=one?1:hand->count;
    if(n>STACK-slot->count) n=STACK-slot->count;
    if(!slot->count){ *slot=*hand; slot->count=0; }
    slot->count+=n;
    hand->count-=n;
    if(!hand->count) *hand=(Stack){0};
}

static void ReturnStack(Items *it,Stack *s)
{
    if(s->count && !(s->count=StoreStack(it->slots,*s))) *s=(Stack){0};
}

void StowInventory(RelayGame *g)
{
    g->inventory.family=0;
    Inventory *a=&g->inventory;
    if(a->origin>=0 && a->origin<CAPACITY && a->hand.count){
        Stack *slot=&g->items.slots[a->origin];
        if(!slot->count || SameStack(*slot,a->hand)) MoveStack(&a->hand,slot,false);
    }
    ReturnStack(&g->items,&a->hand);
    a->origin=-1;
    for(int i=0;i<9;i++) ReturnStack(&g->items,&a->grid[i]);
}

// The recipe matcher always uses a three-column stride, even in hand mode.
static bool GridCell(const Inventory *a,int i,Vector2 *at)
{
    int side=a->near?3:2;
    if(i%3>=side || i/3>=side) return false;
    float inset=a->near?0:36;
    if(at) *at=(Vector2){353+inset+72*(i%3),114+inset+72*(i/3)};
    return true;
}

static int GridRecipe(const Inventory *a,const BlockFactory *f)
{
    int ids[9];
    for(int i=0;i<9;i++){
        if(a->grid[i].count && !GridCell(a,i,NULL)) return -1;
        ids[i]=a->grid[i].count?a->grid[i].id:0;
    }
    return MatchRecipe(ids,f);
}

bool MakeResult(Inventory *a,const BlockFactory *f,bool apply)
{
    int r=GridRecipe(a,f);
    if(r<0 || (recipes[r].bench && !a->near)) return false;
    int id=Product(f,&recipes[r]);
    if((a->hand.count && !SameStack(a->hand,ItemStack(id,1))) || a->hand.count+recipes[r].amount>STACK) return false;
    if(apply){
        for(int i=0;i<9;i++){
            Stack *s=&a->grid[i];
            if(s->count && !--s->count) s->id=0;
        }
        if(!a->hand.count) a->hand=ItemStack(id,0);
        a->hand.count+=recipes[r].amount;
        a->origin=-1;
    }
    return true;
}

static bool CatalogOpen(const RelayGame *g)
{
    return g->player.creative && !g->items.editingFilter && !g->items.builder && !g->items.active && !g->items.chest && !g->inventory.gear && !g->inventory.crafting;
}

static void Cell(RelayGame *g,float x,float y,float size,Stack item);

// Catalog templates never store items. Clicking one with a carried stack
// discards that stack without touching the bag or selecting a replacement.
void ClickCatalog(Inventory *a,int id,bool right)
{
    if(a->hand.count) a->hand=(Stack){0};
    else a->hand=ItemStack(id,right?STACK:1);
    a->origin=-1;
}

// Tens select a primary tab. Units select its material or function.
int CatalogGroup(const BlockFactory *f,int id)
{
    int r=f->byId[id].role;
    if(r==SHEARS) return 21;
    if(r==WIRE || r==CABLE || Electric(r)) return 31;
    if(r==FERN || r==CORAL || r==JUNGLE || r==CANOPY || r==KAPOK) return 42;
    if(r==BASIN || r==OIL_PAIL) return 32;
    if(r==MIXER || r==WHISK) return 33;
    if(Flower(r)) return 42;
    if(r>=DYE0 && r<=DYE5) return 51;
    if(r==LAUNCHER) return 21;
    if(ArmorIndex(id)>=0) return 22;
    if(ToolKind(id) || r==WRENCH || r==LIGHTER) return 21;
    if(r==BUCKET || r==WATER_BUCKET || r==LAVA_BUCKET || r==PIPE || r==PUMP || r==TANK) return 32;
    if(r==FAN || r==SAW || r==HEATER || r==STEAM_ENGINE || r==BOILER || r==MOTOR || r==PRESS || r==FURNACE || r==BENCH || r==BUILDER) return 33;
    if(IsMachine(r) && r!=GLASS) return 31;
    if(IsEgg(r)) return r<=VAMPIRE_EGG?61:62;
    if(r==FILTER_LIST || r==DEPOT || r==BELT || r==FUNNEL || r==CHEST) return 34;
    if(r==WOOD || r==PLANK || r==DOOR || (r>=JOINERY0 && r<=JOINERY9)) return 12;
    if(r==IRON_BLOCK || r==TITANIUM_BLOCK) return 14;
    if(r==STONE || r==MASONRY || (r>=PILLAR0 && r<=PILLAR9) || (r>=ASHLAR && r<=ROSETTE)) return 11;
    if(r==COAL || r==COPPER || (r>=IRON && r<=GOLD_ORE)) return 41;
    if(r==SAPLING || r==KELP || r==CACTUS || r==NEEDLES || CavePart(r)) return 42;
    if(r==GRASS || r==DIRT || r==SNOW || r==SAND || r==GRAVEL) return 43;
    if(r==RAW_FISH || r==COOKED_FISH || id==53 || id==54 || r==DRIED_KELP) return 52;
    if(r==AIR || r==FLINT || r==LUMP || r==COPPER_PLATE || r==IRON_PLATE) return 51;
    return 13;
}

// Twelve-pixel glyphs use the same copper, enamel and timber palette as the world.
static void CategoryIcon(int index,float x,float y)
{
    if(index==6){
        DrawEllipse(ox+x*unit,oy+y*unit,9*unit,12*unit,paper);
        DrawCircle(ox+(x-3)*unit,oy+(y-3)*unit,3*unit,DARKGREEN);
        DrawCircle(ox+(x+3)*unit,oy+(y+4)*unit,2*unit,DARKGREEN);
        return;
    }
    static const char *art[6][12]={
        {"............",".1111..3333.",".1222..3444.",".1222..3444.",".1222..3444.","............",
         "............",".5555..7777.",".5666..7888.",".5666..7888.",".5666..7888.","............"},
        {".....33.....","...333333...",".3366633333.","366333336666","663333666666","866666666668",
         "288866688882","287278878882","287877228882","288278888772","..28888882..","....2222...."},
        {"...........5",".........551","........5514",".......5514.","..2...5514..","..22.5514...",
         "...22514....","....224.....","...77222....","..77...2....",".27.........","22.........."},
        {"....7777....","....7227....",".27.7227.72.",".7222222227.","77222..22277","7222....2227",
         "7222....2227","77222..22277",".7222222227.",".27.7227.72.","....7227....","....7777...."},
        {"..........3.","......33336.","....3335336.","...33535366.","..335335366.","..33335366..",
         "..33553666..","..3353666...","...53666....","..366.......",".36.........","66.........."},
        {"............","...777777...",".7722222277.","722222222227","788888888887","722225522227",
         "755555555557","788885588887","728888888827","728888888827",".7777777777.","............"}};
    static const Color colors[]={{112,229,217,255},{51,154,153,255},{170,220,91,255},{112,131,170,255},
        {255,241,195,255},{78,148,83,255},{249,186,78,255},{167,91,52,255}};
    float k=fmaxf(1,roundf(2*unit));
    float left=roundf(ox+x*unit-6*k),top=roundf(oy+y*unit-6*k);
    for(int j=0;j<12;j++) for(int i=0;i<12;i++){
        char pixel=art[index][j][i];
        if(pixel!='.') DrawRectangle(left+i*k,top+j*k,k,k,colors[pixel-'1']);
    }
}

typedef struct { int icon,first,last; const char *title; } CatalogFamily;
static const CatalogFamily families[]={
    {DYE0,DYE0,DYE5,"Boya tozları"}, {WOOL,FLEECE0,FLEECE5,"Yünler"},
    {BED,QUILT0,QUILT5,"Yataklar"}, {BLOOM0,BLOOM0,BLOOM11,"Çiçekler"},
    {PILLAR0,PILLAR0,PILLAR9,"Taş işçiliği"}, {JOINERY0,JOINERY0,JOINERY9,"Ahşap işçiliği"}
};

static const CatalogFamily *Family(int role)
{
    for(unsigned i=0;i<sizeof families/sizeof *families;i++){
        const CatalogFamily *group=&families[i];
        if(role==group->icon || (role>=group->first && role<=group->last)) return group;
    }
    return NULL;
}

void SelectTemplate(Inventory *a,const BlockFactory *f,int id,bool right)
{
    const CatalogFamily *group=Family(f->byId[id].role);
    if(!a->family && group && !a->hand.count){a->family=group->icon;return;}
    ClickCatalog(a,id,right);
    a->family=0;
}

static void FamilyPanel(RelayGame *g,const CatalogFamily *group,bool draw,bool right)
{
    Inventory *a=&g->inventory;
    const BlockFactory *f=&g->terrain.blocks;
    bool back=Over(368,124,94,44);
    int extra=group->first!=group->icon;
    int count=group->last-group->first+1+extra;
    if(draw){
        Rect(368,124,94,44,back?(Color){63,85,76,255}:(Color){36,51,50,255});
        Label("<  Geri",381,135,18,gold);
        Label(group->title,480,134,20,paper);
        Label(TextFormat("%d seçenek",count),875,137,16,dim);
        Label("Geri dönmek için Backspace",370,493,16,dim);
    }else if(back){a->family=0;return;}
    for(int i=0;i<count;i++){
        int id=f->id[i?group->first+i-extra:group->icon];
        float x=368+205*(i%3),y=184+71*(i/3);
        bool hot=Over(x,y,197,64);
        if(draw){
            Rect(x,y,197,64,hot?(Color){42,87,78,255}:(Color){36,48,48,255});
            Cell(g,x+5,y+5,54,ItemStack(id,1));
            const char *name=ItemName(f,id);
            float size=16;
            while(size>10 && MeasureTextEx(face,name,size,.38f).x>128) size--;
            Label(name,x+64,y+30-size*.5f,size,hot?gold:paper);
            if(hot) Rect(x,y+62,197,2,gold);
        }else if(hot){SelectTemplate(a,f,id,right);return;}
    }
}

static int CatalogOrder(const BlockFactory *f,int id)
{
    const CatalogFamily *group=Family(f->byId[id].role);
    return group?(int)(group-families):CatalogGroup(f,id);
}

static void CatalogGrid(RelayGame *g,bool draw,bool right)
{
    static const char *tabs[]={"Tümü","Bloklar","Ekipman","Teknoloji","Doğa","Diğer","Moblar"};
    static const char *sub[][5]={{"Tümü"},{"Tümü","Taş","Ahşap","Dekor","Metal"},
        {"Tümü","Aletler","Zırh"},{"Tümü","Mekanik","Sıvılar","Üretim","Taşıma"},
        {"Tümü","Cevher","Bitkiler","Arazi"},{"Tümü","Malzeme","Yiyecek"},{"Tümü","Yaratıklar","Hayvanlar"}};
    Inventory *a=&g->inventory;
    Items *bag=&g->items;
    const BlockFactory *f=&g->terrain.blocks;
    const Color active={42,87,78,255},over={63,76,73,255},idle={34,45,46,255};
    if(draw){
        Rect(351,73,1,453,(Color){67,81,78,255});
        int used=0;
        for(int i=0;i<CAPACITY;i++){
            Vector2 q=Slot(i);
            Cell(g,q.x,q.y,i<SLOTS?44:50,bag->slots[i]);
            if(i>=SLOTS && bag->slots[i].count) used++;
        }
        Label("Çanta",22,75,19,paper);
        Label(TextFormat("%d / 23",used),274,78,15,dim);
        Label("Hızlı erişim",22,365,18,paper);
        Rect(22+bag->selected*45,447,44,3,gold);
        if(a->hand.count){
            Rect(22,478,313,48,Over(22,478,313,48)?(Color){124,56,43,255}:idle);
            Label("Eldekini sil",38,491,16,(Color){255,165,135,255});
            Label(ItemName(f,a->hand.id),135,491,15,paper);
        }else{
            Label("Sol tık   Bir tane al",22,479,16,dim);
            Label("Sağ tık   Tam yığın al",22,504,16,dim);
        }
    }
    for(int i=0;i<7;i++){
        float x=368+87*i;
        bool on=i==a->category,hot=Over(x,69,85,48);
        if(draw){
            Rect(x,69,85,48,on?active:hot?over:idle);
            CategoryIcon(i,x+15,93);
            Label(tabs[i],x+29,84,13,on?paper:dim);
            if(on) Rect(x,115,85,2,gold);
        }else if(hot){
            a->category=i;
            a->family=a->filter=a->page=0;
            return;
        }
    }
    const CatalogFamily *open=Family(a->family);
    if(open){FamilyPanel(g,open,draw,right);return;}
    if(!a->category && draw){
        Label("Tüm eşyalar",369,133,17,paper);
        Label("+   Seçenekleri aç",831,134,15,gold);
    }
    if(a->category) for(int i=0;i<5 && sub[a->category][i];i++){
        const char *title=sub[a->category][i];
        float x=369+104*i;
        bool on=i==a->filter,hot=Over(x,121,101,44);
        if(draw){
            if(hot) Rect(x,124,101,37,idle);
            Label(title,x+9,133,16,on?gold:dim);
            if(on) Rect(x+9,158,MeasureTextEx(face,title,16,.38f).x,2,gold);
        }else if(hot){
            a->filter=i;
            a->page=0;
            return;
        }
    }
    int list[256],count=0;
    for(int id=1;id<256;id++){
        if(!CatalogItem(f,id)) continue;
        int role=f->byId[id].role;
        const CatalogFamily *family=Family(role);
        if(family && family->icon!=role) continue;
        int group=CatalogGroup(f,id);
        if(a->category && group/10!=a->category) continue;
        if(a->filter && group%10!=a->filter) continue;
        list[count++]=id;
    }
    // Stable material groups keep the pillar, stonework and joinery sets together.
    for(int i=1;i<count;i++){
        int value=list[i],group=CatalogOrder(f,value),j=i;
        while(j && CatalogOrder(f,list[j-1])>group){list[j]=list[j-1];j--;}
        list[j]=value;
    }
    enum { COLS=13, PER_PAGE=COLS*6 };
    int pages=(count+PER_PAGE-1)/PER_PAGE;
    if(pages<1) pages=1;
    if(!draw && pages>1){
        if(Over(810,480,48,46)) a->page--;
        if(Over(928,480,48,46)) a->page++;
    }
    a->page=Clamp(a->page,0,pages-1);
    for(int i=0;i<PER_PAGE && i+PER_PAGE*a->page<count;i++){
        float x=368+47*(i%COLS),y=171+47*(i/COLS);
        int id=list[i+PER_PAGE*a->page];
        if(draw){
            Cell(g,x,y,44,ItemStack(id,1));
            if(Family(f->byId[id].role)){
                Rect(x+28,y+28,16,16,(Color){24,43,40,255});
                Rect(x+31,y+35,10,2,gold);
                Rect(x+35,y+31,2,10,gold);
            }
            if(a->hand.count && Over(x,y,44,44)) Rect(x,y,44,44,(Color){215,65,43,155});
        }else if(Over(x,y,44,44)){SelectTemplate(a,f,id,right);return;}
    }
    if(draw){
        Label(TextFormat("%d yuva",count),369,492,16,gold);
        if(!count) Label("Bu kategoride eşya yok.",369,182,17,dim);
        if(pages>1){
            Label("Tekerlek veya ok tuşları",468,492,16,dim);
            for(int k=0;k<2;k++){
                float x=810+k*118;
                bool can=k?a->page+1<pages:a->page>0;
                Rect(x,480,48,46,can && Over(x,480,48,46)?active:idle);
                Label(k?">":"<",x+16,487,22,can?paper:(Color){112,122,118,255});
            }
            Label(TextFormat("%d / %d",a->page+1,pages),875,492,16,paper);
        }else if(a->category==3){
            Label("Kazan + su + ısı + buhar motoru",468,492,16,dim);
        }
    }
}

static int Design(const BlockFactory *f,int material,int option)
{
    if((unsigned)option>=15) return 0;
    if(option>=10) return material==f->id[STONE]?f->id[ASHLAR+option-10]:0;
    if(material==f->id[STONE]) return f->id[PILLAR0+option];
    if(material==f->id[PLANK]) return f->id[JOINERY0+option];
    return 0;
}

bool BuildChoice(Items *it,Stack *input,const BlockFactory *f,int option)
{
    int id=Design(f,input->id,option);
    if(!id || !input->count || Collect(it,id,1)) return false;
    if(!--input->count) input->id=0;
    return true;
}

// Slot zero already participates in autosave and is returned on close.
static void DesignPanel(RelayGame *g,bool draw,bool right)
{
    Inventory *a=&g->inventory;
    const BlockFactory *f=&g->terrain.blocks;
    Stack *input=&a->grid[0];
    if(draw){
        Label("Malzeme",355,73,18,gold);
        Cell(g,355,102,62,*input);
        Label("Taş veya tahta yerleştir",436,105,19,paper);
        Label("1 malzeme karşılığında 1 parça",436,133,16,dim);
        Label(input->id==f->id[STONE]?"Taş sütunlar ve yapı taşları":input->id==f->id[PLANK]?"Ahşap dekorlar":"Tasarımlar",355,186,19,gold);
    }else if(Over(355,102,62,62)){
        if(!a->hand.count || Design(f,a->hand.id,0)) MoveStack(&a->hand,input,right);
        return;
    }
    int count=input->id==f->id[STONE]?15:10;
    float size=count==15?56:76;
    for(int i=0;i<count;i++){
        int id=Design(f,input->id,i);
        float x=355+i%5*86,y=213+i/5*(size+5);
        if(draw) Cell(g,x,y,size,ItemStack(id,!!id));
        else if(id && Over(x,y,size,size)){
            a->designNotice=BuildChoice(&g->items,input,f,i)?1.3f:-2.5f;
            return;
        }
    }
    if(draw){
        const char *msg=a->designNotice<0?"Çanta dolu. Malzeme harcanmadı.":a->designNotice>0?
            "Parça çantaya eklendi.":"Bir tasarıma tıkla. Ürün çantana eklenir.";
        Label(msg,355,399,16,a->designNotice<0?(Color){255,160,127,255}:a->designNotice>0?gold:dim);
    }
}

void UpdateInventory(RelayGame *g)
{
    Inventory *a=&g->inventory;
    Items *it=&g->items;
    const BlockFactory *f=&g->terrain.blocks;
    Layout(a,CatalogOpen(g));
    if(wide){
        if(a->family && IsKeyPressed(KEY_BACKSPACE)) a->family=0;
        if(!a->family) a->page-=(int)GetMouseWheelMove();
        if(!a->family && (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_PAGE_DOWN))) a->page++;
        if(!a->family && (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_PAGE_UP))) a->page--;
        for(int i=0;i<7;i++) if(IsKeyPressed(KEY_ONE+i)){
            a->category=i; a->family=a->filter=a->page=0;
        }
    }
    if(it->builder){
        float dt=GetFrameTime();
        a->designNotice+=Clamp(-a->designNotice,-dt,dt);
    }else a->designNotice=0;
    bool press=IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    bool right=IsMouseButtonPressed(MOUSE_RIGHT_BUTTON);
    if(it->editingFilter){
        Stack *list=it->slots+it->selected;
        if(list->id!=f->id[FILTER_LIST] || !list->count){ it->editingFilter=false; return; }
        if(!press && !right) return;
        for(int i=0;i<FILTER_SIZE;i++) if(Over(354+78*(i%5),122+76*(i/5),65,65)){
            list->allow[i]=0;
            return;
        }
        int slot=UnderSlot();
        if(slot<0 || !it->slots[slot].count) return;
        int id=it->slots[slot].id;
        if(id==f->id[FILTER_LIST] || memchr(list->allow,id,FILTER_SIZE)) return;
        for(int i=0;i<FILTER_SIZE;i++) if(!list->allow[i]){ list->allow[i]=id; return; }
        return;
    }
    if(!it->editingFilter && !it->builder && !it->active && !it->chest && press && Over(24,12,g->player.creative?370:250,40)){
        StowInventory(g);
        a->crafting=g->player.creative && cursor.x>=278;
        a->gear=!a->crafting && cursor.x>=144 && !a->hand.count;
    }else if(a->gear){
        for(int i=0;i<CAPACITY;i++){
            int src=Candidate(it,i);
            if(src<0) break;
            if(press && Over(24+45*(i%6),114+45*(i/6),42,42)){ Wear(it,src); break; }
        }
        if(IsMouseButtonDown(MOUSE_LEFT_BUTTON) && Over(330,65,355,360))
            a->angle+=GetMouseDelta().x*.012f;
        for(int i=0;i<4;i++) if((right||press) && Over(703,99+76*i,69,68)) TakeOff(it,i);
    }else if(press || right){
        int slot=UnderSlot();
        if(slot>=0){
            if(!a->hand.count && press) a->origin=slot;
            MoveStack(&a->hand,&it->slots[slot],right);
        }else if(it->builder){
            DesignPanel(g,false,right);
        }else if(it->chest){
            for(int i=0;i<CHEST_SLOTS;i++) if(Over(359+61*(i%6),103+53*(i/6),49,49)){
                if(!a->hand.count) a->origin=-1;
                MoveStack(&a->hand,&it->chest->storage[i],right);
                break;
            }
        }else if(it->active){
            Kiln *k=it->active;
            Stack *bins[]={&k->input,&k->fuel,&k->output};
            for(int i=0;i<3;i++){
                if(!Over(i==2?659:404,i==0?122:i==1?254:184,70,70)) continue;
                Stack *bin=bins[i];
                int old=bin->id;
                if(!a->hand.count) a->origin=-1;
                if(i==2){
                    if(press && (!a->hand.count || a->hand.id==bin->id) && bin->count)
                        MoveStack(bin,&a->hand,false);
                }else if(!a->hand.count || (i?Fuel(f,a->hand.id):Smelt(f,a->hand.id)))
                    MoveStack(&a->hand,bin,right);
                if(i==0 && bin->id!=old) k->progress=0;
            }
        }else if(CatalogOpen(g)){
            if(press && Over(22,478,313,48)){
                a->hand=(Stack){0};
                a->origin=-1;
            }else CatalogGrid(g,false,right);
        }else{
            Vector2 at;
            for(int j=0;j<9;j++) if(GridCell(a,j,&at) && Over(at.x,at.y,68,68)){
                if(!a->hand.count) a->origin=-1;
                MoveStack(&a->hand,&a->grid[j],right);
            }
            if(press && Over(354,340,163,24)) StowInventory(g);
            if(press && Over(601,165,184,82)) MakeResult(a,f,true);
        }
    }
    g->player.carried=it->slots[it->selected].id;
    memcpy(g->player.armor,it->equipped,sizeof it->equipped);
}

static void Cell(RelayGame *g,float x,float y,float size,Stack item)
{
    bool hover=Over(x,y,size,size);
    Rect(x,y,size,size,hover?(Color){82,89,82,255}:(Color){46,52,51,252});
    ItemIcon(&g->landscape,&g->terrain.blocks,Box(x,y,size,size),item);
    if(hover && item.count) g->inventory.hover=item.id;
}
void DrawInspection(const RelayGame *g)
{
    int id=g->mining.inspected;
    if(!id) return;
    const BlockFactory *f=&g->terrain.blocks;
    int r=f->byId[id].role;
    if(IsBed(r)) r=BED;
    if(IsTable(r)) r=BENCH;
    if(r==DOOR_TOP) r=DOOR;
    if(r==STEAM_HEAD) r=STEAM_ENGINE;
    id=f->id[r];
    Texture2D tex=g->landscape.icons[id].texture;
    if(!tex.id) return;
    Font font=g->inventory.font;
    const char *name=ItemName(f,id);
    float scale=Clamp(GetScreenHeight()/640.f,.85f,1.4f);
    float width=MeasureTextEx(font,name,18*scale,.4f).x+73*scale;
    float y=(g->debug && GetScreenWidth()<1150)?78:12;
    Rectangle panel={(GetScreenWidth()-width)/2,y,width,50*scale};
    DrawRectangleRounded(panel,.24f,6,(Color){13,19,22,228});
    DrawRectangleRoundedLinesEx(panel,.24f,6,1,(Color){140,180,168,155});
    DrawTexturePro(tex,(Rectangle){0,0,112,-112},(Rectangle){panel.x+3*scale,y+2*scale,46*scale,46*scale},(Vector2){0},0,WHITE);
    DrawRectangleRec((Rectangle){panel.x+50*scale,y+11*scale,1,28*scale},(Color){97,127,120,180});
    DrawTextEx(font,name,(Vector2){panel.x+60*scale,y+15*scale},18*scale,.4f,(Color){242,237,220,255});
}

void DrawInventory(RelayGame *g)
{
    Inventory *a=&g->inventory;
    Items *it=&g->items;
    const BlockFactory *f=&g->terrain.blocks;
    Layout(a,CatalogOpen(g));
    a->hover=0;
    DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),Fade(BLACK,.48f));
    Rect(0,0,wide?1000:816,wide?550:448,(Color){20,28,29,253});
    bool creative=g->player.creative && !it->editingFilter && !it->builder && !it->active && !it->chest;
    Label(it->editingFilter?"Filtre listesi":it->builder?"Yapı tezgâhı":it->chest?"Sandık":it->active?"Fırın":creative?"Yaratıcı":"Envanter",24,15,22,
          a->gear || (creative && a->crafting)?dim:paper);
    if(creative) Label("Üretim",284,15,22,a->crafting?paper:dim);
    if(!it->editingFilter && !it->builder && !it->active && !it->chest) Label("Ekipman",145,15,22,a->gear?paper:dim);
    Label("TAB   Kapat",wide?884:700,19,16,dim);
    Rect(24,53,wide?952:768,1,(Color){65,72,70,255});
    Rect(a->gear?145:creative && a->crafting?284:24,51,85,2,gold);
    if(wide){
        CatalogGrid(g,true,false);
    }else if(a->gear){
        Label("Wearable gear",24,74,19,paper);
        int n=0;
        for(;n<CAPACITY;n++){
            int i=Candidate(it,n);
            if(i<0) break;
            Cell(g,24+45*(n%6),114+45*(n/6),42,it->slots[i]);
        }
        if(!n) Label("No armor in your bag.",24,122,16,dim);
        Label("Click armor to equip it.",24,374,16,dim);
        Label("Click equipped gear to remove it.",24,397,16,dim);
        Texture2D tex=a->preview.texture;
        DrawTexturePro(tex,(Rectangle){0,0,640,-640},Box(310,61,375,375),(Vector2){0},0,WHITE);
        const char *labels[]={"Head","Body","Legs","Feet"};
        for(int i=0;i<4;i++){
            Label(labels[i],710,81+i*76,14,dim);
            Cell(g,710,101+i*76,52,ItemStack(it->equipped[i],!!it->equipped[i]));
        }
    }else{
        Label("Çanta",24,70,19,paper);
        int used=0;
        for(int i=0;i<CAPACITY;i++){
            Vector2 q=Slot(i);
            Cell(g,q.x,q.y,i<SLOTS?38:44,it->slots[i]);
            if(i>=SLOTS && it->slots[i].count) used++;
        }

        Label(TextFormat("%d / 23",used),248,73,15,dim);
        Label("Hızlı erişim",24,316,18,paper);
        Rect(24+it->selected*41,391,38,2,gold);
        if(it->editingFilter){
            Stack list=it->slots[it->selected];
            int count=0;
            for(int i=0;i<FILTER_SIZE;i++){
                int id=list.allow[i];
                count+=!!id;
                Cell(g,354+78*(i%5),122+76*(i/5),65,ItemStack(id,!!id));
            }
            Label("İzin verilen eşyalar",354,78,21,paper);
            Label(TextFormat("%d / 10",count),676,80,18,gold);
            Label("Çantadan seç. Eşyan sende kalır.",354,289,18,paper);
            Label("Listeden çıkarmak için simgeye tıkla.",354,318,17,dim);
            Label(count==10?"Liste dolu. Önce bir simgeyi kaldır.":count?"Tab ile kapat, huniye sağ tıkla.":"Boş liste hiçbir eşyayı geçirmez.",354,365,17,gold);
        }else if(it->builder){
            DesignPanel(g,true,false);
        }else if(it->chest){
            int occupied=0;
            for(int i=0;i<CHEST_SLOTS;i++){
                Stack slot=it->chest->storage[i];
                Cell(g,359+61*(i%6),103+53*(i/6),49,slot);
                occupied+=slot.count!=0;
            }
            Label("Sandık",359,70,19,paper);
            Label(TextFormat("%d / %d",occupied,CHEST_SLOTS),664,73,15,dim);
            Label("Sol tık yığını taşır. Sağ tık tek parça koyar.",359,382,16,dim);
        }else if(it->active){
            Kiln *k=it->active;
            Label("Girdi",404,94,17,paper);
            Cell(g,404,122,70,k->input);
            Label("Yakıt",404,226,17,paper);
            Cell(g,404,254,70,k->fuel);
            Label("Ürün",659,156,17,paper);
            Cell(g,659,184,70,k->output);
            Rect(498,215,133,6,dim);
            Rect(498,215,133*k->progress/2,6,gold);
            Label(TextFormat("Isı  %d",k->heat),508,234,16,dim);
            Label("Üste cevher, et veya balık, alta yakıt koy.",367,353,16,paper);
            Label("Sol tık yığını taşır. Sağ tık tek parça koyar.",367,381,16,dim);
        }else{
        Label(a->near?"Çalışma masası   3 x 3":"Elde üretim   2 x 2",354,70,19,paper);
        Vector2 at;
        for(int j=0;j<9;j++) if(GridCell(a,j,&at)) Cell(g,at.x,at.y,68,a->grid[j]);
        if(!a->near) Label("4 tahta ile çalışma masası yap.",354,304,16,dim);
        else {
            Label("Metal blok",601,277,16,gold);
            Label("9 demir veya 9 titanyum",601,302,15,paper);
            Label("külçesini diz.",601,322,15,paper);
        }
        Label("Malzemeleri geri al",354,341,15,Over(354,340,163,24)?paper:dim);
        int r=GridRecipe(a,f);
        if(r>=0){
            const Recipe *recipe=&recipes[r];
            int out=Product(f,recipe);
            bool can=MakeResult(a,f,false);
            Rect(601,165,184,82,can?(Color){92,85,60,255}:(Color){47,50,49,255});
            ItemIcon(&g->landscape,f,Box(604,182,48,48),ItemStack(out,recipe->amount));
            Label(out==f->id[BENCH]?"Çalışma masası":ItemName(f,out),655,177,15,paper);
            Label(can?"Üret":recipe->bench&&!a->near?"Masa gerekli":"Elini boşalt",655,203,14,can?gold:dim);
        }else Label("Malzemeleri diz",614,190,16,dim);
        Label("Sol tık yığını taşır. Sağ tık tek parça koyar.",24,412,15,dim);
        if(a->hand.count) Label(ItemName(f,a->hand.id),514,412,15,gold);
        }
    }
    if(a->hand.count){
        ItemIcon(&g->landscape,f,Box(cursor.x-20,cursor.y-20,42,42),a->hand);
        if(wide && a->hover && cursor.x>=368){
            float x=fminf(cursor.x+10,902);
            Rect(x,cursor.y-48,94,25,(Color){134,44,36,255});
            Label("Yığını sil",x+12,cursor.y-45,16,paper);
        }
    }
    else if(a->hover){
        const CatalogFamily *group=wide && cursor.x>=368 && !a->family?Family(f->byId[a->hover].role):NULL;
        const char *name=group?group->title:ItemName(f,a->hover);
        float w=MeasureTextEx(face,name,16,.38f).x+18;
        float x=fminf(cursor.x+9,(wide?994:810)-w);
        Rect(x,cursor.y-31,w,26,(Color){8,12,11,253});
        Label(name,x+8,cursor.y-28,16,paper);
    }
}
