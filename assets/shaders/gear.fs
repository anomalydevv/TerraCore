#version 330
in vec3 n;
in vec3 coat;
in float emission;
uniform vec3 objectTint;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main(){
    float d=.45+.53*max(dot(normalize(n),normalize(vec3(-.6,.92,.55))),0.);
    finalColor=vec4(pow(colDiffuse.rgb*coat,vec3(.76))*d*objectTint+coat*emission*.83,1.);
}
