#include "ui/inventory.h"
#include "world/home.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int id; char key[64]; } Entry;

static void Key(char *out,const char *name)
{
    while(*name){
        unsigned char c=*name++;
        *out++=c==' '?'_':tolower(c);
    }
    *out=0;
}

static int Catalog(const BlockFactory *f,Entry list[256],const char *prefix)
{
    int count=0;
    // Prefer the two interactive items. Omit auxiliary halves of furniture.
    for(int i=-2;i<256;i++){
        int id=i==-2?f->id[TNT]:i==-1?f->id[LIGHTER]:i;
        if(i>=0 && (id==f->id[TNT] || id==f->id[LIGHTER])) continue;
        if(!CatalogItem(f,id)) continue;
        const char *name=ItemName(f,id);
        Entry e={.id=id};
        Key(e.key,name);
        if(!strncmp(e.key,prefix,strlen(prefix))) list[count++]=e;
    }
    return count;
}

static const char *Alias(const char *key)
{
    if(!strcmp(key,"cakmak") || !strcmp(key,"çakmak")) return "lighter";
    if(!strcmp(key,"mesale") || !strcmp(key,"meşale")) return "torch";
    if(!strcmp(key,"komur") || !strcmp(key,"kömür")) return "coal";
    if(!strcmp(key,"cakmak_tasi") || !strcmp(key,"çakmak_taşı")) return "flint";
    if(!strcmp(key,"kova")) return "bucket";
    if(!strcmp(key,"su_kovasi") || !strcmp(key,"su_kovası")) return "water_bucket";
    if(!strcmp(key,"pompa") || !strcmp(key,"su_pompasi") || !strcmp(key,"rotary_pump")) return "su_pompası";
    if(!strcmp(key,"testere") || !strcmp(key,"saw")) return "mekanik_testere";
    if(!strcmp(key,"fidan") || !strcmp(key,"sapling")) return "Çam_fidanı";
    if(!strcmp(key,"kum")) return "sand";
    if(!strcmp(key,"cakil") || !strcmp(key,"çakıl")) return "gravel";
    if(!strcmp(key,"kar")) return "snow";
    if(!strcmp(key,"cig_balik") || !strcmp(key,"çiğ_balık")) return "Çiğ_balık";
    if(!strcmp(key,"pismis_balik")) return "pişmiş_balık";
    if(!strcmp(key,"grass")) return "grass_block";
    if(!strcmp(key,"wood")) return "pine_trunk";
    return key;
}

static int Suggestions(const RelayGame *g,Entry list[256])
{
    const char *s=g->chat.line;
    if(strncmp(s,"!give",5) || (s[5] && s[5]!=' ')) return 0;
    s+=5;
    while(*s==' ') s++;
    if(strchr(s,' ') || strlen(s)>=64) return 0;
    char prefix[64];
    Key(prefix,s);
    return Catalog(&g->terrain.blocks,list,Alias(prefix));
}

bool CompleteChat(RelayGame *g)
{
    Chat *c=&g->chat;
    if(c->line[0]=='!' && c->line[1]){
        const char *commands[]={"!build home1","!rain auto","!rain 0","!rain 1","!rain 2","!rain 3","!regen","!cave","!clear","!mode ","!mode 0","!mode 1","!fly ","!fly on","!fly off","!gece","!gunduz"};
        for(unsigned i=0;i<sizeof commands/sizeof commands[0];i++) if(!strncmp(commands[i],c->line,strlen(c->line))){
            strcpy(c->line,commands[i]);
            return true;
        }
    }
    if(strlen(c->line)<5 && !strncmp("!give",c->line,strlen(c->line))){
        strcpy(c->line,"!give ");
        return true;
    }
    Entry list[256];
    int n=Suggestions(g,list);
    if(!n) return false;
    snprintf(c->line,sizeof c->line,"!give %s ",list[c->selected%n].key);
    c->selected=0;
    return true;
}

