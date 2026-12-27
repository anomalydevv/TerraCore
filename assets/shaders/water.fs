#version 330
in vec3 pos;
in vec4 info;
in float sunlight;
uniform sampler2D waveNoise;
in vec2 world,ripple;
uniform vec3 sun;
uniform float time,day,clockTime;
uniform vec3 eye;
uniform float caveFog;
uniform int molten;
float hash21(vec2 p){
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float crustNoise(vec2 p){
    vec2 q=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash21(q),hash21(q+vec2(1,0)),f.x),
               mix(hash21(q+vec2(0,1)),hash21(q+vec2(1)),f.x),f.y);
}
vec3 lavaColor(){
    float t=time*.36;
    vec2 uv=info.a>.5?world:vec2(world.x+world.y,pos.y+t*.92);
    vec2 p=uv*3.6;
    p+=vec2(crustNoise(p*.81+t*.48),crustNoise(p*.73-t*.61))*1.35;
    float h=crustNoise(p+t*.27)+.36*crustNoise(p*2.7-t*.6)+.13*crustNoise(p*7.+t);
    float heat=1.-smoothstep(.03,.44,abs(h-.72));
    float fissure=1.-smoothstep(.02,.09,abs(h-.72));
    vec3 rock=mix(vec3(.085,.027,.023),vec3(.56,.072,.012),heat);
    vec3 color=mix(rock,vec3(1.,.36,.012),smoothstep(.32,.89,heat));
    return mix(color,vec3(1.,.91,.38),fissure*(.84+.13*sin(t*5.+p.x)));
}
out vec4 finalColor;
void main(){
    if(molten==1){
        finalColor=vec4(mix(lavaColor(),vec3(.018,.015,.016),caveFog*smoothstep(6.,24.,distance(eye,pos))*(.44+.56*smoothstep(24.,43.,distance(eye,pos)))),1.);
        return;
    }
    vec3 view=normalize(eye-pos);
    // Two advected layers of the existing filtered noise tile. The coarse
    // layer bends the fine crests so there is no regular checkerboard.
    float range=distance(eye,pos);
    vec2 swell=texture(waveNoise,(world*1.52+vec2(-.82,.34)*time)/256.).rg-.5;
    vec2 detail=texture(waveNoise,(world.yx*6.3+swell*1.6+vec2(.84,-1.43)*time)/256.).rg-.5;
    vec2 wave=ripple+.121*swell+.064*detail;
    vec3 n=normalize(vec3(wave.x,1.,wave.y));
    bool curtain=info.a<.5;
    if(curtain){
        vec3 side=normalize(cross(dFdx(pos),dFdy(pos)));
        n=normalize(side+.16*n);
    }
    float edge=1.-abs(dot(view,n));
    float fresnel=.024+.91*edge*edge*edge*edge*edge;
    vec3 reflected=reflect(-view,n);
    vec3 sky=mix(vec3(.83,.89,.94),vec3(.19,.49,.84),clamp(reflected.y*1.54,0.,1.));
    float depth=smoothstep(.08,.92,info.b);
    vec3 water=mix(vec3(.073,.56,.51),vec3(.009,.136,.246),depth);
    float fire=info.g*info.g;
    float ambient=.052+info.r*mix(.21,.84,day)+.14*sunlight;
    float facing=max(dot(reflected,sun),0.);
    float glint=exp2(340.*(facing-1.))*sunlight;
    vec3 color=mix(water*(1.+.16*swell.x),sky,fresnel)*(ambient+.53*fire);
    color+=vec3(1.,.82,.56)*glint*1.9+vec3(.52,.30,.10)*fire*(.5+wave.x*1.65);
    float foam=0.;
    if(curtain){
        float across=dot(world,vec2(1.05,.97));
        vec2 stream=vec2(across*9.,pos.y*1.52+time*3.9);
        vec2 threads=texture(waveNoise,(stream+vec2(swell.x*.7,0.))/256.).rg;
        float spray=texture(waveNoise,(stream*vec2(3.8,1.69)+threads)/256.).r;
        foam=smoothstep(.28,.94,.58*threads.x+.42*spray);
        color=mix(color,vec3(.33,.72,.77)*ambient,.30+.36*threads.y);
        color+=vec3(.07,.085,.09)*sunlight*threads.x;
    }else{
        float shore=1.-smoothstep(.12,.32,info.b);
        foam=shore*smoothstep(.17,.62,detail.x+swell.y+.8*wave.x);
        color+=sunlight*vec3(.12,.15,.12)*shore*smoothstep(.15,.46,detail.y);
        if(view.y<0.){
            float internal=1.-smoothstep(.58,.74,abs(dot(n,view)));
            color=mix(vec3(.48,.86,.93),vec3(.018,.23,.28),internal)*ambient;
        }
    }
    color=mix(color,vec3(.84,.97,.99)*ambient,.68*foam);
    float mist=smoothstep(23.,41.,length(eye.xz-pos.xz));
    vec3 haze=mix(vec3(.17,.25,.41),vec3(.82,.87,.89),day);
    if(view.y<0. && info.a>.5) haze=vec3(.014,.28,.35)*(.1+.9*day);
    haze=mix(haze,vec3(.014,.016,.018),caveFog);
    mist=mix(mist,smoothstep(3.,18.,range)*(1.-.62*smoothstep(.14,.91,max(info.g,info.r*day))*(1.-smoothstep(24.,43.,range))),caveFog);
    color=mix(color,haze,mist);
    float alpha=clamp(.22+.51*info.b+fresnel*.61+.24*glint+.35*foam,.29,.94);
    alpha*=1.-smoothstep(34.,43.,range);
    finalColor=vec4(color,mix(min(.29,alpha),alpha,smoothstep(.32,1.6,range)));
}
