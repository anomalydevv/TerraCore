#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
out vec3 coat;
out float emission;
uniform mat4 mvp,matModel;
out vec3 n;
void main(){
    emission=abs(vertexColor.a-.5)<.005 ? 1. : 0.;
    coat=dot(vertexColor.rgb,vec3(1.))>0.?vertexColor.rgb:vec3(1.);n=normalize(mat3(matModel)*vertexNormal);gl_Position=mvp*vec4(vertexPosition,1.);}
