precision highp float;
precision highp int;
precision highp sampler2D;
precision highp sampler3D;
precision highp sampler2DShadow;
layout(std140) uniform CameraBlock{ vec4 frame[50]; };
#define SOLAR_FILTER frame[40].xyz
#define DAYLIGHT frame[40].w
#define MOON frame[41].xyz
#define LUNAR_RADIUS frame[41].w
#define LUNAR_POLE frame[42].xyz
#define LUNAR_PRIME frame[43].xyz
#define LUNAR_EAST frame[44].xyz
#define HORIZON frame[44].w
#define RIGHT frame[0].xyz
#define TANF frame[0].w
#define UP frame[1].xyz
#define ASPECT frame[1].w
#define FORWARD frame[2].xyz
#define TIME frame[2].w
#define ZENITH frame[3].xyz
#define HEIGHT frame[3].w
#define SUN frame[4].xyz
#define SUNVIS frame[4].w
#define PAD frame[5].xyz
#define QUALITY frame[5].w
#define NORTH frame[6].xyz
#define LONGITUDE frame[6].w
#define ENGINE frame[7].xyz
#define FIRE frame[7].w
#define AXIS frame[8].xyz
#define STAGE frame[8].w
#define CENTRE frame[9].w
#define PRESSURE frame[10].w
#define SH_C frame[11].xyz
#define SH_R frame[11].w
#define SH_X frame[12].xyz
#define SH_D frame[12].w
#define JET_END frame[13].w
#define JET_SPREAD frame[17].z
#define SH_Y frame[13].xyz
#define NEAR frame[14].x
#define RES frame[14].yz
#define DISTANCE frame[14].w
#define TARGET frame[15].xyz
#define SIZE frame[15].w
#define F1 frame[16].x
#define J2 frame[16].y
#define J2S frame[16].z
#define ALTITUDE frame[16].w
#define EXPOSURE frame[17].x
#define MODE frame[17].y
#define SOLAR_ELEV frame[17].w
#define EQ frame[18].xyz
#define EAST frame[19].xyz
#define SITE frame[20].xyz
#define WATER_TIME frame[20].w
#define WATER_E frame[21].xyz
#define WAKE_SIZE frame[21].w
#define WATER_N frame[22].xyz
#define FALLING frame[22].w
#define VELOCITY_AXIS frame[23].xyz
#define SHOCK frame[23].w
#define PIXELS frame[24].x
#define SPEED frame[24].y
float outletPower(vec2 az){
    if(abs(az.x)>abs(az.y))return az.x>0.?frame[29].x:frame[29].z;
    return az.y>0.?frame[29].y:frame[29].w;
}

const float pi=3.14159265359,tau=6.28318530718,rEarth=6371000.;
const vec3 lum=vec3(.2126,.7152,.0722);
float sat(float a){return clamp(a,0.,1.);}
vec3 sat(vec3 a){return clamp(a,vec3(0.),vec3(1.));}
float square(float v){return v*v;}
float pow5(float a){return square(square(a))*a;}
float max3(vec3 v){return max(v.x,max(v.y,v.z));}
float min3(vec3 v){return min(v.x,min(v.y,v.z));}
float ss(float a,float b,float x){
    float u=sat((x-a)/(b-a));return u*u*(3.-2.*u);
}
// A short-lived brightening of gas at the base accompanies S-IC
// inboard cutoff. Times bound a reconstructed residual plume, based
// on the flight-film observations in D5-15796-1, section 4.1.
float residualGlow(float met){
    return ss(135.24,135.69,met)*ss(137.13,135.71,met);
}
float windowT(float a,float b,float c,float d){return ss(a,b,TIME)*ss(d,c,TIME);}
// Normalized film-gate offset for stratified spatial samples. All
// projections, including the optical path and ray passes, see one lens.
#define GATE frame[49].xy
#define SAMPLE_PHASE frame[49].z
#define FILM_FRAME frame[49].w
vec3 ray(vec2 uv){
    vec2 f=(2.*uv-1.+GATE)*vec2(ASPECT,1.)*TANF;
    return normalize(FORWARD+f.x*RIGHT+f.y*UP);
}
float hash12(vec2 p){
    vec3 q=fract(vec3(p.xyx)*vec3(.1031,.11369,.13787));
    q+=dot(q,q.yzx+19.19);
    return fract((q.x+q.y)*q.z);
}
float hash13(vec3 p){
    p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);
}
vec4 project(vec3 p){
    float z=dot(p,FORWARD);
    return vec4(vec2(dot(p,RIGHT)/(TANF*ASPECT),dot(p,UP)/TANF)-GATE*z,2.*NEAR-z,z);
}
vec3 shadowLocal(vec3 p,bool wide){
    vec3 axes=wide?vec3(481.,481.,694.):vec3(SH_R,SH_R,SH_D);
    return vec3(dot(p,SH_X),dot(p,SH_Y),-dot(p,SUN))/axes;
}
vec3 lightProject(vec3 p){return shadowLocal(p-SH_C,false);}
vec3 padProject(vec3 p){
    return shadowLocal(p-frame[27].xyz,true);
}
vec3 sunColor(){
    return SOLAR_FILTER*mix(vec3(4.92,4.43,3.92),vec3(6.37,6.15,5.93),ss(0.,38500.,HEIGHT));
}
float sceneRange(float depth){return NEAR/max(depth,1.e-12);}
float phase(float cosine,float g){
    float a=max(.0001,1.+g*g-2.*g*cosine);
    return (1.-g*g)/(4.*pi*a*sqrt(a));
}
uniform sampler3D noiseMap;
// Use an entire stratum, including the two ends. A contracted distribution
// creates visible rings at a grazing angle to an emissive surface.
float rayPhase(vec2 pixel){
    float rank=texelFetch(noiseMap,ivec3(ivec2(pixel)&ivec2(127),0),0).a;
    return fract((255.*rank+.5)/256.+SAMPLE_PHASE);
}
vec4 n4(vec3 p){return textureLod(noiseMap,p,0.);}
float fb(vec3 q){return n4(q).x;}
float fine(vec3 q){return n4(q).z;}
float noise2(vec2 xy){return n4(vec3(xy,.118)).x;}
vec3 atmosphericFog(vec3 color,float lengthM,vec3 rd,float elevation){
    float airDepth=exp(-max(HEIGHT+min(.46*lengthM*dot(rd,ZENITH),41000.),0.)*.000121);
    float depth=lengthM*airDepth;
    vec3 airLight=mix(vec3(.59,.729,.881),vec3(.268,.509,.912),ss(.03,.49,abs(elevation)));
    airLight*=.04+.96*SUNVIS;
    vec3 trans=exp(-vec3(.000029,.000035,.000048)*depth);
    return color*trans+airLight*(1.-trans);
}


