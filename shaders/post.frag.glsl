in vec2 uv;
out vec4 outColor;
uniform sampler2D mainTex;
uniform sampler2D depthTex;
uniform sampler2D bloomTex;
uniform sampler2D lightTex;

uniform sampler2D nextTex;

// Different dye layers share a small fraction of the incident exposure.
// The curves operate on linear energy after reflections in the lens,
// highlights and the shutter integral, before the scan of the print.
vec3 film(vec3 x){
    x=max(vec3(0.),x);
    vec3 sensor=vec3(dot(x,vec3(.974,.038,.013)),
                    dot(x,vec3(.021,.947,.06)),
                    dot(x,vec3(.03,.046,.928)));
    float light=dot(lum,sensor);
    float spill=.021+.063*ss(4.84,18.3,light);
    vec3 c=mix(sensor,vec3(light),spill);
    vec3 e=pow(c/vec3(.381,.375,.372),vec3(1.634,1.655,1.638));
    vec3 y=pow(e/(1.+e),vec3(.541,.534,.532));
    float mid=dot(lum,y);
    // Warm paper with a cooler return from the silver-rich densities.
    vec3 tint=vec3(.0,.01,.013)*ss(.47,.112,mid)*ss(0.,.1,mid)
        +vec3(.017,.005,-.012)*ss(.48,.926,mid);
    float chroma=max3(y)-min3(y);
    y=mix(vec3(mid),y,1.029-.105*ss(.147,.719,chroma));
    return y*vec3(.98,.976,.978)+vec3(.013,.016,.023)+tint;
}
// Three correlated dye clouds and a finer resolving layer. Scale the
// coarse grain against the gate, with a low pass for small projections.
vec3 dye(vec2 p){
    vec3 q=fract(p.xyx*vec3(.131,.103,.097));
    q+=dot(q,q.yzx+23.139);
    return fract((q.xxy+q.yzz)*q.zyx)-.5;
}
vec3 grain(vec3 c){
    float frameTime=FILM_FRAME>0.?FILM_FRAME:floor(TIME*24.);
    vec2 shift=vec2(hash12(vec2(frameTime,.571)),hash12(vec2(.103,frameTime)))*4721.;
    float radius=max(1.,RES.y/1435.);
    vec2 p=gl_FragCoord.xy/radius+shift;
    vec2 i=floor(p),f=fract(p);
    vec3 m=mix(mix(dye(i),dye(i+vec2(1,0)),f.x),mix(dye(i+vec2(0,1)),dye(i+1.),f.x),f.y);
    vec3 small=dye(gl_FragCoord.xy+shift*.78);
    vec3 n=m+small*.694;
    float mono=dot(n,vec3(.53,.98,.49))*.817;
    vec3 base=.681*vec3(mono)+.319*n;
    return base*(.004+.036*sqrt(max(vec3(0.),4.*c*(1.-c))))*clamp(sqrt(RES.y/1440.),.56,1.);
}
// A six-blade iris scatters the occulted solar image. The blade normal
// directions are fixed relative to the frame as the camera rolls.
vec3 glare(vec3 flux){
    if(max3(flux)<.000135)return vec3(0.);
    vec4 screen=project(SUN);
    vec2 q=(2.*uv-1.-screen.xy/screen.w)*vec2(ASPECT,1.);
    q*=clamp(TANF,.139,.672);
    float r=length(q);
    if(r>.5)return vec3(0.);
    float halo=.853*exp(-r*36.)+.038*exp(-r*10.)+6.21*exp(-r*124.);
    vec2 dir=vec2(.604,-.797);
    float iris=0.;
    float c=.00297+r*.024;
    for(int i=0;i<3;i++){
        float x=dot(q,vec2(-dir.y,dir.x));
        float edge=1./(1.+square(x/c));
        iris+=edge*exp(-r*23.8)*(i==0?.412:i==1?.065:.137);
        dir=mat2(.5,.8660254,-.8660254,.5)*dir;
    }
    return (halo+iris)*flux*vec3(1.18,.991,.824)*ss(.5,.27,r);
}
void main(){
    vec2 off=uv-.5;
    float d=dot(off,off);
    vec2 ca=off*d*vec2(.000618,.000837);
    vec4 surface=texture(mainTex,uv);
    vec3 a=surface.rgb;
    vec3 edge=vec3(texture(mainTex,uv+ca).r,a.g,texture(mainTex,uv-ca).b);
    a=mix(a,edge,.723);
    vec2 delta=1./RES;
    vec3 blur=.25*(texture(mainTex,uv+delta*vec2(-.686,-.716)).rgb+
                   texture(mainTex,uv+delta*vec2(-.686,.716)).rgb+
                   texture(mainTex,uv+delta*vec2(.686,-.716)).rgb+
                   texture(mainTex,uv+delta*vec2(.686,.716)).rgb);
    float z=texture(depthTex,uv).r;
    float volumeFilter=mix(.781,.142,surface.a);
    if(z==0.)volumeFilter=max(.56,volumeFilter);
    a=mix(a,blur,volumeFilter);
    vec3 bloom=texture(bloomTex,uv).rgb;
    vec3 scatter=texture(nextTex,uv).rgb;
    vec4 reading=texelFetch(lightTex,ivec2(0),0);
    float lensExposure=reading.r*10.;
    float power=EXPOSURE*lensExposure;
    // The lens spreads the whole image. A separate red-dominant
    // reflection returns through the base of heavily exposed regions.
    float halo=dot(lum,max(vec3(.0),bloom-.574/max(power,.32)));
    a=mix(a,bloom,.028)+max(bloom-vec3(.637),vec3(0.))*.063;
    a+=vec3(.183,.043,.012)*halo;
    a+=max(vec3(0.),scatter-.514)*vec3(.076,.067,.064);
    a+=glare(reading.gba);
    float vignette=1./square(1.+.532*d);
    vec3 hdr=a*power*vignette;
    vec3 y=film(hdr);
    outColor=vec4(y+grain(y),1.);
}
