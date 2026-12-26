#version 330
in vec3 pos;
in vec4 info;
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
    vec2 p=world+ripple*.7;
    vec2 wave=ripple+.054*cos(p*vec2(5.,7.)+time*vec2(2.,-1.7))
                       +.026*sin(p.yx*14.+time*2.7);
    vec3 n=normalize(vec3(wave.x,1.,wave.y));
    if(info.a<.5) n=normalize(normalize(cross(dFdx(pos),dFdy(pos)))+.14*n);
    float edge=1.-abs(dot(view,n));
    float fresnel=.055+.79*edge*edge*edge*edge;
    vec3 reflected=reflect(-view,n);
    vec3 sky=mix(vec3(.8,.89,.95),vec3(.23,.53,.83),clamp(reflected.y*1.6,0.,1.));
    vec3 water=mix(vec3(.09,.56,.57),vec3(.015,.17,.29),smoothstep(0.,.85,info.b));
    vec3 color=mix(water,sky,fresnel);
    float glint=exp2(404.*(dot(reflected,sun)-1.));
    color+=vec3(1.,.86,.61)*glint*1.65;
    float ambient=.06+info.r*mix(.24,1.,day);
    float fire=info.g*info.g;
    color*=ambient+.64*fire;
    color+=vec3(.52,.32,.11)*fire*(.36+wave.x*2.);
    if(info.a<.5){
        float stripe=dot(world,vec2(1.23,.96));
        float flow=sin(47.*stripe+2.*sin(pos.y*7.+time*5.+stripe*9.));
        float trickle=sin(91.*stripe+pos.y*8.+time*10.);
        float streak=pow(max(0.,.52*flow+.48*trickle),3.);
        color+=vec3(.23,.47,.59)*(.25+streak)*(.12+ambient+fire);
    }
    float range=distance(eye,pos);
    if(info.a>.5){
        float crest=sin(dot(world,vec2(6.72,4.24))+time*1.8+wave.y*14.);
        float foam=(1.-smoothstep(.13,.26,info.b))*smoothstep(.79,1.,crest);
        color=mix(color,vec3(.81,.96,.97)*ambient,.40*foam);
        if(view.y<0.){
            float internal=1.-smoothstep(.58,.74,abs(dot(n,view)));
            color=mix(vec3(.48,.86,.93),vec3(.018,.23,.28),internal)*ambient;
        }
    }
    float mist=smoothstep(23.,41.,length(eye.xz-pos.xz));
    vec3 haze=mix(vec3(.17,.25,.41),vec3(.82,.87,.89),day);
    if(view.y<0. && info.a>.5) haze=vec3(.014,.28,.35)*(.1+.9*day);
    haze=mix(haze,vec3(.014,.016,.018),caveFog);
    mist=mix(mist,smoothstep(3.,18.,range)*(1.-.62*smoothstep(.14,.91,max(info.g,info.r*day))*(1.-smoothstep(24.,43.,range))),caveFog);
    color=mix(color,haze,mist);
    float alpha=clamp(.23+.52*info.b+fresnel*.63+.22*glint,.29,.92);
    finalColor=vec4(color,mix(min(.29,alpha),alpha,smoothstep(.32,1.6,range)));
}