// Find the chord of a finite jet. In the ray frame q.z measures distance
// downstream of the moving nozzle plane. The narrow near field resolves all
// five bells. Shown further out is the merged turbulent shear layer.
vec2 jetClip(vec3 ro,vec3 rd,float radius,float height,float slope,float baseZ){
    // Intersect a capped cone, including the case in which the camera
    // itself lies inside it. Shift the ray origin near the nozzle so the
    // quadratic retains precision when seen through the ground telephoto.
    float shift=-dot(ro,rd);
    vec3 p=ro+shift*rd;
    vec2 res=vec2(-shift,1.e9);
    if(abs(rd.z)>.0000001){
        vec2 h=(vec2(baseZ,height)-p.z)/rd.z;
        res=vec2(max(-shift,min(h.x,h.y)),max(h.x,h.y));
    }else if(p.z<baseZ||p.z>height)return vec2(1.,0.);
    float r=radius+slope*p.z;
    float k=slope*rd.z;
    float a=dot(rd.xy,rd.xy)-k*k,b=dot(p.xy,rd.xy)-r*k,c=dot(p.xy,p.xy)-r*r;
    if(abs(a)<1.e-6){
        if(b>1.e-7)res.y=min(res.y,-.5*c/b);
        else if(b< -1.e-7)res.x=max(res.x,-.5*c/b);
        else if(c>0.)return vec2(1.,0.);
    }else{
        float discriminant=b*b-a*c;
        if(discriminant<0.){
            if(a>0.)return vec2(1.,0.);
        }else{
            float q=-b-(b>=0.?1.:-1.)*sqrt(discriminant);
            float t0=q/a,t1=abs(q)>.0000001?c/q:t0;
            if(a>0.)res=vec2(max(res.x,min(t0,t1)),min(res.y,max(t0,t1)));
            else if(rd.z>0.)res.x=max(res.x,max(t0,t1));
            else res.y=min(res.y,min(t0,t1));
        }
    }
    res+=shift;
    return res;
}

vec2 planetUV(vec3 up){
    float longitude=atan(dot(up,EAST),dot(up,EQ))+LONGITUDE;
    return vec2(.5+longitude/tau,.5-asin(clamp(dot(up,NORTH),-1.,1.))/pi);
}

// Continue the shadow from the last boundary of the steam grid down
// to the observer's surface. The green channel stores sun transmittance.
float steamLight(vec3 rel,sampler3D first,sampler3D second){
    if(frame[25].w<=.0||frame[26].w>1.5)return 1.;
    vec3 low=frame[25].xyz;
    vec3 delta=low-rel;
    float u=max(0.,max(delta.x/SUN.x,delta.y/SUN.y));
    vec3 q=(rel+SUN*(u+frame[25].w*.64)-low)/frame[26].xyz;
    if(min3(q)<.0||max3(q)>1.)return 1.;
    float beam=mix(textureLod(first,q,0.).g,textureLod(second,q,0.).g,frame[20].x);
    return 1.-.947*(1.-beam)*exp(-frame[20].z*.077);
}

