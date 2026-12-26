#version 330
in vec3 vertexPosition;
in vec4 vertexColor;
uniform mat4 sunView, matModel;
void main(){
    if(vertexColor.a>.27 && vertexColor.a<.29){gl_Position=vec4(2.,2.,2.,1.);return;}
    gl_Position=sunView*matModel*vec4(vertexPosition,1.);
}
