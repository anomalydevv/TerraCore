#include "inventory/items.h"
#include "raymath.h"
#include "rlgl.h"

// All geometry is in palm space. The same parts serve drops, hand and icon.
typedef struct { Vector3 center,light; Quaternion turn; float scale; } Frame;

static Vector3 World(const Frame *f,Vector3 p)
{
    return Vector3Add(f->center,Vector3RotateByQuaternion(Vector3Scale(p,f->scale),f->turn));
}

static void Facet(const Frame *f,Vector3 a,Vector3 b,Vector3 c,Color base,float polish)
{
    a=World(f,a); b=World(f,b); c=World(f,c);
    Vector3 normal=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
    float diffuse=.48f+.61f*fmaxf(0,Vector3DotProduct(normal,(Vector3){-.35f,.81f,.47f}));
    float spec=polish*(powf(fabsf(normal.x),18)+.85f*powf(fabsf(normal.x*.72f+normal.z*.69f),26));
    Color col={fminf(255,base.r*diffuse+spec)*f->light.x,fminf(255,base.g*diffuse+spec)*f->light.y,
               fminf(255,base.b*diffuse+spec)*f->light.z,255};
    rlColor4ub(col.r,col.g,col.b,255);
    rlVertex3f(a.x,a.y,a.z);rlVertex3f(b.x,b.y,b.z);rlVertex3f(c.x,c.y,c.z);
}

static void Band(const Frame *f,Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color color,float spec)
{
    Facet(f,a,b,c,color,spec);
    Facet(f,a,c,d,color,spec);
}

static void Rock(Frame f,bool flint)
{
    enum { N=15, ROWS=7 };
    Vector3 ring[ROWS][N];
    for(int j=0;j<ROWS;j++) for(int i=0;i<N;i++){
        float lat=(j-3)*.433f;
        float a=(i+.25f*(j%2))*2*PI/N;
        float grain=sinf(13*i+2*j)*.045f+sinf(5*a+lat)*.061f;
        float r=cosf(lat)*(1+grain);
        float y=sinf(lat)+.04f*cosf(7*i+j);
        float x=cosf(a)*r,z=sinf(a)*r;
        if(flint){
            float taper=.83f-.42f*y;
            ring[j][i]=(Vector3){.51f*x*taper+.21f*y,.83f*y,.33f*z*taper+.06f*sinf(3*a)};
        }else ring[j][i]=(Vector3){.53f*x-.12f*y,.60f*y,.48f*z};
    }
    for(int i=0;i<N;i++){
        int k=(i+1)%N;
        for(int j=0;j<ROWS-1;j++){
            float vein=sinf(i*16.71f+j*4.71f+3*sinf(i+j*.63f));
            int g=flint?98+23*vein:176+17*vein;
            Color base=flint?(Color){g-15,g,g+16,255}:(Color){g+17,g+5,g-15,255};
            if(flint && (j==0 || (i%5==1 && j<3) || (j==5 && i%3==1))) base=(Color){147,139,122,255};
            Band(&f,ring[j][i],ring[j+1][i],ring[j+1][k],ring[j][k],base,flint?125:14);
        }
        Color cap=flint?(Color){115,133,144,255}:(Color){193,175,148,255};
        Facet(&f,ring[0][i],ring[0][k],(Vector3){0,flint?-.84f:-.61f,0},cap,10);
        Facet(&f,ring[6][k],ring[6][i],(Vector3){flint?.24f:-.12f,flint?.91f:.61f,0},cap,24);
    }
}

static Vector3 Rim(float r,float y,float a){ return (Vector3){r*cosf(a),y,r*sinf(a)}; }