float decodeFire(float a){
    float s=square(a);
    return s/max(.011,1.-s);
}
// Directionally averaged radiant intensity, incident on opaque surfaces
// inside the moving steam grid. The alpha channel uses x = sqrt(I/(1+I)).
float steamFire(vec3 rel,sampler3D first,sampler3D second){
    if(frame[25].w<=.0||frame[26].w>1.5||TIME>17.)return 0.;
    vec3 q=(rel-frame[25].xyz)/frame[26].xyz;
    if(min3(q)<.0||max3(q)>1.)return 0.;
    float a=textureLod(first,q,0.).a;
    float b=textureLod(second,q,0.).a;
    return mix(decodeFire(a),decodeFire(b),frame[20].x);
}

// Axial distance from the S-IC plane, radius, and elapsed time. Density is
// relative to free-stream air. Water is kilograms per cubic metre, encoded
// as the square root of its concentration for the wispy periphery.
uniform sampler3D sonicMap;
vec4 shockHistory(vec3 q){
    vec3 uvw=vec3(length(q.xy)/38.4,clamp(q.z*2.,.5,239.5)/240.,(clamp((TIME-56.)*4.,.0,112.)+.5)/170.);
    return textureLod(sonicMap,uvw,0.);
}
vec2 transonic(vec3 q){
    vec2 lut=shockHistory(q).rg;
    return vec2(lut.x*lut.x*.0011,(lut.y-.5)/.821);
}
// Pull samples through the computed velocity field. An incoming parcel
// can pass through several compression fans before reaching the shoulder.
vec3 inflow(vec3 q){
    float frameTime=clamp((TIME-56.)*4.,.0,112.),halfRun=step(56.,frameTime);
    vec3 uvw=vec3(length(q.xy)/38.4,(120.*halfRun+clamp(q.z,.5,119.5))/240.,(113.5+frameTime-56.*halfRun)/170.);
    vec4 a=textureLod(sonicMap,uvw,0.);
    vec2 delta=(255.*(a.xz*256.+a.yw)-32768.)*vec2(1./2048.,1./1024.);
    vec2 foot=q.xy*(1.-delta.x/max(.01,length(q.xy)));
    return vec3(foot+(128.-q.z+delta.y)*frame[23].yz,q.z+frame[23].x-delta.y);
}
float dropletLoad(vec4 traces,float rh){
    float v=mix(traces.x,rh<.0?traces.z:traces.w,sat(abs(rh)));
    return v*v*.0011;
}
// Broad, gently tilted humidity strata crossed by the vehicle.
// Advect all three scales from the inflow plane so the small ripples
// sweep through the expansion and reach the aft part of the veil.
float moistAir(vec3 q,bool detail){
    vec4 history=shockHistory(q);
    if(history.w<.008)return .0;
    vec3 source=inflow(q);
    source.z+=dot(source.xy,vec2(.137,-.093));
    vec3 layers=n4(source*vec3(.00276,.00276,.0045)).xyz-.5;
    vec3 rolls=n4(source*vec3(.014,.014,.012)+layers*.048).yzx-.5;
    float humidity=dot(layers,vec3(1.242,.846,.973))+dot(rolls,vec3(.907,.753,.524));
    if(!detail)return dropletLoad(history,humidity);
    float outer=ss(5.4,14.9,length(q.xy));
    vec3 fine=n4(source*vec3(.039,.039,.035)+.073*rolls+.102*layers).zxy-.5;
    vec3 strand=n4(source*vec3(.134,.134,.091)+.112*fine+.13*rolls).xyz-.5;
    // Unresolved displacement is bounded near the impermeable wall.
    vec3 delta=(2.04*rolls+1.19*fine+.516*strand)*(.264+1.308*outer);
    float mass=dropletLoad(shockHistory(q+delta),humidity+.753*fine.y+.413*strand.x);
    float entrained=dot(fine,vec3(.892,1.473,.881))+dot(strand,vec3(.853,.631,1.034))+.847*rolls.y;
    return mass*clamp(1.+entrained*(.728+.893*outer),.029,2.835);
}
float dropletShadow(vec3 p,vec3 lightDir){
    // Midpoints of successively wider cells. Use the same transported
    // parcel state on the vehicle paint and in the scattering integral.
    if(QUALITY<1.5){
        return 5.41*transonic(p+lightDir*2.6).x+6.164*transonic(p+lightDir*8.39).x+
            9.58*transonic(p+lightDir*16.6).x;
    }
    return 1.286*moistAir(p+lightDir*.643,false)+2.032*moistAir(p+lightDir*2.302,false)
        +3.371*moistAir(p+lightDir*5.0035,false)+4.768*moistAir(p+lightDir*9.073,false)
        +6.657*moistAir(p+lightDir*14.786,false)+8.*moistAir(p+lightDir*22.114,false);
}
