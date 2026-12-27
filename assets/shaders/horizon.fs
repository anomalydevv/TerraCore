#version 330
uniform vec3 forwardRay,rightRay,upRay;
uniform vec2 resolution;
uniform float daylight,clockTime,rain;
out vec4 finalColor;
void main(){
    vec2 uv=2.*gl_FragCoord.xy/resolution-1.;
    vec3 ray=normalize(forwardRay+uv.x*rightRay+uv.y*upRay);
    float a=6.283185*clockTime;
    vec3 light=normalize(vec3(cos(a),sin(a),-.38));
    float sun=length(ray-light),moon=length(ray+light);
    float h=smoothstep(0.,.76,ray.y);
    vec3 sky=mix(vec3(.82,.87,.89),vec3(.22,.51,.83),h);
    vec3 night=mix(vec3(.17,.25,.41),vec3(.018,.033,.095),h);
    vec3 cell=floor(ray*370.);
    float star=fract(sin(dot(cell,vec3(17.,71.,133.)))*4543.1);
    night+=smoothstep(.997,1.,star)*h;
    night+=vec3(.8,.88,1.)*(1.-smoothstep(.031,.034,moon)+.14*exp(-moon*9.));
    sky=mix(night,sky,daylight);
    sky+=vec3(.52,.17,.025)*exp(-abs(light.y)*9.)*(1.-h);
    sky+=vec3(1.,.85,.58)*(.42*exp(-sun*6.)+1.-smoothstep(.027,.031,sun));
    vec3 clouds=mix(vec3(.65,.73,.81),vec3(.26,.23,.46),clamp(rain-2.,0.,1.));
    finalColor=vec4(mix(sky,clouds*(.33+.67*daylight),rain*.28),1.);
}