static void Pail(const Frame *f,int full)
{
    // Revolve the wall, folded lip, inner lining and raised foot.
    const Vector2 profile[]={{.51f,-.81f},{.55f,-.79f},{.55f,-.72f},{.53f,-.7f},
        {.69f,.25f},{.73f,.27f},{.73f,.34f},{.66f,.34f},{.5f,-.67f}};
    Color steel={151,166,174,255},edge={190,204,209,255},dark={80,95,109,255};
    for(int i=0;i<28;i++){
        float a=i*2*PI/28,b=(i+1)*2*PI/28;
        for(int j=0;j<8;j++){
            Vector2 l=profile[j],h=profile[j+1];
            Band(f,Rim(l.x,l.y,a),Rim(h.x,h.y,a),Rim(h.x,h.y,b),Rim(l.x,l.y,b),
                 j==7?dark:j==3?steel:edge,95);
        }
        Facet(f,Rim(.51f,-.81f,a),Rim(.51f,-.81f,b),(Vector3){0,-.81f,0},dark,0);
        float y=full?.2f:-.67f,r=full?.645f:.5f;
        if(!full) Facet(f,Rim(r,y,b),Rim(r,y,a),(Vector3){0,y,0},dark,20);
        else for(int m=0;m<6;m++){
            float inner=r*m/6,outer=r*(m+1)/6;
            float wave=.008f*sinf(11*inner),next=.008f*sinf(11*outer);
            float crest=powf(fmaxf(0,cosf(2*a+inner*5)),9);
            int shine=crest*54+12*sinf(11*inner+a);
            Color blue={33+shine,141+shine,174+shine,255};
            if(m==5) blue=(Color){60+shine,160+shine,185+shine,255};
            if(full==3) blue=(Color){23+shine,17+shine,32+shine,255};
            if(full==2) blue=(Color){255,73+shine*2,9,255};
            Band(f,Rim(outer,y+next,a),Rim(inner,y+wave,a),Rim(inner,y+wave,b),Rim(outer,y+next,b),blue,4);
        }
        float t=i*PI/28,u=(i+1)*PI/28;
        float width=i>=10 && i<18?.087f:.035f;
        for(int j=0;j<8;j++){
            float c=j*PI/4,d=(j+1)*PI/4;
            Vector3 v[4];
            for(int k=0;k<4;k++){
                float q=k<2?t:u,angle=k==0||k==3?c:d;
                v[k]=(Vector3){(.71f+width*cosf(angle))*cosf(q),.12f+(.82f+width*cosf(angle))*sinf(q),width*sinf(angle)};
            }
            Band(f,v[0],v[3],v[2],v[1],width>.05f?(Color){137,77,35,255}:steel,48);
        }
    }
}

static void Catch(const Frame *f,bool cooked)
{
    Color skin=cooked?(Color){219,127,49,255}:(Color){45,155,167,255};
    Color belly=cooked?(Color){255,190,92,255}:(Color){204,227,210,255};
    Color fins=cooked?(Color){124,58,31,255}:(Color){221,91,42,255};
    const float xs[]={-.76f,-.53f,-.23f,.23f,.57f,.81f,.9f},r[]={.08f,.16f,.29f,.34f,.28f,.16f,.01f};
    for(int i=0;i<6;i++) for(int k=0;k<10;k++){
        Vector3 q[4];
        for(int j=0;j<4;j++){
            int u=i+(j==1 || j==2);
            float a=(k+(j>=2))*PI*.2f;
            q[j]=(Vector3){xs[u],r[u]*cosf(a),.64f*r[u]*sinf(a)};
        }
        Band(f,q[0],q[3],q[2],q[1],k>=3 && k<7?belly:cooked && i%2?fins:skin,20);
    }
    for(int s=-1;s<=1;s+=2){
        Facet(f,(Vector3){-.66f,.02f,0},(Vector3){-1.07f,.36f*s,0},(Vector3){-1,.0f,0},fins,0);
        Facet(f,(Vector3){-.66f,.02f,0},(Vector3){-1,0,0},(Vector3){-1.07f,.36f*s,0},fins,0);
        for(int k=0;k<8;k++){
            float a=k*PI/4,b=a+s*PI/4;
            Facet(f,(Vector3){.575f,.092f,.19f*s},(Vector3){.575f+.059f*cosf(a),.092f+.059f*sinf(a),.184f*s},
                (Vector3){.575f+.059f*cosf(b),.092f+.059f*sinf(b),.184f*s},BLACK,12);
        }
    }
}

void DrawHandcraft(const Landscape *s,int role,Vector3 center,Quaternion rotation,float half)
{
    Frame f={center,{1,1,1},rotation,half};
    if(s->light.flicker>0) f.light=ObjectTint(&s->light,center);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_TRIANGLES);
    if(role==BUCKET || role==WATER_BUCKET || role==LAVA_BUCKET || role==OIL_PAIL) Pail(&f,role==OIL_PAIL?3:role==LAVA_BUCKET?2:role==WATER_BUCKET);
    else if(role==RAW_FISH || role==COOKED_FISH) Catch(&f,role==COOKED_FISH);
    else if(role==FLINT) Rock(f,true);
    else{
        Frame chip=f;
        chip.center=World(&f,(Vector3){-.38f,.09f,-.07f});
        f.center=World(&f,(Vector3){.39f,-.09f,.085f});
        Rock(chip,true);
        Rock(f,false);
    }
    rlEnd();
    rlSetTexture(0);
}
