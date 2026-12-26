#version 330
in vec3 pigments,n,pos;
uniform vec4 colDiffuse;
uniform vec3 tint,eye;
out vec4 finalColor;
void main(){
    vec3 light=normalize(vec3(-.35,1.,.36)),view=normalize(eye-pos),normal=normalize(n);
    vec3 base=pigments.r*colDiffuse.rgb+pigments.g*vec3(1.,.51,.12)+pigments.b*vec3(.88,.97,1.);
    float flash=pow(max(dot(normal,normalize(light+view)),0.),32.);
    vec3 color=(base*(.67+.43*max(dot(light,normal),0.))+.45*flash)*tint;
    float dist=length(eye-pos);
    // Dither across the fog band so translucent water retains correct depth.
    float threshold=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))));
    if(smoothstep(14.,22.,dist)>threshold) discard;
    finalColor=vec4(mix(color,vec3(.015,.27,.34)*tint,smoothstep(2.,22.,dist)),1.);
}
