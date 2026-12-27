#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp,matModel;
uniform float flame;
uniform vec3 eye;
out vec3 pos, face, lightData;
out vec2 uv;
flat out float topTile;
void main(){
    vec3 point=vertexPosition;
    if(vertexColor.a>.27 && vertexColor.a<.33){
        float fade=1.-smoothstep(32.,42.,length((matModel*vec4(point,1.)).xyz-eye));
        point.y-=vertexTexCoord.y*(1.-fade)*(.235+.035*mod(round(vertexColor.a*255.)-70.,3.)+.075*step(75.5,vertexColor.a*255.));
        point.x+=vertexTexCoord.y*fade*(flame-1.)*.076;
    }
    if(round(vertexColor.b*255.)==33.){
        float tip=smoothstep(.76,.91,fract(point.y*2.));
        point.x+=tip*(flame-1.)*.28;
        point.y+=tip*(flame-1.)*.48;
    }
    pos=(matModel*vec4(point,1.)).xyz;
    face=vertexNormal;
    uv=vertexTexCoord;
    topTile=round(vertexColor.a*255.);
    lightData=vertexColor.rgb;
    gl_Position=mvp*vec4(point,1.);
}
