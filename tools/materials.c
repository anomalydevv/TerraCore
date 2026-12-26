// Offline generation of tangent-space detail and metallic coverage.
#include "raylib.h"
#include "raymath.h"
static float Height(Color c) { return (.3f*c.r+.6f*c.g+.1f*c.b)/255; }
int main(void){
    Image img=LoadImage("assets/textures/albedo.png");
    if(!img.data) return 1;
    int w=img.width,h=img.height;
    Color *p=LoadImageColors(img);
    Image normal=GenImageColor(w,h,BLACK),metal=GenImageColor(w,h,BLACK);
    for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
        int i=y*w+x;
        float s=y<h/2 ? 1.5f : 2.7f;
        Vector3 n=Vector3Normalize((Vector3){s*(Height(p[i-1])-Height(p[i+1])),
            s*(Height(p[i-w])-Height(p[i+w])),1});
        ImageDrawPixel(&normal,x,y,(Color){128+127*n.x,128+127*n.y,128+127*n.z,255});
        if(x>w/2 && y>h/2){
            int m=Clamp((p[i].r-p[i].b-18)*4,0,255);
            ImageDrawPixel(&metal,x,y,(Color){m,m,m,255});
        }
    }
    ImageFormat(&metal,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    ImageFormat(&normal,PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    bool ok=ExportImage(normal,"assets/textures/normal.png") && ExportImage(metal,"assets/textures/metallic.png");
    UnloadImageColors(p);
    UnloadImage(img);
    UnloadImage(normal);
    UnloadImage(metal);
    return !ok;
}
