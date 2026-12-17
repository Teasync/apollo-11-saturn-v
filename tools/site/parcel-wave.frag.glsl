// The C++ engine assigns amplitude, phase and dispersion to every mode.
// Inverse-transform height + i curvature and slope_x + i slope_z in
// parallel. One 128 by 128 subimage per band. The dynamic textures are
// byte compatible with the paused and offline C++ path.
uniform sampler2D mainTex;
vec2 product(vec2 a,vec2 b){
    return a.x*b+a.y*vec2(-b.y,b.x);
}
#ifdef WAVE_START
uniform highp vec4 waveInfo[7];
uniform float missionTime;
out vec4 outColor;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    int band=p.y>>7;
    ivec2 ij=p&127;
    vec4 s=waveInfo[band];
    vec2 k=vec2(((ij+64)&127)-64)*s.x;
    vec3 a=texelFetch(mainTex,p,0).xyz;
    vec3 b=texelFetch(mainTex,((-ij)&127)+ivec2(0,128*band),0).xyz;
    vec2 theta=vec2(a.y,b.y)-vec2(a.z,b.z)*missionTime;
    vec2 co=cos(theta),si=sin(theta);
    vec2 h=.5*(a.x*vec2(co.x,si.x)+b.x*vec2(co.y,-si.y));
    outColor=vec4(product(h,vec2(s.y,s.z*dot(k,k))),product(h,vec2(-k.y,k.x)*s.w));
}
#elif defined(WAVE_STEP)
// Stockham autosort, an unnormalized radix-two inverse transform.
// The right butterfly input always comes from the upper half of a line.
uniform ivec2 direction;
uniform int spanHalf;
out vec4 outColor;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    int i=direction.y!=0?(p.y&127):p.x;
    int offset=(i/(spanHalf*2))*spanHalf+(i&(spanHalf-1));
    ivec2 left=p+(offset-i)*direction;
    vec4 a=texelFetch(mainTex,left,0);
    vec4 b=texelFetch(mainTex,left+64*direction,0);
    float phi=pi*float(i&(spanHalf*2-1))/float(spanHalf);
    vec2 phasor=vec2(cos(phi),sin(phi));
    outColor=a+vec4(product(b.xy,phasor),product(b.zw,phasor));
}
#else
// Finish the last vertical butterfly as the waves land directly in
// the mipmapped WebGL array. No CPU readback or copy of the results.
layout(location=0) out vec4 layer0;
layout(location=1) out vec4 layer1;
layout(location=2) out vec4 layer2;
#ifndef WAVE_LAGOON
layout(location=3) out vec4 layer3;
#endif
vec4 packBand(int band,ivec2 cell,vec2 w){
    ivec2 p=cell+ivec2(0,128*band);
    vec4 a=texelFetch(mainTex,p,0);
    vec4 b=texelFetch(mainTex,p+ivec2(0,64),0);
    vec4 s=a+vec4(product(b.xy,w),product(b.zw,w));
    return floor(clamp(128.5+127.*s.zwxy,0.,255.))/255.;
}
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy);
    float angle=pi*float(p.y)/64.;
    vec2 w=vec2(cos(angle),sin(angle));
    p.y&=63;
#ifdef WAVE_LAGOON
    layer0=packBand(4,p,w);
    layer1=packBand(5,p,w);
    layer2=packBand(6,p,w);
#else
    layer0=packBand(0,p,w);
    layer1=packBand(1,p,w);
    layer2=packBand(2,p,w);
    layer3=packBand(3,p,w);
#endif
}
#endif
