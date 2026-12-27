#version 330
in vec3 pos, face, lightData;
in vec2 uv;
flat in float topTile;
uniform vec4 damage;

float fractures(vec2 q,float amount){
    vec2 p=q-.5;
    float r=length(p);
    float angle=atan(p.y,p.x);
    float wobble=sin(53.*r+angle*3.)*.12+sin(r*106.)*.065;
    float line=abs(sin(3.5*angle+wobble*3.))*r;
    float branch=abs(sin(7.*angle+8.*r+wobble*4.))*r;
    if(r>.135 && amount>.42) line=min(line,branch*1.32);
    return (1.-smoothstep(.009,.027+amount*.024,line))*
           (1.-smoothstep(.60*amount,.60*amount+.06,r));
}
uniform sampler2D texture0,texture1,texture2,texture3,texture4,texture5,texture6;
uniform float daylight,clockTime,flame;
uniform vec2 rockOrigin;
uniform sampler2D voxels;
uniform float heldLight,immersion,waterTime,caveFog;
uniform int fireCount;
uniform vec4 fires[4];
uniform ivec2 gridSize;
vec3 cellLight(ivec3 p){
    if(p.y<0) return vec3(0,0,1);
    if(p.y>=gridSize.y || any(lessThan(p.xz,ivec2(0))) || any(greaterThanEqual(p.xz,gridSize.xx))) return vec3(1,0,0);
    int i=(p.x*gridSize.x+p.z)*gridSize.y+p.y;
    int width=textureSize(voxels,0).x;
    vec4 sampleLight=texelFetch(voxels,ivec2(i%width,i/width),0);
    return vec3(sampleLight.r,max(sampleLight.g,sampleLight.a*.80),sampleLight.b);
}
uniform mat4 sunView;
uniform sampler2D sunMap;
float sunVisibility(vec3 dir){
    if(dot(face,dir)<=0.) return 0.;
    vec3 q=(sunView*vec4(pos+face*.082,1.)).xyz*.5+.5;
    vec2 coord=q.xy*vec2(textureSize(sunMap,0))-.5;
    ivec2 p=ivec2(floor(coord));
    vec2 f=fract(coord);
    vec4 lit;
    for(int i=0;i<4;i++){
        vec2 packedDepth=texelFetch(sunMap,p+ivec2(i%2,i/2),0).rg;
        lit[i]=step(q.z-.00032,packedDepth.x+packedDepth.y/255.);
    }
    return mix(mix(lit.x,lit.y,f.x),mix(lit.z,lit.w,f.x),f.y);
}
// Short rays remain useful for mobile lights and flames.
float visibility(vec3 p,vec3 dir,float limit){
    if(dot(face,dir)<=0.) return 0.;
    ivec3 cell=ivec3(floor(p)),stepDir=ivec3(sign(dir));
    vec3 delta=1./max(abs(dir),vec3(.00001));
    vec3 edge=mix(fract(p),1.-fract(p),step(vec3(0),dir))*delta;
    for(int i=0;i<28;i++){
        if(cell.y>=gridSize.y) break;
        if(cellLight(cell).b>.5) return 0.;
        if(min(edge.x,min(edge.y,edge.z))>=limit) break;
        bvec3 axes=lessThanEqual(edge,min(edge.yzx,edge.zxy));
        cell+=ivec3(axes)*stepDir;
        edge+=vec3(axes)*delta;
    }
    return 1.;
}
// Blend along the surface without sampling through a solid edge.
vec2 irradiance(vec3 p,vec3 u,vec3 v){
    ivec3 c=ivec3(floor(p));
    vec3 d=fract(p)-.5;
    vec2 f=vec2(dot(d,u),dot(d,v));
    ivec3 a=ivec3(u*sign(f.x)),b=ivec3(v*sign(f.y));
    vec3 center=cellLight(c),x=cellLight(c+a),y=cellLight(c+b),xy=cellLight(c+a+b);
    if(center.b>.5) return vec2(0.);
    if(x.b>.5 || y.b>.5 || xy.b>.5) xy=center;
    f=abs(f);
    return mix(mix(center.rg,x.b>.5?center.rg:x.rg,f.x),mix(y.b>.5?center.rg:y.rg,xy.rg,f.x),f.y);
}
uniform vec3 eye,feet;
out vec4 finalColor;

