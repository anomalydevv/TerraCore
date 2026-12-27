#version 330
uniform vec4 colDiffuse;
uniform vec3 keyLight;
in vec3 normal,local;
out vec4 finalColor;
void main(){
    vec3 n=normalize(normal);
    float ndl=dot(n,normalize(keyLight));
    float slope=.5+.5*n.y;
    float ambient=.29+.23*slope+.13*smoothstep(-.18,.08,local.y);
    vec3 p=fract(floor(local*178.)*vec3(.1031,.103,.0973));
    p+=dot(p,p.yzx+33.33);
    float grit=fract((p.x+p.y)*p.z)-.5;
    float grain=1.+grit*(.045+.13*(1.-smoothstep(.006,.025,length(fwidth(local)))));
    vec3 base=colDiffuse.rgb*grain*(ambient+.54*max(0.,ndl));
    finalColor=vec4(base+sqrt(colDiffuse.rgb)*.065*pow(max(0.,ndl),6.),1.);
}
