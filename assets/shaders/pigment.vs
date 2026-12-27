#version 330
in vec3 vertexPosition,vertexNormal;
uniform mat4 matModel,mvp;
out vec3 normal,local;
void main(){
    normal=mat3(matModel)*vertexNormal;
    local=vertexPosition;
    gl_Position=mvp*vec4(vertexPosition,1.);
}