// Differentiate the continuous face coordinates before wrapping them into
// atlas tiles. At grazing angles a pixel quad can span a whole tile.
vec3 tileSample(sampler2D tex,vec2 tile,vec2 grid,vec2 st,float footprint){
    vec2 size=vec2(textureSize(tex,0))/grid;
    float span=min(size.x,size.y);
    float lod=clamp(log2(max(1.,footprint*span)),0.,floor(log2(span))-2.);
    // Leave a full coarse mip texel inside this tile for both trilinear taps.
    st=mix(st,vec2(.5),smoothstep(.10,.28,footprint));
    vec2 border=min(vec2(.5),exp2(lod)*1.65/size);
    return textureLod(tex,(tile+clamp(st,border,1.-border))/grid,lod).rgb;
}
// The local field is occlusion-aware. Thin only the illuminated pocket,
// keeping distant unlit walls and the outer edge of the world in mist.
float caveMist(float range, float depth, vec2 field){
    float light=max(field.g,field.r*daylight);
    float clear=.62*smoothstep(.14,.91,light)*(1.-smoothstep(24.,43.,depth));
    return mix(smoothstep(12.,43.,range),smoothstep(3.,18.,depth)*(1.-clear),caveFog);
}

const vec3 dyes[6]=vec3[6](vec3(.92,.18,.2),vec3(.26,.52,1.),vec3(1.,.83,.15),vec3(.63,.34,.89),vec3(1.,.51,.71),vec3(.98,.45,.11));
void main(){
    vec3 t=abs(face.y)>.5 ? vec3(1,0,0) : vec3(face.z,0,-face.x);
    mat3 basis=mat3(t,cross(face,t),face);
    vec2 tile=floor(uv*2.);
    vec2 localUV=uv*2.-tile;
    vec2 dx=dFdx(uv)*2.,dy=dFdy(uv)*2.;
    float footprint=sqrt(max(dot(dx,dx),dot(dy,dy)));
    // Beyond the detailed near field, subpixel rock relief is lost in haze.
    // Fetch one filtered colour and one light sample per pixel there.
    float range=length(pos.xz-eye.xz);
    if(topTile>=70.){
        if(range>41.95) discard;
        vec2 p=uv-vec2(.5,.74);
        int species=int(topTile)-70;
        float angle=atan(p.y,p.x);
        bool petal=length(p)<.181+.049*cos((4.+mod(topTile-70.,6.))*angle);
        if(species==3) petal=abs(p.y)<.24 && abs(p.x)<.092+.033*cos(49.*p.y);
        if(species==5) petal=abs(p.x)<.16 && p.y>-.17 && p.y<.13-.047*cos(43.*p.x);
        if(species>=6) petal=length(p)<.212+.035*cos((7.+float(species))*angle);
        if(species==7) petal=length(vec2(abs(p.x)-.102,p.y+.04))<.114 || length(p-vec2(0,.101))<.106;
        if(species==9) petal=length(p)<.16+.083*cos(3.*angle+1.57);
        vec2 leaf=vec2(abs(p.x)-.145,p.y+.38-abs(p.x)*.46);
        if(!petal && (abs(p.x)>.039 || p.y>0.) && length(leaf*vec2(5.7,14.))>1.) discard;
        vec3 bloom=dyes[(int(topTile)-70)%6];
        vec3 color=petal?(length(p)<.08?(species==8?vec3(.32,.16,.06):vec3(1.,.71,.08)):bloom*(.82+.18*cos(angle*6.))):vec3(.23,.59,.17);
        vec2 light=cellLight(ivec3(floor(pos*2.))).rg;
        color*=.07+light.x*(.2+.88*daylight)+light.y*vec3(1.,.62,.3);
        vec3 haze=mix(vec3(.17,.25,.41),vec3(.82,.87,.89),daylight);
        finalColor=vec4(mix(color,haze,smoothstep(22.,42.,range)),1.);
        return;
    }
    if(distance(pos,eye)>18. && immersion<.5 && topTile<=7. && topTile!=6.){
        vec3 haze=mix(mix(vec3(.17,.25,.41),vec3(.82,.87,.89),daylight),vec3(.014,.016,.018),caveFog);
        if(range>=43. && topTile!=6.){
            finalColor=vec4(haze,1.);
            return;
        }
        vec3 albedo;
        if(topTile>=5.){
            vec2 st=localUV;
            if(face.y==0.) st.y=1.-st.y;
            albedo=textureLod(texture3,(vec2(topTile==6.?1.:0.,0.)+st)/vec2(2,1),3.).rgb;
            if(topTile==6.){
                if(albedo.g<.16 || albedo.g<albedo.r) discard;
                albedo*=vec3(.76,.88,.79);
            }
        }else{
            vec2 atlas=topTile==0. && face.y==0. && localUV.y>.64?vec2(0):tile;
            albedo=textureLod(texture0,(atlas+localUV)*.5,3.).rgb;
        }
        vec3 samplePoint=pos*2.+face*.015;
        int material=int(lightData.b*255.+.5);
        if(material==91) albedo*=vec3(.48,.78,.55);
        if(material==93) albedo*=vec3(.83,.67,.56);
        if(material==94) albedo=vec3(.06,.04,.09);
        vec2 light=caveFog>.01?irradiance(samplePoint,t,cross(face,t)):cellLight(ivec3(floor(samplePoint))).rg;
        vec3 sun=normalize(vec3(cos(6.283185*clockTime),sin(6.283185*clockTime),-.38));
        float direct=max(dot(sun,face),0.)*smoothstep(0.,.18,sun.y)*sunVisibility(sun);
        vec3 diffuse=mix(vec3(.009,.016,.036),vec3(.28,.39,.56),daylight)*(.72+.28*face.y);
        vec3 color=albedo*sqrt((.004+light.x*light.x*diffuse+vec3(1.46,1.32,1.12)*direct+
                         vec3(2.8,1.29,.43)*light.y*light.y*light.y)*lightData.r);
        finalColor=vec4(mix(color,haze,caveMist(range,distance(eye,pos),light)),1.);
        return;
    }
    // Sand and gravel are matte. They need diffuse light, without three
    // rock maps and specular shading under an already transparent lake.
    if((topTile==18. || topTile==19.) && heldLight==0. && fireCount==0 && damage.w==0. && immersion<.5){
        vec2 st=localUV;
        if(face.y==0.) st.y=1.-st.y;
        vec3 grain=tileSample(texture6,topTile==18.?vec2(2,2):vec2(0,3),vec2(3,7),st,footprint);
        vec2 light=irradiance(pos*2.+face*.015,t,cross(face,t));
        vec3 sun=normalize(vec3(cos(clockTime*6.283185),sin(clockTime*6.283185),-.38));
        float beam=max(dot(face,sun),0.)*smoothstep(0.,.18,sun.y)*sunVisibility(sun);
        vec3 ambient=mix(vec3(.009,.016,.036),vec3(.28,.39,.56),daylight)*(.72+.28*face.y);
        vec3 shade=.004+ambient*light.r*light.r+vec3(1.49,1.32,1.11)*beam+vec3(2.8,1.29,.43)*light.g*light.g*light.g;
        vec3 d=(pos-feet)*vec3(3.1,4.,3.1);
        vec3 color=grain*sqrt(shade*lightData.r*(1.-.73*exp(-dot(d,d))));
        vec3 haze=mix(mix(vec3(.17,.25,.41),vec3(.82,.87,.89),daylight),vec3(.014,.016,.018),caveFog);
        finalColor=vec4(mix(color,haze,caveMist(range,length(pos-eye),light)),1.);
        return;
    }
    // Project one continuous stone field across the rock and every ore face.
    bool stone=topTile==2. || (topTile>=10. && topTile<16.);
    vec2 fieldUV=localUV;
    float fieldFoot=footprint;
    if(stone || topTile<2.){
        vec2 world=vec2(dot(pos,t),dot(pos,cross(face,t)))*2.;
        float scale=stone?.25:.5;
        fieldUV=.0625+.875*fract(world*scale);
        fieldFoot*=scale;
    }
    vec3 detail=tileSample(texture2,tile,vec2(2),fieldUV,fieldFoot)*2.-1.;
    vec3 n=normalize(basis*vec3(detail.xy*.72,detail.z));
    int kind=int(lightData.b*255.+.5);
    vec3 base=tileSample(texture0,tile,vec2(2),fieldUV,fieldFoot);
    float crystal=0.;
    float metal=tileSample(texture1,tile,vec2(2),localUV,footprint).r;
    if(topTile>=5.){
        vec2 st=localUV;
        if(face.y==0.) st.y=1.-st.y;
        if(topTile<=7.)
            base=tileSample(texture3,vec2(topTile==6.?1.:0.,0.),vec2(2,1),st,footprint);
        metal=0.;
        if(topTile==7. && abs(face.y)>.5){
            base=tileSample(texture4,vec2(0),vec2(1),st,footprint);
            n=normalize(mix(face,n,.2));
        }
        if(topTile>=10.){
            float index=topTile>=23.?topTile-23.+18.:topTile-10.;
            if(index==6. && face.z<.5) index=7.;
            vec3 host=base;
            if(index<6.){
                // Mirror the vein on alternating rock faces. Keep its normal in sync.
                vec3 cell=floor(pos*2.-face*.01);
                vec2 flip=mod(vec2(cell.x+cell.y,cell.y+cell.z),2.);
                st=mix(st,1.-st,flip);
            }
            vec2 coord=vec2(mod(index,3.),floor(index/3.));
            if(index>=8.) n=normalize(mix(face,n,index==9.?.52:.14));
            base=tileSample(texture6,coord,vec2(3,7),st,footprint);
            if(topTile>=23.){
                base=tileSample(texture6,coord,vec2(3,7),clamp((st-.065)/.87,0.,1.),footprint);
                metal=topTile==23.?.64:.76;
                crystal=.9;
                n=normalize(mix(face,n,.055));
            }
            if(index<6.){
                vec3 relief=tileSample(texture6,coord+vec2(0,4),vec2(3,7),st,footprint);
                vec2 slope=(relief.xy*255.-128.)/127.;
                vec3 cell=floor(pos*2.-face*.01);
                slope*=1.-2.*mod(vec2(cell.x+cell.y,cell.y+cell.z),2.);
                if(face.y==0.) slope.y=-slope.y;
                // Preserve the slate substrate and normals down to the same texel.
                vec2 edge=min(st-.065,.935-st);
                float fade=smoothstep(0.,.11,min(edge.x,edge.y));
                float vein=fade*smoothstep(.012,.85,relief.b);
                // A wider coverage sample darkens only the rock touching a raised facet.
                float halo=tileSample(texture6,coord+vec2(0,4),vec2(3,7),st,max(footprint,.024)).b;
                float contact=fade*max(halo-relief.b,0.)*(1.-smoothstep(.012,.04,footprint));
                float value=dot(base,vec3(.2126,.7152,.0722));
                vec3 mineral=clamp(mix(vec3(value),base,1.08)*1.12,0.,1.);
                base=mix(host*(1.-.42*contact),mineral,vein);
                vec3 facet=normalize(vec3(1.32*slope,sqrt(max(.01,1.-dot(slope,slope)))));
                n=normalize(mix(n,basis*facet,vein));
                crystal=vein*(1.-smoothstep(.014,.055,footprint));
                metal=vein*(index==0.?.12:index==4.?.32:.78);
            }
        }else if(topTile>=8.){
            base=tileSample(texture5,vec2(float(topTile==9. && face.y>.5),0.),vec2(2),st,footprint);
            n=normalize(mix(face,n,.22));
        }
        if(topTile==8. || topTile==21.){
            // Map the full repeat to the face so adjacent courses line up.
            vec2 p=clamp((st-.065)/.87,0.,1.);
            bool brick=topTile==21.;
            base=brick?tileSample(texture6,vec2(2,3),vec2(3,7),p,footprint):
                       tileSample(texture5,vec2(0),vec2(2),p,footprint);
            vec3 relief=tileSample(texture5,vec2(float(brick),1.),vec2(2),p,footprint)*2.-1.;
            if(face.y==0.) relief.y=-relief.y;
            n=normalize(basis*relief);
        }
        if(topTile==6.){
            if(kind==20){
                float edge=min(st.x,1.-st.x);
                float threshold=.235+.21*smoothstep(.55,.93,st.y)+.12*(1.-smoothstep(.06,.21,edge));
                if(base.g<threshold || base.g<base.r*1.04) discard;
            }else if(max(base.g,base.r)<.125) discard;
            float variation=fract(sin(dot(floor((pos+vec3(rockOrigin.x,0.,rockOrigin.y))*2.-face*.01),vec3(13.5,21.,33.)))*1543.);
            base*=mix(vec3(.52,.69,.68),vec3(.92,1.04,.89),variation);
            n=normalize(n+vec3(0,.45,0));
        }
    }
    if(stone && pos.y<10. && range<18.){
        vec2 q=pos.xz+rockOrigin;
        float strata=pos.y*9.+.44*sin(q.x*1.3+q.y*.72)+.28*sin(q.y*2.4)+.55*detail.x;
        float seam=pow(.5+.5*cos(strata*2.2),9.);
        float band=.5+.5*sin(strata*.51);
        float wet=smoothstep(.24,.87,.5+.33*sin(q.x*3.2)+.28*cos(q.y*2.7)+detail.y*.19);
        base*=mix(vec3(.76,.83,.93),vec3(1.08,.96,.81),band)*(1.-.29*seam-.14*wet);
        n=normalize(n+vec3(0.,.22*seam*sign(sin(strata*2.2)),0.)*(1.-abs(face.y)));
        base+=wet*vec3(.06,.08,.095)*pow(1.-abs(dot(n,normalize(eye-pos))),3.);
    }
    if((kind==1 || kind==91) && face.y==0.) {
        vec2 grassTile=vec2(mod(topTile,2.),floor(topTile/2.));
        vec3 grass=tileSample(texture0,grassTile,vec2(2),fieldUV,fieldFoot);
        base=mix(base,grass,smoothstep(.335,.37,mod(uv.y,.5)+base.r*.12));
    }
    if(kind==30 || kind==31 || (kind>=50 && kind<=55)){
        vec2 weave=vec2(dot(pos,t),dot(pos,cross(face,t)));
        float fiber=.95+.035*sin(weave.x*398.)+.025*sin(weave.y*418.);
        base=(kind>=50?dyes[kind-50]:kind==30?vec3(.96,.93,.82):vec3(.16,.44,.46))*fiber;
        n=normalize(mix(face,n,.33));
    }
    if(kind==91) base*=vec3(.48,.78,.55);
    if(kind==92) base*=vec3(.63,1.18,.69);
    if(kind==93) base*=vec3(.83,.67,.56);
    if(kind==95) base*=vec3(.54,.87,.84);
    if(kind==96) base=mix(base,vec3(.08,.85,.91),.54);
    if(kind==94){
        float wave=sin(11.*pos.x+3.*waterTime+sin(9.*pos.z-waterTime))*.06;
        float rim=pow(1.-abs(dot(normalize(eye-pos),face)),3.);
        base=vec3(.046,.033,.065)+(.09+rim)*(.52+.47*cos(vec3(0,2,4)+wave*21.+pos.z*3.))*.48;
    }
    if(kind==38){
        vec2 st=fract(vec2(dot(pos,t),pos.y)*2.);
        float rib=fract(st.x*5.);
        float grain=.88+.12*sin(3.14159*rib)+.08*detail.x;
        base=vec3(.84,.135,.064)*grain;
        if(abs(face.y)>.5){
            vec2 q=fract(pos.xz*2.)-.5;
            float r=length(fract(q*5.+.5)-.5);
            base*=.65+.35*(1.-smoothstep(.38,.52,r));
            if(length(q)<.14) base=vec3(.14,.105,.07);
        }else if(abs(st.y-.5)<.18){
            base=vec3(.96,.90,.73)*grain;
            vec2 letter=vec2((st.x-.11)/.26,(st.y-.375)*4.);
            if(letter.x>=0. && letter.x<3. && letter.y>=0. && letter.y<=1.){
                float x=fract(letter.x),y=letter.y;
                bool ink=floor(letter.x)==1.?x<.23 || x>.77 || abs(x+y-1.)<.15:y>.78 || abs(x-.5)<.12;
                if(ink && x>.07 && x<.93) base=vec3(.105,.066,.045);
            }
        }else if(abs(st.y-.5)<.205) base*=.26;
        metal=0.;
    }
    base=pow(base,vec3(2.2));
    float angle=6.283185*clockTime;
    vec3 l=normalize(vec3(cos(angle),sin(angle),-.38)),v=normalize(eye-pos),h=normalize(l+v);
    float nl=max(dot(n,l),0.),nv=max(dot(n,v),.001),nh=max(dot(n,h),0.);
    float rough=mix(.84,.34,metal),a2=pow(rough,4.);
    float D=a2/(3.14159*pow(nh*nh*(a2-1.)+1.,2.));
    float k=pow(rough+1.,2.)/8.;
    vec3 F=mix(vec3(.04),base,metal);
    F+=(1.-F)*pow(1.-max(dot(v,h),0.),5.);
    vec3 spec=D*F/(4.*mix(nv,1.,k)*mix(nl,1.,k));
    vec3 samplePos=pos*2.+face*.015;
    vec2 field=irradiance(samplePos,t,cross(face,t));
    float local=pow(field.g,3.);
    vec3 hand=(feet+vec3(0.,.64,0.))*2.-samplePos;
    float reach=length(hand);
    if(heldLight>0. && reach<14. && reach>.001)
        local+=.55*heldLight*pow(1.-reach/14.,3.)*visibility(samplePos,hand/reach,reach)*max(dot(n,hand/reach),0.);
    for(int i=0;i<fireCount;i++){
        vec3 delta=fires[i].xyz*2.-samplePos;
        float d=length(delta);
        if(d>.001 && d<12.)
            local+=fires[i].w*pow(1.-d/12.,2.)*visibility(samplePos,delta/d,d)*max(dot(n,delta/d),0.);
    }
    float sky=field.r*field.r;
    vec3 ambient=base*(vec3(.0025,.003,.005)+sky*mix(vec3(.009,.016,.036),vec3(.28,.39,.56),daylight)*(.72+.28*n.y));
    vec3 sun=mix(vec3(1.9,.75,.31),vec3(1.54,1.36,1.14),smoothstep(.04,.55,l.y));
    float direct=l.y>0.?smoothstep(0.,.18,l.y)*sunVisibility(l):0.;
    vec3 color=ambient+sun*direct*nl*((1.-metal)*base*(1.-F)+3.14159*spec);
    // Broad sky reflection remains visible on shaded, upward-facing facets.
    float glint=pow(max(0.,reflect(-v,n).y),6.);
    color+=crystal*sky*daylight*(base*.18+vec3(.035,.044,.055))*glint;
    color+=base*vec3(2.8,1.29,.43)*local*flame;
    vec3 d=(pos-feet)*vec3(3.1,4.,3.1);
    color*=lightData.r*(1.-.73*exp(-dot(d,d)));
    color=pow(max(color,vec3(0)),vec3(1./2.2));
    if(kind==32 || kind==33){
        float heat=smoothstep(.58,.91,fract(pos.y*2.));
        color=mix(vec3(1.,.28,.025),vec3(1.,.98,.66),heat)*flame;
    }
    if(kind!=20 && damage.w>0. && all(equal(floor(pos*2.-face*.01),damage.xyz))){
        vec2 q=fract(vec2(dot(pos,t),dot(pos,cross(face,t)))*2.);
        float crack=fractures(q,.09+.91*damage.w);
        color=mix(color,vec3(.046,.026,.013),crack*.96);
        float rim=min(min(q.x,q.y),min(1.-q.x,1.-q.y));
        color+=vec3(.36,.29,.16)*(1.-smoothstep(.001,.009,rim));
    }
    float fog=caveMist(range,length(pos-eye),field);
    if(topTile>=5. && topTile<=7.) fog=max(fog,smoothstep(16.,33.,range));
    vec3 haze=mix(mix(vec3(.17,.25,.41),vec3(.82,.87,.89),daylight),vec3(.014,.016,.018),caveFog);
    if(immersion>.5){
        float depth=length(pos-eye);
        vec2 p=(pos.xz+pos.y*.37)*4.;
        vec2 q=sin(p+sin(p.yx*1.32+waterTime)+waterTime*.81);
        float caustic=pow(max(0.,1.-abs(q.x+q.y)),8.);
        color+=vec3(.11,.21,.18)*caustic*sky*daylight;
        vec3 scatter=vec3(.014,.28,.35)*(.1+.9*daylight)*sky;
        color=mix(scatter,color,exp(-depth*vec3(.36,.14,.105)));
        fog=0.;
    }
    finalColor=vec4(mix(color,haze*mix(sky,1.,smoothstep(.6,1.,fog)),fog),1.);
}
