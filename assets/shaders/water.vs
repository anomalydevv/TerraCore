#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform sampler2D texture0,sunMap;
uniform mat4 sunView;
uniform vec3 sun;
out float sunlight;
uniform ivec2 gridSize;
uniform mat4 matModel;
uniform mat4 mvp;
uniform vec2 offset;
uniform float time;
uniform int molten;
out vec3 pos;
out vec4 info;
out vec2 world;
out vec2 ripple;
void main(){
    pos=(matModel*vec4(vertexPosition,1.)).xyz;
    ivec2 origin=ivec2(round(matModel[3].xz*2.));
    int index=(origin.x*gridSize.x+origin.y)*gridSize.y+int(vertexTexCoord.x);
    int width=textureSize(texture0,0).x;
    vec4 light=texelFetch(texture0,ivec2(index%width,index/width),0);
    if(vertexTexCoord.y>0.){
        // Shared surface vertices must receive identical light on either side.
        ivec2 corner=ivec2(round(pos.xz*2.));
        vec4 sum=vec4(0.);
        float count=0.;
        for(int i=0;i<4;i++){
            ivec2 cell=corner-ivec2(i%2,i/2);
            if(any(lessThan(cell,ivec2(0))) || any(greaterThanEqual(cell,gridSize.xx))) continue;
            int k=(cell.x*gridSize.x+cell.y)*gridSize.y+index%gridSize.y;
            vec4 sampleLight=texelFetch(texture0,ivec2(k%width,k/width),0);
            if(sampleLight.b<.5){ sum+=sampleLight; count++; }
        }
        light=sum/max(count,1.);
    }
    info=vec4(light.r,max(light.g,light.a),abs(vertexTexCoord.y)*.11765,step(0.,vertexTexCoord.y));
    world=pos.xz+offset;
    // Low frequency slopes interpolate across the shared half metre grid.
    ripple=.054*cos(vec2(dot(world,vec2(1.93,1.22)),dot(world,vec2(-1.27,2.85)))+vec2(time,-time*.84));
    float wave=.009*sin(dot(world,vec2(2.1,1.36))+time*1.7)+.006*sin(dot(world,vec2(-1.4,3.6))-time*2.3);
    wave+=.014*sin(dot(world,vec2(1.2,.78))+time*1.13);
    if(molten==1) wave*=.24;
    else {
        vec2 swell=vec2(dot(world,vec2(.63,.42))+time*1.05,dot(world,vec2(-.41,.88))-time*1.34);
        wave+=dot(sin(swell),vec2(.032,.019));
        ripple+=vec2(.020,.013)*cos(swell.x)+vec2(-.008,.017)*cos(swell.y);
    }
    pos.y+=wave;
    sunlight=0.;
    if(molten==0 && sun.y>0.){
        vec3 q=(sunView*vec4(pos+vec3(0,.056,0),1.)).xyz*.5+.5;
        vec2 packedZ=textureLod(sunMap,q.xy,0.).rg;
        sunlight=smoothstep(-.001,.001,packedZ.x+packedZ.y/255.-q.z)*smoothstep(0.,.17,sun.y);
    }
    gl_Position=mvp*vec4(vertexPosition+vec3(0.,wave,0.),1.);
}
