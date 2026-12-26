#version 330
in vec3 world;
uniform vec3 eye,surface;
uniform vec4 joins;
uniform vec4 rootAge,shape;
out vec4 finalColor;

uniform sampler2D noiseMap;
uniform int samples;
float noise(vec3 p){
    vec3 i=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    vec2 uv=(i.xy+vec2(37,17)*i.z+u.xy+.5)/256.;
    vec2 pair=textureLod(noiseMap,uv,0.).rg;
    return mix(pair.r,pair.g,u.z);
}

void main(){
    vec3 box=shape.xyx;
    vec3 u=abs(surface.x)>.5?vec3(0,0,1):vec3(1,0,0);
    vec3 v=cross(u,surface);
    mat3 basis=transpose(mat3(u,surface,v));
    vec3 p=basis*(world-rootAge.xyz)/box;
    vec3 ray=normalize(basis*(world-eye)/box);
    vec3 edge=(vec3(.5, .5, .5)-sign(ray)*(p-vec3(0,.5,0)))/max(abs(ray),vec3(.00001));
    float lengthInside=min(edge.x,min(edge.y,edge.z));
    float dt=max(lengthInside,0.)/float(samples);
    float time=rootAge.w;
    float seed=shape.z;
    float strength=shape.w;
    vec3 rgb=vec3(0);
    float alpha=0.;
    for(int i=0;i<samples;i++){
        vec3 q=p+ray*((float(i)+.5)*dt);
        float y=q.y/max(.1,strength);
        if(y>=1.){if(ray.y>0.) break;continue;}
        vec2 foot=q.xz;
        vec2 warp=vec2(sin(time*6.-y*7.+seed),cos(time*4.-y*9.))*y*.095;
        vec2 drift=vec2(0.,v.y)*time*3.;
        vec3 flow=vec3((foot+warp)*5.+seed-drift,y*3.-time*(surface.y>0.?3.:1.3));
        float billow=noise(flow)*.59+noise(flow*2.24+vec3(0,0,-time*2.))*.29;
        billow+=(samples>=9?noise(flow*4.8+seed):.5)*.12;
        vec2 join=vec2(foot.x<0.?joins.x:joins.y,foot.y<0.?joins.z:joins.w);
        vec2 bridge=smoothstep(vec2(.0),vec2(.4),abs(foot))*join;
        vec2 joined=bridge*(1.-smoothstep(.23,.84,y));
        float r=length((foot+warp)*(1.-joined*.8));
        float radius=.455*mix(.38,1.,strength);
        float heat=.96-r/radius-y*.94+(billow-.48)*(.97+y*.85);
        // Smaller tongues share the main ember bed and curl in the updraft.
        vec2 cell=fract((foot+warp*.7)*6.+.5)-.5;
        float tongue=1.-length(cell)*1.9;
        heat+=tongue*(.16+.23*y)-.06;
        float bed=(1.-smoothstep(.0,.105,y))*(1.-smoothstep(.28,.46,length(foot*(1.-bridge))));
        heat=max(heat,bed*.74);
        float seam=max(bridge.x,bridge.y);
        float connected=.57-.87*y-1.6*length(foot*(1.-bridge));
        heat=mix(heat,connected,smoothstep(.8,1.,seam)*.55);
        float density=smoothstep(.015,.38,heat)*(1.-smoothstep(.67,1.,y));
        vec3 col=mix(vec3(1.,.085,.006),vec3(1.,.65,.048),smoothstep(.03,.33,heat));
        col=mix(col,vec3(1.,.98,.64),smoothstep(.22,.61,heat));
        float a=(1.-alpha)*(1.-exp(-density*dt*9.*strength));
        rgb+=a*col;
        alpha+=a;
        if(alpha>.99) break;
    }
    if(alpha<.006) discard;
    finalColor=vec4(rgb/alpha,alpha);
}