static bool Reply(Chat *c,const char *text,bool ok)
{
    memmove(c->history+1,c->history,4*sizeof c->history[0]);
    snprintf(c->history[0],sizeof c->history[0],"%s",text);
    c->ttl=5;
    if(ok){
        strcpy(c->last,c->line);
        c->line[0]=0;
    }
    return ok;
}

bool SubmitChat(RelayGame *g)
{
    Chat *c=&g->chat;
    if(!*c->line) return true;
    if(c->line[0]!='!') return Reply(c,TextFormat("Sen  %s",c->line),true);
    char cmd[16],name[64],number[32]="1",extra;
    int fields=sscanf(c->line,"%15s %63s %31s %c",cmd,name,number,&extra);
    if(fields>0 && !strcmp(cmd,"!rain")){
        if(fields!=2 || (strcmp(name,"auto") && (strlen(name)!=1 || !strchr("0123",name[0]))))
            return Reply(c,"!rain auto / 0 / 1 / 2 / 3",false);
        g->weather.manual=!strcmp(name,"auto")?0:1+name[0]-'0';
        g->weather.duration=0;
        return Reply(c,"Hava ayarlandı",true);
    }
    if(fields>0 && !strcmp(cmd,"!build")){
        if(fields!=2 || strcmp(name,"home1")) return Reply(c,"Kullanım   !build home1",false);
        BlockPos door;
        if(!BuildHome(g,&door)) return Reply(c,"Yakında uygun 13 × 13 kuru arazi yok. Açık alanda dene.",false);
        return Reply(c,TextFormat("Ev hazır   Kapı X %d  Y %d  Z %d",door.x+g->terrain.ox,door.y,door.z+g->terrain.oz),true);
    }
    if(fields>0 && !strcmp(cmd,"!mode")){
        if(fields!=2 || (strcmp(name,"0") && strcmp(name,"1")))
            return Reply(c,"Kullanım   !mode 0  /  !mode 1",false);
        Player *p=&g->player;
        p->creative=name[0]=='1';
        if(!p->creative && p->flying) SetFlight(p,false);
        p->flightTap=0;
        g->inventory.gear=g->inventory.crafting=false;
        g->mining.elapsed=0;
        g->landscape.target=(Vector4){0};
        return Reply(c,p->creative?"Yaratıcı mod   Tab  Eşyalar    2x Space  Uçuş":"Hayatta kalma modu",true);
    }
    if(fields>0 && !strcmp(cmd,"!fly")){
        if(fields!=2 || (strcmp(name,"on") && strcmp(name,"off")))
            return Reply(c,"Kullanım   !fly on / !fly off",false);
        SetFlight(&g->player,!strcmp(name,"on"));
        return Reply(c,g->player.flying?"Uçuş açık   Space yüksel   Ctrl alçal   Shift hızlan":"Uçuş kapalı",true);
    }
    if(fields==1 && (!strcmp(cmd,"!gece") || !strcmp(cmd,"!gunduz"))){
        bool dark=!strcmp(cmd,"!gece");
        g->life.clock=dark?.75f:.25f;
        if(dark) g->life.night.arrival=.5f;
        return Reply(c,dark?"Gece başladı. Kılıçla sağ tık savunur.":"Gün ışığı geri geldi.",true);
    }
    if(fields==1 && !strcmp(cmd,"!cave")){
        const Terrain *t=&g->terrain;
        int best=0,bx=0,by=0,bz=0;
        // Look for a dry landing, headroom and a long view into the chamber.
        for(int x=10;x<SIDE-10;x++) for(int z=16;z<SIDE-10;z++)
        for(int y=2;y<=14;y++){
            if(t->cells[x][z][y]!=t->blocks.id[GLOWCAP] || t->water[x][z][y] ||
               !t->cells[x][z][y-1] || t->cells[x][z][y+1]) continue;
            int score=0;
            for(int j=2;j<14 && !t->cells[x][z][y+j];j++) score++;
            for(int i=-4;i<=4;i+=2) for(int j=1;j<=15;j++){
                int id=t->cells[x+i][z-j][y+1];
                if(id && !CavePart(t->blocks.byId[id].role)) break;
                score+=1+(t->cells[x+i][z-j][y]==t->blocks.id[GLOWCAP]?6:0);
            }
            if(score>best){best=score;bx=x;by=y;bz=z;}
        }
        if(!best) return Reply(c,"Yakında aydınlık mağara bulunamadı.",false);
        if(g->player.creative){
            if(g->landscape.material.maps) FlushEdits(&g->landscape,t);
            g->player.position=(Vector3){(bx+.5f)*BLOCK,by*BLOCK,(bz+.5f)*BLOCK};
            g->player.verticalSpeed=g->player.climb=g->player.swimWeight=0;
            g->player.yaw=g->player.heading=0;
            g->view.pitch=0;
            g->mining.elapsed=0;
        }
        return Reply(c,TextFormat("Mağara   XYZ   %d   %d   %d",bx+t->ox,by,bz+t->oz),true);
    }
    if(fields==1 && !strcmp(cmd,"!regen")){
        if(!RegenerateWorld(g)) return Reply(c,"Dünya yenilenemedi. Mevcut dünya korundu.",false);
        return Reply(c,TextFormat("Yeni dünya hazır. Tohum %u",g->terrain.seed),true);
    }
    if(fields==1 && !strcmp(cmd,"!clear")){
        g->items.offhand=(Stack){0};g->player.leftItem=0;
        memset(g->items.slots,0,sizeof g->items.slots);
        memset(g->items.equipped,0,sizeof g->items.equipped);
        memset(g->player.armor,0,sizeof g->player.armor);
        memset(g->inventory.grid,0,sizeof g->inventory.grid);
        g->inventory.hand=(Stack){0};
        g->inventory.origin=-1;
        g->player.carried=0;
        if(g->persistent && !AutosavePockets(g))
            return Reply(c,"Envanter temizlendi ancak diske kaydedilemedi.",false);
        return Reply(c,"Envanter ve kuşanılan eşyalar temizlendi.",true);
    }
    if((fields!=2 && fields!=3) || strcmp(cmd,"!give"))
        return Reply(c,"Kullanım   !give <eşya> [adet]",false);
    char key[64];
    Key(key,name);
    const char *query=Alias(key);
    Entry list[256];
    int n=Catalog(&g->terrain.blocks,list,""),id=0;
    for(int i=0;i<n;i++) if(!strcmp(list[i].key,query)){ id=list[i].id; break; }
    if(!id) return Reply(c,"Eşya bulunamadı. Tab ile listeden seç.",false);
    char *end;
    long amount=strtol(number,&end,10);
    if(*end || amount<1 || amount>STACK*CAPACITY)
        return Reply(c,TextFormat("Adet 1 ile %d arasında olmalı.",STACK*CAPACITY),false);
    int room=0;
    for(int i=0;i<CAPACITY;i++){
        Stack s=g->items.slots[i];
        if(!s.count || SameStack(s,ItemStack(id,1))) room+=STACK-s.count;
    }
    if(room<amount) return Reply(c,TextFormat("Yer yetersiz. En fazla %d adet alabilirsin.",room),false);
    Collect(&g->items,id,(int)amount);
    g->player.carried=g->items.slots[g->items.selected].id;
    return Reply(c,TextFormat("+ %ld   %s",amount,ItemName(&g->terrain.blocks,id)),true);
}

