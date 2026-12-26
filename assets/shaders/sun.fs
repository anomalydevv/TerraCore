#version 330
out vec4 finalColor;
void main(){
    float depth=gl_FragCoord.z*255.;
    finalColor=vec4(floor(depth)/255.,fract(depth),0.,1.);
}
