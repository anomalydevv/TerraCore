#version 330
in vec3 vertexPosition,vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp,matModel;
uniform float phase;
out vec3 pigments,n,pos;
void main(){
    vec3 v=vertexPosition;
    float flex=smoothstep(.08,.55,-v.z);
    v.x+=sin(phase+v.z*5.)*(.012+.16*flex);
    n=normalize(mat3(matModel)*vertexNormal);
    pigments=vertexColor.rgb;
    pos=(matModel*vec4(v,1.)).xyz;
    gl_Position=mvp*vec4(v,1.);
}