bool UpdateChat(RelayGame *g,float dt)
{
    Chat *c=&g->chat;
    c->ttl-=dt;
    bool enter=IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if(!c->open){
        if(!enter || g->inventory.open || g->life.sleep>0) return false;
        *c->line=0; c->selected=0; c->open=true;
        g->player.flightTap=0;
        SetExitKey(KEY_NULL);
        g->mining.elapsed=0; g->mining.preview=false; g->landscape.target=(Vector4){0};
        while(GetCharPressed()){}
        return true;
    }
    for(int ch;(ch=GetCharPressed());){
        int bytes;
        const char *s=CodepointToUTF8(ch,&bytes);
        size_t len=strlen(c->line);
        if(ch>=32 && ch<384 && len+bytes<sizeof c->line){
            memcpy(c->line+len,s,bytes);
            c->line[len+bytes]=0; c->selected=0;
        }
    }
    if((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && *c->line){
        int bytes;
        size_t len=strlen(c->line);
        GetCodepointPrevious(c->line+len,&bytes);
        c->line[len-bytes]=0; c->selected=0;
    }
    Entry options[256];
    int n=Suggestions(g,options);
    if(n && IsKeyPressed(KEY_DOWN)) c->selected=(c->selected+1)%n;
    if(IsKeyPressed(KEY_UP)){
        if(n) c->selected=(c->selected+n-1)%n;
        else if(!*c->line) strcpy(c->line,c->last);
    }
    if(IsKeyPressed(KEY_TAB)) CompleteChat(g);
    if(IsKeyPressed(KEY_ESCAPE) || (enter && SubmitChat(g))){
        c->open=false;
        SetExitKey(KEY_ESCAPE);
    }
    return true;
}

void DrawChat(const RelayGame *g)
{
    const Chat *c=&g->chat;
    if(!c->open && c->ttl<=0) return;
    Font font=g->inventory.font;
    int x=18,w=GetScreenWidth()-36;
    if(w>512) w=512;
    int y=GetScreenHeight()-142;
    Color bg={12,19,25,228},gold={255,202,114,255};
    if(c->open){
        DrawRectangle(x,y,w,38,bg);
        DrawRectangle(x,y,3,38,gold);
        const char *line=TextFormat(">  %s",c->line);
        float width=MeasureTextEx(font,line,19,.35f).x;
        float left=x+12-(width>w-30?width-w+30:0);
        BeginScissorMode(x+6,y,w-10,38);
        DrawTextEx(font,line,(Vector2){left,y+8},19,.35f,WHITE);
        if((int)(GetTime()*2)%2==0) DrawRectangle(left+width+2,y+9,2,20,gold);
        EndScissorMode();
        Entry list[256];
        int n=Suggestions(g,list);
        int rows=n<5?n:5;
        int first=c->selected>=rows?c->selected-rows+1:0;
        for(int i=rows-1;i>=0;i--){
            int k=first+i;
            y-=27;
            DrawRectangle(x,y,w,27,k==c->selected?(Color){61,77,83,248}:bg);
            ItemIcon(&g->landscape,&g->terrain.blocks,(Rectangle){x+7,y+1,24,24},ItemStack(list[k].id,1));
            DrawTextEx(font,list[k].key,(Vector2){x+39,y+4},17,.25f,k==c->selected?gold:WHITE);
            if(k==c->selected) DrawTextEx(font,TextFormat("Tab    %d / %d",k+1,n),(Vector2){x+w-105,y+5},15,.25f,gold);
        }
        y-=26;
        DrawRectangle(x,y,w,25,bg);
        DrawTextEx(font,n?"Yön tuşları   Seç     Tab   Tamamla     Enter   Gönder":"!mode 0/1     !give <eşya> [adet]     !regen     !clear     !fly on/off",(Vector2){x+11,y+4},15,.2f,gold);
    }
    for(int i=0;i<5 && c->history[i][0] && y>30;i++){
        y-=25;
        BeginScissorMode(x,y,w,24);
        DrawRectangle(x,y,w,24,bg);
        DrawTextEx(font,c->history[i],(Vector2){x+10,y+3},17,.2f,WHITE);
        EndScissorMode();
    }
}
