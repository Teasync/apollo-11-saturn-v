in vec2 uv;
layout(location=0) out vec4 outColor;
#ifdef CLOUD_PASS
layout(location=1) out vec4 throughput;
#elif defined(AERIAL)
uniform sampler2D cloudLight,cloudPass;
#endif
uniform sampler2D earthMap,countyMap,districtMap,turfMap,lagoonMap,regionMap,nightMap,shadeMap;
#include "weather.glsl"
uniform sampler3D weatherField,shadeSteamA,shadeSteamB;
uniform highp sampler2DArray dynamics;
uniform sampler2DShadow shadowMap;

// Ray/shell distances, kilometres. Use the factored polynomial at low
// altitude to avoid cancellation between the observer and the local surface.
const float Re=6371.,Ra=6471.;
const vec3 rayleigh=vec3(.005802,.013558,.03310);
const vec3 mie=vec3(.01424,.01466,.01510);
const vec3 ozone=vec3(.000433,.000718,.000283);
const vec3 solarPower=vec3(9.98,11.74,13.17);
float hitShell(float h,float m,float sh,bool farSide){
    float b=(Re+h)*m;
    float c=(h-sh)*(2.*Re+h+sh);
    float disc=b*b-c;
    if(disc<0.)return -1.;
    float root=sqrt(disc);
    if(farSide)return -b+root;
    return b<0.?c/(-b+root):(-b-root);
}
// The coordinate maps are shared with tools/atmosphere.cpp. Both
// hemispheres are continuous at the point of closest approach.
vec3 airSample(vec2 uv,float layer){
    return textureLod(dynamics,vec3((sat(vec3(uv,0.)).xy*127.+.5)/128.,layer),0.).rgb;
}
vec3 moment(vec2 uv,float layer){
    vec3 f=(airSample(uv,layer)*255.-128.)/127.;
    return f*abs(f)*.03125;
}
vec3 illumination(float alt,float m){
    float h=-sqrt(alt*(2.*Re+alt))/(Re+alt);
    float m0=m-h;
    if(m0<-.004575)return vec3(0.);
    vec2 st=vec2(sqrt(max(.0,m0)/(1.-h)),sqrt(alt*.01));
    vec3 tau=airSample(st,16.);
    return tau*tau*ss(-.004575,.004575,m0);
}
vec3 multipleScatter(float alt,float m,float nu,float z,vec3 molecular,vec3 marine){
    // Diffuse angular moments in the local meridian. Keep the dipole
    // and the traceless quadrupole where the Mie phase is forward-peaked.
    float s=.414+(m<0.?-.414*sqrt(-m/.481):.586*sqrt(m));
    vec2 st=vec2(s,sqrt(alt*.01));
    vec3 j=airSample(st,17.);
    j*=j*.0625;
    if(QUALITY<1.5)return (molecular+marine)*j;
    float x=clamp((nu-z*m)*inversesqrt(max(.000001,1.-m*m)),-1.,1.);
    float yy=1.-x*x-z*z;
    vec3 f=moment(st,18.)*x+moment(st,19.)*z;
    vec3 d=(x*x-yy)*moment(st,20.)+(z*z-yy)*moment(st,21.)+(2.*x*z)*moment(st,22.);
    return max(vec3(0.),molecular*(j+.75*d)+marine*(j+2.286*f+4.35483*d));
}
vec3 atmosphere(vec3 rd,float start,float stop,float h,float mu,out vec3 trans){
    vec3 radiance=vec3(0.);
    trans=vec3(1.);
    float u=dot(rd,SUN);
    float rPhase=.0596831*(1.+u*u);
    float mPhase=phase(u,.762);
    // Locate cells in the dense, low atmosphere even when the eye is
    // thousands of kilometres away and the ray grazes the limb.
    int samples=QUALITY>2.5?42:QUALITY>1.5?22:QUALITY>.5?14:9;
    float b=(Re+h)*mu;
    float closest=clamp(-b,start,stop);
    float left=sqrt(closest-start),right=sqrt(stop-closest);
    float total=left+right;
    float t0=start;
    vec3 centre=ZENITH*(Re+h)+rd*closest;
    for(int i=0;i<42;i++){
        if(i==samples||max3(trans)<.00061)break;
        float offset=float(i+1)*(total/float(samples))-left;
        float t1=closest+offset*abs(offset);
        float ds=t1-t0;
        float t=.5*(t0+t1);
        t0=t1;
        vec3 p=centre+(t-closest)*rd;
        float r=length(p);
        float alt=max(0.,r-Re);
        float sun=dot(p,SUN)/r;
        vec3 scatterR=rayleigh*exp(-alt/8.);
        vec3 scatterM=mie*(.69*exp(-alt/.689)+.31*exp(-alt/1.89));
        vec3 ext=scatterR+1.087*scatterM+ozone*max(0.,1.-abs(alt-25.)/15.);
        vec3 source=illumination(alt,sun)*(rPhase*scatterR+mPhase*scatterM);
        source+=multipleScatter(alt,sun,u,(b+t)/r,scatterR,scatterM);
        vec3 pass=exp(-ds*ext);
        radiance+=source*trans*(1.-pass)/max(ext,vec3(.000000001));
        trans*=pass;
    }
    return radiance*solarPower;
}
// The three pressure integrals retain cloud fraction separately from
// extinction. Reconstruct an intermittent medium within each 0.25 degree
// cell and integrate the sunlight and the camera beam through it.
const float cloudBottom=.39,cloudTop=15.5;
float occupancy(float fraction,float noise,float filterWidth){
    // Normal CDF approximation for a sum of independent eddies. Wide
    // pixels see the expected coverage, rather than a thresholded mask.
    float u=1./(1.+exp(-noise*1.721));
    float actual=ss(u-filterWidth,u+filterWidth,fraction);
    return mix(actual,fraction,ss(.17,.49,filterWidth));
}
float waterPath(vec3 p,float alt,float pixel,bool lightRay){
    if(alt<cloudBottom||alt>cloudTop)return .0;
    vec3 up=normalize(p);
    // A small displacement of the analysis grid by a solenoidal velocity
    // field breaks the square edges of frontal systems and convective cells.
    vec3 point=up*Re;
    vec3 roll=n4(point*.000816+vec3(.176,.318,.1)).rgb-.5;
    vec3 cell=n4(point*.00413+.067*roll).rgb-.5;
    vec3 deflect=roll*21.7+cell*12.31;
    Column w=airColumn(normalize(point+deflect),alt,max(.0,log2(pixel/28.34)));
    vec3 tau=columnDepth(w);
    if(max3(tau)<.006)return .0;
    float coastal=ss(38.,238.,length(p-vec3(.0,Re,.0)));
    tau*=mix(vec3(.102,.087,.087),vec3(1.),coastal);
    vec3 fractions=max(vec3(.025),vec3(w.lower.yw,w.upper.y));
    // Overlap a low deck and middle convection. Follow a continuous
    // column when the middle layer is optically thick.
    float towers=ss(1.7,14.,tau.y);
    float lowZ=clamp(w.upper.w*3.75,1.11,3.53);
    float highZ=clamp(w.upper.z*15.21,7.28,13.51);
    float lowH=.461+.717*ss(.311,14.,tau.x)+.38*towers;
    float highH=1.08+.72*ss(.208,4.5,tau.z);
    if(alt<lowZ-lowH-1.05&&alt<2.4)return .0;
    vec3 wind=w.wind;
    vec3 basis=normalize(wind+vec3(.000002,.000003,.000001));
    vec3 q=point-wind*(TIME-7200.);
    vec3 r=point+deflect*1.59;
    // Use a finite eddy life so fine-scale features do not stretch for
    // four hours with the resolved winds.
    vec3 parcel=mix(q,r,.847);
    vec3 col=parcel*.0142+cell*.114+roll*.186;
    vec3 fold=n4(col+up*(.014*alt)).rgb-.5;
    float group=dot(cell,vec3(.712,.478,.317));
    float narrow=dot(fold,vec3(.718,.548,.429));
    float tuft=.0;
    if(pixel<7.&&(!lightRay||pixel<1.)){
        vec3 knot=n4(parcel*.0522+.139*fold+.27*roll+up*(.089*alt)).rgb-.5;
        tuft=dot(knot,vec3(.636,.542,.312))*ss(7.,.89,pixel);
        if(!lightRay&&pixel<1.4)
            tuft+=.747*(fb(parcel*.1936+.131*knot+up*(.196*alt))-.5)*ss(1.4,.16,pixel);
    }
    float grain=narrow+.713*tuft;
    float filterWidth=.044+.367*ss(.47,29.,pixel)+(lightRay?.036:.0);
    // A droplet scatters most of its light into a narrow forward lobe.
    // Use the conservative two-stream cloud albedo tau/(tau + 7.7)
    // as the vertical loss of the forward and diffuse transmitted beam.
    // In a distant pixel average transmission across the clear and
    // cloudy subcolumns before converting back into an extinction.
    vec3 local=tau/(7.7*fractions);
    vec3 resolved=log(1.+local);
    vec3 mean=-log(1.-fractions*local/(1.+local))/fractions;
    vec3 depth=mix(resolved,mean,ss(3.,30.,pixel));
    if(lightRay)depth*=1.782;
    float opacity=.0;
    if(alt<lowZ+lowH+1.07&&tau.x>.01){
        // Cumulus streets form along the wind. Retain rounded convective
        // caps and a comparatively level condensation base.
        vec3 along=basis*dot((cell*23.8+fold*4.3),basis);
        float street=fb((parcel-along)*.00717+cell*.063)-.5;
        float lumps=.523*group+.644*narrow+.5*tuft+.28*street+.23*roll.x;
        float share=occupancy(fractions.x,lumps*5.39,filterWidth);
        float base=lowZ-lowH+.231*roll.x+.28*cell.x;
        float cap=lowZ+lowH+.334*group+1.91*grain+.177*street;
        float bell=ss(base-.287,base+.264,alt)*ss(cap+.406,cap-.276,alt);
        float extinction=depth.x/(1.95*lowH+.089);
        opacity=share*bell*extinction*(.943+.79*grain);
    }
    if(alt>2.4&&alt<8.7&&tau.y>.01){
        float lumps=group*.68+narrow*.55+.41*tuft+.352*roll.y;
        float frac=occupancy(fractions.y,lumps*5.69,filterWidth);
        float sigma=1.15+.642*towers;
        float vertical=exp(-square((alt-5.12-.633*cell.y-1.28*grain)/sigma));
        opacity+=frac*vertical*depth.y/(1.774*sigma)
                *ss(2.4,3.18,alt)*ss(8.7,7.71,alt);
    }
    if(alt>4.7&&tau.z>.009){
        // Ice filaments are longer than the convective streets below them.
        vec3 lines=n4(parcel*.00531+.046*roll+.039*cell).rgb-.5;
        float veil=.762*dot(lines,vec3(.638,.524,.428))+.412*group+.42*grain;
        float frac=occupancy(fractions.z,veil*5.78,filterWidth+.07);
        float z=(alt-highZ-.74*cell.z-.869*grain)/highH;
        opacity+=depth.z/(1.77245*highH)*exp(-z*z)*frac*ss(4.7,6.29,alt)*(.953+.433*grain);
    }
    return max(.0,opacity)*ss(cloudBottom,.761,alt)*ss(cloudTop,cloudTop-.867,alt);
}
float cloudBeam(vec3 origin,float alt,float cosine,float pixel,bool surface){
    float end=min(56.,(cloudTop-alt)/max(.036,cosine));
    if(end<=.0)return 1.;
    int steps=surface?(QUALITY>2.5?17:QUALITY>1.5?10:5):(QUALITY>2.5?6:QUALITY>1.5?4:2);
    float depth=.0,prev=.0;
    for(int i=0;i<17;i++){
        if(i>=steps||depth>6.)break;
        float f=float(i+1)/float(steps);
        float next=end*f*mix(f,1.,surface?.362:.096);
        float s=mix(prev,next,.512);
        float h=alt+s*(cosine+.0000785*s);
        depth+=waterPath(origin+SUN*s,h,pixel,true)*(next-prev);
        prev=next;
    }
    return exp(-depth*.83);
}
// Integrate the view, the in-scattered beam and the mean scattering
// distance together. Air between the sensor and cloud top is applied
// afterwards, so white towers projecting over the limb keep their relief.
vec3 orbitalClouds(vec3 rd,vec3 bg,float h,float mu,float groundT,float j,
                   inout float airEnd){
    float top=h<cloudTop?.0:hitShell(h,mu,cloudTop,false);
    if(top<.0)return bg;
    float low=groundT>.0?hitShell(h,mu,cloudBottom,false):hitShell(h,mu,cloudTop,true);
    if(low<=top)return bg;
    vec3 start=ZENITH*(Re+h);
    vec3 center=start+rd*mix(top,low,.63);
    float incidence=sat(-dot(normalize(center),rd));
    float f=mix(top,low,.36)/PIXELS;
    float pixel=clamp(f*inversesqrt(max(.073,incidence)),.003,147.);
    vec3 cape=vec3(.0,Re,.0);
    float k=length(center-cape);
    float weight=ss(8.3,23.2,h)*(1.-.94*ss(199.,19.,k)*ss(182.,45.,h));
    if(weight<.001)return bg;
    float dist=low-top;
    float elevation=dot(normalize(center),SUN);
    float ambient=ss(-.109,.178,elevation);
    bool day=elevation>-.16;
    float trans=1.,moment=0.,pos=top;
    vec3 light=vec3(.0);
    float size=QUALITY>2.5?.268:QUALITY>1.5?.432:QUALITY>.5?.866:1.42;
    size+=min(1.11,pixel*.051);
    float limit=QUALITY>2.5?91.:QUALITY>1.5?53.:QUALITY>.5?26.:14.;
    limit*=mix(1.,.487,ss(7.,29.,pixel));
    int steps=int(clamp(ceil(dist/size),min(7.,limit),limit));
    float muSun=dot(rd,SUN);
    float forward=phase(muSun,.684)+.42*phase(muSun,-.364);
    float jitter=mix(.419,.581,j);
    float last=-100.,shadow=1.;
    for(int i=0;i<91;i++){
        if(i>=steps||trans<.006)break;
        float u=float(i+1)/float(steps);
        float end=top+dist*u*(1.+(1.-u)*.554*ss(.04,.21,incidence));
        float dd=end-pos,s=mix(pos,end,jitter);
        pos=end;
        vec3 p=start+rd*s;
        float a=length(p)-Re;
        float matter=waterPath(p,a,pixel,false);
        if(matter<.00081)continue;
        float pass=exp(-matter*dd);
        float viewWeight=trans*(1.-pass);
        if(day){
            float el=dot(p,SUN)/(Re+a);
            float separation=QUALITY>2.5?.426:QUALITY>1.5?.939:1.481;
            float beamWeight=ss(.002,.061,viewWeight);
            if(beamWeight>.0&&s-last>separation){
                shadow=cloudBeam(p,a,el,pixel,false);
                last=s;
            }
            float vis=mix(1.,shadow,ss(last+separation*2.8,last,s));
            float high=ss(1.,10.7,a);
            float warm=ss(-.064,.147,el);
            float lum=pow(sat(.03+.97*el),.72)*ss(-.067-.005*high,.048,el);
            float granulation=fb(p*.00906+vec3(.0,.047*TIME*.001,.0));
            float scatter=(.238+.327*sqrt(vis)+.583*vis)*(.816+.289*granulation);
            scatter*=1.+(forward-.061)*1.67;
            vec3 direct=mix(vec3(1.113,.389,.146),vec3(1.037,.996,.961),warm);
            vec3 energy=vec3(.071,.097,.138)*(.718+.31*high+.433*vis)*ss(-.104,.211,el);
            energy+=direct*lum*scatter*(.664+.097*high+.249*sat(matter));
            light+=energy*viewWeight;
        }
        moment+=s*viewWeight;
        trans*=pass;
    }
    float opacity=1.-trans;
    float night=1.-ambient;
    light+=vec3(.00151,.00217,.00387)*night*opacity;
    float groundShade=1.;
    if(day&&groundT>.0&&trans>.002&&elevation>-.022)
        groundShade=mix(1.,cloudBeam(start+rd*groundT,.0,elevation,pixel,true),ss(-.022,.065,elevation));
    vec3 shade=mix(vec3(.204,.319,.437),vec3(1.),groundShade);
#ifdef CLOUD_PASS
    throughput=mix(vec4(1.),vec4(shade*trans,trans),weight);
#endif
    vec3 back=bg*trans*shade;
    airEnd=mix(airEnd,moment+airEnd*trans,weight);
    return mix(bg,back+light,weight);
}
#include "waves.glsl"
// An anisotropic Beckmann distribution for the unresolved normal field.
// The second distribution represents the less numerous steep facets.
// Both integrate to one in projected area. G bounds the visible facets
// at grazing angles. The calling pass applies the solar irradiance.
float glitter(vec3 ray,vec3 n,vec3 across,vec2 rough){
    vec3 h=normalize(SUN-ray);
    float nh=dot(n,h),vh=sat(dot(h,SUN));
    float nv=dot(n,-ray),nl=dot(n,SUN);
    if(nh<.53||min(nv,nl)<.0001)return .0;
    vec3 b=normalize(cross(n,across));
    vec3 a=cross(b,n);
    vec2 slope=vec2(dot(h,a),dot(h,b))/(nh*rough);
    float q=dot(slope,slope);
    float d=(.867*exp(-q)+.133*.274*exp(-q*.274))/(pi*rough.x*rough.y*square(nh*nh));
    float r=square(rough.y);
    float gv=nv+sqrt(nv*nv*(1.-r)+r);
    float gl=nl+sqrt(nl*nl*(1.-r)+r);
    return d*seaFresnel(vh)*nl/max(.0001,gv*gl);
}
// Evaluate the sky in the reflected direction. At the Cape sample the
// same three-dimensional cumulus and direct-sun field as the eye ray.
// Aggregate the thin drops along the reflected path to keep the
// reflection stable at long distances and at the horizon.
vec3 seaSky(vec3 v,vec3 up,vec2 p,float footprint,float local){
    float y=sat(dot(up,v));
    float c=sat(dot(v,SUN));
    vec3 sky=mix(vec3(.56,.724,.919),vec3(.041,.173,.413),pow(y,.487));
    sky+=vec3(.133,.119,.099)*exp((c-1.)*6.83);
    float weather=local*ss(.073,.223,y)*ss(67.,18.,footprint);
    if(weather<.003)return sky;
    vec2 wind=vec2(.00142,.00256)*TIME;
    float opacity=0.,brightness=0.;
    int count=QUALITY>2.5?9:QUALITY>.5?5:3;
    float stepSize=1.68/float(count);
    for(int i=0;i<9;i++){
        if(i>=count||opacity>.964)break;
        float h=1.14+stepSize*(float(i)+.5);
        vec3 q=vec3(p.x*.001+wind.x,h,p.y*.001+wind.y);
        q.xz+=v.xz*(h/y);
        q.x+=(h-1.4)*.112;
        if(QUALITY>1.5)q+=vec3(.713,.166,.721)*(n4(q*.061).xyz-.5);
        vec3 st=vec3(q.xz/24.+.5,(q.y-1.04)/2.4);
        vec2 field=textureLod(weatherField,st,0.).rg;
        float depth=ss(.137,1.09,field.r)*stepSize*4.56/y;
        float w=(1.-opacity)*(1.-exp(-depth));
        opacity+=w;
        brightness+=w*field.g;
    }
    vec3 reflectedCloud=vec3(.173,.223,.284)*opacity+vec3(.912,.864,.826)*brightness;
    return sky+(reflectedCloud-sky*opacity)*weather*exp(-.058*1.6/y);
}
// Reflect the actual ballistic spray volume in the ocean. The .g and
// .b channels are direct and diffuse visibility integrated down to sea
// level by the C++ solver. The shadow travels with the falling curtain.
vec3 reflectedSpray(vec3 start,vec3 ray,vec3 sky,out vec2 light){
    vec3 lo=frame[25].xyz,size=frame[26].xyz;
    light=vec2(1.);
    vec3 st=(start-lo)/size;
    if(max(abs(st.x*2.-1.),abs(st.z*2.-1.))<.998){
        vec3 p=vec3(st.x,max(.5/56.,st.y),st.z);
        vec2 wash=textureLod(shadeSteamA,p,0.).gb;
        light=mix(vec2(1.),wash,ss(.983,.864,max(abs(st.x*2.-1.),abs(st.z*2.-1.))));
    }
    vec3 up=cross(WATER_N,WATER_E);
    vec3 dir=vec3(dot(ray,WATER_E),dot(ray,up),dot(ray,WATER_N));
    if(dir.y<.004)return sky;
    vec3 inv=mix(vec3(-1.),vec3(1.),step(vec3(.0),dir))/max(vec3(.0000001),abs(dir));
    vec3 a=(lo-start)*inv,b=(lo+size-start)*inv;
    float enter=max(.0,max3(min(a,b))),leave=min3(max(a,b));
    if(leave<=enter)return sky;
    int steps=QUALITY>2.5?21:QUALITY>1.5?14:8;
    float stride=(leave-enter)/float(steps);
    float s=enter+stride*.422;
    float g=phase(dot(ray,SUN),.693);
    vec3 sum=vec3(0.);
    float trans=1.;
    for(int i=0;i<21;i++){
        if(i>=steps||trans<.023)break;
        vec3 uvw=st+dir*(s/size);
        vec3 spray=textureLod(shadeSteamA,uvw,0.).rgb;
        float absorb=1.-exp(-stride*spray.r*1.17);
        vec3 value=vec3(.076,.118,.203)*(.573+1.219*spray.b);
        value+=vec3(1.218,1.121,1.022)*(.07+.973*spray.g)*(.779+.417*g);
        sum+=value*trans*absorb;
        trans*=1.-absorb;
        s+=stride;
    }
    return sum+trans*sky;
}
vec3 openWater(vec3 rd,float dist,vec3 n,vec3 albedo,float pixel){
    vec3 rel=dist*rd-SITE;
    vec2 initial=vec2(dot(rel,WATER_E),dot(rel,WATER_N));
    vec2 d=vec2(dot(rd,WATER_E),dot(rd,WATER_N));
    float incidence=sat(dot(n,-rd));
    float area=pixel*(FILM_FRAME>.5?.562:1.);
    vec2 p;
    vec4 w=seaIntersection(initial,d,incidence,area,dist,p);
    vec3 broad=n4(vec3(p*.000436,TIME*.00011)).rgb-.5;
    vec3 narrow=n4(vec3((p+.16*TIME)*vec2(.019,.024),TIME*.0483)+broad*.593).rgb-.5;
    vec3 ripples=n4(vec3(p*.243,TIME*.173)+.113*narrow).rgb-.5;
    vec2 perturb=waveSlope(p,w,area);
    float foam=0.,plunge=0.,bubbles=0.;
    float footprint=length(p);
    if(WATER_TIME>-.191&&footprint<192.){
        vec2 trail=frame[24].zw;
        float elapsed=max(.0,WATER_TIME);
        vec2 drift=vec2(.63,-.16)*elapsed;
        vec2 local=p-drift-w.xy*(4.16*ss(.07,2.83,elapsed));
        float u=clamp(dot(local,trail)/max(.01,dot(trail,trail)),-1.,1.);
        float age=max(.0,WATER_TIME-u*.173*WAKE_SIZE+.018);
        vec2 delta=local-trail*u;
        footprint=length(delta);
        vec2 radial=delta/max(.01,footprint);
        // Pull the wake back with the ring current. Neighbouring
        // parcels leave narrow tongues of foam as the
        // wind transports the lighter spray away from the strike.
        float entrained=ss(.041,3.91,age);
        vec2 ray=local/max(1.41,length(local));
        vec3 jet=n4(vec3(.214*ray,.411+u*.131)).rgb-.5;
        vec2 displaced=local-(1.-exp(-age*.73))*(.726*delta+ray*jet.r*6.);
        vec3 flow=n4(vec3(displaced*.0154,.037)).rgb-.5;
        vec3 frothMap=n4(vec3(local*.0217+flow.xy*.137+jet.xy*.121,.173)).rgb-.5;
        float wave=footprint+.661*narrow.x+.193*ripples.y
                  +entrained*(23.53*jet.r+13.61*flow.g+7.21*frothMap.r);
        wave=max(.0,wave);
        float front=WAKE_SIZE*(3.7+7.45*sqrt(age)+2.59*age);
        float radius=wave-front;
        float ageWeight=ss(.311,2.86,age);
        float uneven=clamp(.944+ageWeight*(2.28*flow.r+1.85*frothMap.r+1.43*jet.g),.074,1.081);
        float level=ss(.0,.263,age)*ss(9.1,3.39,age);
        float outer=ss(9.7+age*.753,.0,abs(radius));
        float core=ss(front+2.1,front-6.,wave);
        // A raised crown surrounds a depressed cavity. Superimpose two
        // decaying gravity wave trains travelling out along its normal.
        vec2 k=vec2(.904,2.62)/WAKE_SIZE;
        vec2 omega=sqrt(9.80665*k);
        vec2 train=cos(k*wave-omega*age+vec2(.13,.96));
        float wake=.364*outer*radius*exp(-.113*radius*radius);
        wake+=dot(train,vec2(.124,.073))*ss(16.,1.,abs(radius+3.14));
        perturb-=radial*level*wake*uneven;
        perturb+=level*(core+outer*.42)*(.187*ripples.xz+.23*narrow.yz);
        plunge=ss(3.4,.804,age)*ss(.03,.214,age)*core;
        float froth=sat(.498+1.118*narrow.z+.871*ripples.y+1.131*flow.b+.842*frothMap.y);
        float swirl=.813+.542*flow.x+.932*frothMap.g+.226*ripples.x;
        float rim=ss(4.61+age*.326,.1,abs(radius+.719));
        float white=level*(outer*.481+rim*.618+core*.646)*froth;
        white+=.178*core*ss(.07,.215,age)*ss(3.,.472,age);
        foam=sat(white*uneven);
        bubbles=sat((1.064*core+.269*outer+ss(12.,.9,abs(radius+5.))*.313)
                      *ss(.014,.32,age)*ss(10.51,3.4,age)*swirl*sqrt(uneven));
    }
    vec3 norm=normalize(n-WATER_E*perturb.x-WATER_N*perturb.y);
    float v=sat(dot(norm,-rd));
    float alpha=.052+.033*ss(.076,.342,area)+.055*ss(.46,4.31,area)+.036*broad.y;
    float spec=glitter(rd,norm,WATER_E,vec2(.941,1.057)*alpha);
    float fr=seaFresnel(v);
    vec3 refl=reflect(rd,norm);
    vec3 skyColor=seaSky(refl,n,p,pixel,.0);
    float sky=sat(dot(refl,n));
    skyColor+=vec3(.131,.176,.221)*ss(.55,.76,fb(refl*1.21))*ss(.1,.52,sky);
    vec2 beam=vec2(1.);
    if(frame[26].w>1.5&&footprint<216.&&frame[25].w>.0)
        skyColor=reflectedSpray(vec3(p.x,w.z,p.y),refl,skyColor,beam);
    float chop=ss(.128,.362,length(w.xy)+.167*narrow.z+.372*w.w)*ss(-.06,.57,w.z);
    float crest=ss(.344,.867,chop+.594*ripples.y+.472*narrow.y)*ss(5.,.042,area);
    vec3 scatter=vec3(.0016,.0268,.041)*(1.127+1.27*broad.z+.184*w.z);
    scatter+=vec3(.009,.058,.066)*ss(-.21,.811,w.z)*ss(.019,.231,length(perturb))*.71;
    scatter=mix(scatter,vec3(.034,.218,.198)*(.811+.57*narrow.g),bubbles*.817);
    float white=sat(.352*crest+foam);
    vec3 water=(1.-fr)*scatter+fr*skyColor*.709;
    water+=vec3(2.26,2.125,2.02)*min(16.,spec);
    water=mix(water,vec3(.61,.724,.762)*(.94+.416*narrow.z+.232*ripples.x),white);
    vec3 shade=mix(vec3(.146,.204,.278)*(.46+.54*beam.y),vec3(1.),beam.x);
    water*=shade*(1.-.247*plunge);
    if(dist<1200.&&WATER_TIME<.29){
        vec3 contact=rd*dist+(p.x-initial.x)*WATER_E+(p.y-initial.y)*WATER_N+n*w.z;
        vec3 s=lightProject(contact);
        float edge=max(abs(s.x),abs(s.y));
        if(edge<.999&&s.z>-.998){
            vec3 uvw=s*.5+.5;
            uvw.z=min(uvw.z-.00046,.99991);
            // A 0.004575 radian solar semi-angle produces a wider
            // penumbra when the hardware is still high above the water.
            float radius=.004575*max(2.,dot(SH_C-contact,SUN))/(2.*SH_R);
            float shadow=.0;
            vec2 penumbra=vec2(radius,0.);
            int rays=QUALITY>1.5?11:5;
            for(int k=0;k<11;k++){
                if(k>=rays)break;
                float x=(float(k)+.5)/float(rays);
                shadow+=texture(shadowMap,uvw+vec3(penumbra*sqrt(x),0.));
                penumbra=mat2(-.737369,.67549,-.67549,-.737369)*penumbra;
            }
            shadow/=float(rays);
            water*=1.-.58*(1.-shadow)*ss(420.,61.,HEIGHT)*ss(1.,.91,edge)*ss(.29,.064,WATER_TIME);
        }
    }
    float fog=ss(14500.,171000.,dist);
    return mix(water,albedo,fog);
}
float interior(vec2 a,float margin){
    vec2 f=min(a,1.-a);
    return ss(.003,margin,min(f.x,f.y));
}
// Shallow surf on the Atlantic and short, wind-limited waves in the
// lagoons. Directionally broaden the reflected solar disk as progressively
// shorter waves fall below the pixel footprint.
vec3 coastalWater(vec3 rd,vec3 normal,vec3 p,float pixel,float shore,float nearCoast,vec3 remote,vec3 bed){
    float open=ss(-17.,1.9,shore);
    vec2 surf=vec2(.827*p.x-.562*p.z,.562*p.x+.827*p.z);
    vec3 q=vec3(surf*vec2(.000477,.000167),TIME*.000748+dot(surf,vec2(.000173,.000114)));
    vec3 drift=n4(q*.207+vec3(0.,0.,q.x*.026)).rgb-.5;
    vec3 roll=n4(q+drift*.321).xyz-.5;
    q.xy=mat2(.613,.79,-.79,.613)*q.xy;
    vec3 ripple=n4(vec3(q.xy*vec2(7.42,6.16),TIME*.00312)+roll*.231).xyz-.5;
    vec3 fine=n4(vec3(surf*vec2(.023,.011)+vec2(TIME*.031,.0),TIME*.0186)+ripple*.191).rgb-.5;
    float shallow=ss(181.,-32.,shore);
    float breaker=0.;
    if(open>.01&&shallow>.01&&pixel<31.){
        // The cross-shore wave number increases approaching the beach.
        // The orbital speed and water depth limit crest height before
        // the sheets break, leaving a slower and less coherent swash.
        float x=shore*(.0173+.008*shallow)+roll.y*1.817+ripple.y*.717+fine.g*.267;
        float wave=cos(tau*(x+TIME*.141));
        float train=cos(tau*(x*.681+TIME*.119+.741*ripple.z));
        float breakerLine=wave+.42*train+.416*roll.x+.25*ripple.y;
        float front=ss(.376,1.174,breakerLine)*(.516+.55*shallow);
        float foam=ss(.265,.883,.46+.71*fine.r+.362*ripple.x+.249*roll.z);
        breaker=shallow*(front*.653+foam*.413+ss(15.,-1.,shore)*.61);
        breaker=mix(breaker,.154*shallow,ss(6.,31.,pixel));
    }
    // Screen-space footprint and the four RMS slopes used by the C++
    // spectrum set the split between explicit normals and solar spread.
    // A sheltered arm has short fetch and does not carry Atlantic swell.
    float reach=pixel*(FILM_FRAME>.5?.404:.926);
    vec4 wave=vec4(0.);
    if(reach<151.&&open>.0)wave=swell(p.xz,max(.011,reach))*ss(151.,61.,reach);
    float sheltered=1.-open;
    float wind=clamp(1.+.553*drift.z+.592*roll.x+.349*ripple.x,.627,1.376);
    wind=mix(1.,wind,ss(331.,27.,pixel));
    vec2 slope=wave.xy*1.07;
    slope+=.052*drift.xy+.073*roll.xy+.077*ripple.xy*ss(45.,7.,pixel);
    slope+=.118*fine.xy*ss(5.,.758,reach);
    slope*=wind*ss(403.,31.,pixel);
    vec4 missing=vec4(ss(7.,47.,reach),ss(1.,8.16,reach),ss(.134,1.1,reach),ss(.014,.179,reach));
    float variance=.000736+dot(vec4(.001024,.005476,.006084,.005184),missing);
    vec2 alpha=vec2(.943,1.054)*max(.019,sqrt(variance)*wind);
    if(sheltered>.0){
        // Use the same short waves and moving gusts as the reflection
        // camera. Long Atlantic waves cannot pass the barrier beach.
        // The CPU dispatch uses the same visibility bounds in metres.
        vec3 gust,packet;
        vec2 warp;
        float energy=pondGust(p.xz,gust,packet,warp);
        energy=mix(1.,energy,ss(75.,7.,pixel))*(1.-.515*bed.z);
        vec3 resolved=vec3(ss(2.37,.355,reach),ss(.536,.085,reach),ss(.122,.014,reach));
        resolved*=ss(7900.,4100.,HEIGHT)*ss(15500.,9800.,length(PAD.xz));
        vec2 lake=vec2(0.);
        if(resolved.x>.0){
            vec4 shortWave=pondAt(p.xz+warp,max(.011,reach),resolved);
            lake=shortWave.xy*(1.+.91*clamp(shortWave.w,-.37,.58));
        }
        // The wind arrives in bands across the open parts of a basin.
        // Windward streaks perturb the mean slope of wave groups. Fade
        // them before their crests cover less than a pixel.
        vec2 air=p.xz+TIME*vec2(-.196,1.24);
        air+=vec2(.161*air.y,-.161*air.x)+drift.xy*86.;
        vec3 bands=n4(vec3(air*vec2(.00126,.000225)+.097*roll.xy,.29)).rgb-.5;
        vec3 rows=n4(vec3(air*vec2(.0037,.000789)+.084*bands.xy,.331)).rgb-.5;
        energy*=clamp(1.+1.56*bands.x+1.027*rows.z,.46,1.53);
        lake+=.081*gust.xy*ss(58.,2.,pixel)+.096*packet.xy*ss(13.,1.,pixel)
              +.052*roll.xy*ss(168.,25.,pixel)+.064*bands.xy*ss(75.,8.,pixel)
              +.112*rows.xy*ss(29.,2.,pixel);
        vec3 cap=n4(vec3(air*vec2(.00431,.00827)+.172*bands.xy+.113*rows.zy,
                         .21+.024*TIME)).rgb-.5;
        lake+=.077*cap.xy*ss(14.,1.,pixel);
        slope=mix(slope,lake*energy,sheltered);
        float residual=dot(vec3(.000676,.001369,.000576),1.-resolved*resolved);
        vec2 width=sqrt(vec2(.000124,.000162)+vec2(.702,1.298)*residual);
        alpha=mix(alpha,max(vec2(.009),width*energy),sheltered);
    }
    vec3 n=normalize(normal-vec3(slope.x,0.,slope.y));
    float v=sat(dot(n,-rd));
    float spec=glitter(rd,n,vec3(.959,0.,.283),alpha);
    vec3 reflected=reflect(rd,n);
    vec3 sky=seaSky(reflected,normal,p.xz,pixel,
                    ss(45800.,19400.,length(p.xz))*ss(26000.,8400.,HEIGHT));
    float fresnel=seaFresnel(v);
    if(sheltered>.0){
        // Project the unresolved Gaussian slopes along the viewing ray.
        // Three-point quadrature gives the visible fraction of the sky
        // and the sunlight lost behind the nearest small crests.
        float width=.707107*length(alpha*rd.xz);
        vec3 cosines=vec3(v)+vec3(-1.732,0.,1.732)*width;
        vec3 w=vec3(1.,4.,1.)*max(cosines,vec3(0.));
        vec3 y=max(vec3(.0),2.*cosines*dot(n,normal)+dot(rd,normal));
        vec3 light=y/(y+.39*width+.0001);
        vec3 f=vec3(seaFresnel(cosines.x),fresnel,seaFresnel(cosines.z));
        float mean=dot(w*light,f)/max(.00001,w.x+w.y+w.z);
        fresnel=mix(fresnel,mean,sheltered*ss(.673,.092,v));
    }
    // Effective vertical distances for sunlight and return through the
    // water. The survey is a guide to suspended sediment and shoals, not
    // bathymetry. Smooth water near reed beds shows less of the bright sky.
    float mu=dot(normal,SUN);
    float path=inversesqrt(.437+.563*mu*mu)+inversesqrt(.437+.563*v*v);
    float sediment=sat(.045+.746*bed.y+.241*drift.r+.347*roll.r);
    float shoal=sat(bed.x+.41*roll.z+.19*ripple.x);
    float depth=max(.137,2.713-1.37*shoal-1.62*bed.z+.591*ripple.y+.248*fine.z);
    vec3 pass=exp(-vec3(.644,.437,.653)*depth*path);
    vec3 mud=mix(vec3(.096,.098,.033),vec3(.211,.168,.057),sediment);
    vec3 suspension=mix(vec3(.003,.022,.017),vec3(.037,.055,.024),sediment);
    vec3 scatter=mix(suspension,mud,pass)*(.91+.426*roll.r+.273*ripple.x+.122*fine.x);
    sky*=1.-.529*bed.z*sheltered;
    // The shelf deepens in a series of bars. Modulate the optical path
    // with a longshore current, leaving a paler area below each breaker.
    float sandbar=ss(157.,31.,shore)*(.5+.5*cos(shore*.078+.72+roll.y*3.61));
    float shelf=max(.11,14.8-12.83*shallow-2.76*sandbar+4.7*roll.b+2.73*ripple.y);
    vec3 t=exp(-vec3(.473,.109,.137)*shelf*path);
    vec3 seaBody=vec3(.0016,.053,.073)*(.932+.853*drift.x+.76*roll.y+.281*ripple.b);
    vec3 atlantic=mix(seaBody,vec3(.147,.278,.203),t);
    atlantic=mix(remote,atlantic,nearCoast);
    vec3 water=mix(scatter,atlantic,open)*(1.-fresnel)+sky*fresnel*.814;
    water+=vec3(4.03,3.782,3.48)*min(13.,spec)*ss(.0,.21,mu);
    float caps=ss(.299,.691,wave.w+.118*wave.z+.231*fine.y)*ss(4.7,.33,pixel);
    float white=sat((breaker*1.36+.413*caps)*open);
    return mix(water,vec3(.83,.872,.843)*(.959+.397*fine.y),white);
}
// Mown ground and wind-pruned scrub. Resolve the survey, the cut grass
// and the layer of stems at their own footprints. A footprint on the
// surface is longer in the direction of travel than across the ray.
vec3 fieldCover(vec2 p,vec3 rd,float cosine,float range,float cleared,
                float large,float small,float verge,vec3 survey){
    float pixel=range/PIXELS;
    float across=max(.004,pixel);
    float along=across/max(.034,cosine);
    float area=sqrt(across*along);
    float horizontal=ss(1.9,.033,area);
    vec3 mosaic=n4(vec3(p*.00271,.281)).rgb;
    vec3 coarse=n4(vec3(p*.000229,.77)).rgb;
    vec2 warp=(coarse.rg-.5)*12.+(mosaic.rg-.5)*1.88;
    vec2 f=mat2(.965,.263,-.263,.965)*(p+warp);
    float patchSize=float(textureSize(turfMap,0).x);
    vec3 meadow=textureLod(turfMap,f/62.,max(0.,log2(area*patchSize/74.))).rgb;
    vec3 fiber=textureLod(turfMap,mat2(.72,-.694,.694,.72)*p/12.52+vec2(.161,.41),
                          max(0.,log2(area*patchSize/16.93))).rgb;
    float root=dot(meadow,lum)-.386;
    float straw=dot(fiber,lum)-.386;
    float dry=ss(.291,.724,.367*large+.279*small+.321*coarse.x+.074*mosaic.x
                +.68*(meadow.r-meadow.g)+.42*root);
    vec3 cut=mix(vec3(.222,.293,.161),vec3(.472,.423,.295),dry);
    // A shallow swale inside the fence and irregular wheel paths from
    // servicing the floodlights. Broad mowing runs follow the long side.
    vec2 d=abs(p);
    float field=ss(126.,176.,d.x)*ss(387.,318.,d.x)*ss(295.,227.,d.y);
    float line=p.x+.45*sin(p.y*.036)+.196*sin(p.y*.089);
    float run=sin(line*.696+p.y*.024);
    float drainage=abs(d.x-204.+p.y*.104+1.175*sin(p.y*.034));
    float ditch=ss(3.38,.75,drainage+.572*mosaic.x)*ss(219.,124.,d.y);
    cut*=1.+field*(.052*run*ss(3.3,.31,area)-.24*ditch+.061*ss(6.,3.3,drainage));
    // Narrow bands of denser grass and bleached sandy soil grow around
    // shallow depressions. Suppress individual patches in the aerial view.
    float sand=ss(.63,.817,.442*mosaic.y+.217*coarse.x+.42*small+.55*root+.17*straw);
    float damp=ss(.556,.758,.513*coarse.y+.452*mosaic.x-.26*root+.13*large);
    cut=mix(cut,vec3(.219,.265,.144),damp*.382);
    cut=mix(cut,vec3(.601,.532,.403)*(.69+.473*mosaic.x),sand*.798*ss(4.,.57,area));
    float wheel=abs(abs(d.x-168.+p.y*.102+1.732*sin(p.y*.013))-1.07);
    float path=ss(.52,.12,wheel+root*.27)*ss(1.2,.24,area)*ss(203.,136.,d.y);
    vec3 fill=vec3(.57,.502,.392)*(.76+.411*mosaic.z);
    float shoulder=sat(verge*(1.097+root*3.84+.67*(mosaic.r-.5))+.447*path);
    cut=mix(cut,fill,shoulder);
    // The orthophotos already contain natural variations of density,
    // shade and sand. Preserve their local contrast, limiting saturation
    // where sunlit grass borders dark mangrove thickets.
    vec3 ground=mix(survey,cut,cleared);
    float cover=.51+.49*cleared;
    ground*=1.+root*(.883*cover)+straw*(1.098*cover)+
                  (mosaic.g-.5)*vec3(.089,.134,.092);
    float relief=horizontal*ss(.234,.036,across)*ss(480.,137.,range);
    if(relief>.001){
        // Trace short oblique paths down through the cut tips to the
        // soil. Optical depth increases lower in the blades. Warp tips
        // further than roots as successive gusts travel along the site.
        vec2 view=rd.xz/max(.029,cosine);
        vec3 gust,packet;vec2 shift;
        float wind=pondGust(p,gust,packet,shift);
        vec2 air=p+vec2(-.196,1.24)*TIME;
        vec2 eddy=n4(vec3(air*.041,.073*TIME)).gb-.5;
        float ripple=wind-1.+.72*eddy.x+.33*eddy.y;
        vec2 bend=vec2(.021+.057*packet.y,-.047-.053*ripple);
        float depth=(.174+.254*(1.-cleared))*(.645+.68*mosaic.r)*(1.-shoulder*.79);
        float count=QUALITY>1.5?10.:4.;
        float lod=max(.0,log2(max(across,along*.212)*patchSize/6.74));
        float sunlight=sat(dot(-rd,SUN));
        float width=clamp(across*5.4,.028,.363);
        float T=1.;
        vec3 lit=vec3(.0);
        for(int i=0;i<10;i++){
            if(float(i)>=count)break;
            float z=1.-(float(i)+.5)/count;
            vec2 xy=p-depth*z*view-z*z*bend;
            vec3 leaf=textureLod(turfMap,xy/5.82,lod).rgb;
            float m=dot(leaf,lum);
            // A clump's darker hollow core and its splayed tips. Sample
            // the same seed at every depth so the tuft leans as one.
            vec2 bed=mat2(.841,.541,-.541,.841)*xy*5.43;
            ivec2 cell=ivec2(floor(bed));
            vec4 seeds=texelFetch(noiseMap,ivec3((cell*37)&127,69),0);
            vec2 a=fract(bed)-.5-(seeds.ba-.5)*.39;
            float crown=ss(1.,.28,z);
            float radius=.099+.223*crown+.094*seeds.r;
            float tuft=ss(radius+width,radius-width,length(a))*ss(.53,.732,seeds.g)
                      *ss(.136,.052,across);
            float amount=ss(.307,.578,m+root*.19+.359*(1.-z));
            float alpha=1.-exp(-(.033+amount*amount*4.88+tuft*7.4)/((.44+.56*cosine)*count));
            float tip=.519+z*.768+.168*sunlight+.137*ripple+.322*tuft*(z-.461);
            vec3 dye=ground*(tip+(leaf-vec3(.388,.406,.214))*2.24);
            lit+=dye*(alpha*T);
            T*=1.-alpha;
        }
        ground=mix(ground,lit+T*ground*.64,relief);
    }
    return max(vec3(.041),ground);
}

// Tag the water in the spare sky alpha channel. Opaque draws write one.
float pondMask=.0;
vec3 surface(vec3 rd,float distanceKM,float h,float jitter){
    vec3 q=ZENITH*(Re+h)+rd*distanceKM;
    vec3 normal=normalize(q);
    float light=sat(dot(normal,SUN));
    float view=sat(dot(normal,-rd));
    float footprint=max(.00001,distanceKM/PIXELS)*inversesqrt(max(.014,view));
    float lod=max(0.,log2(footprint*.196));
    vec2 map=planetUV(normal);
    vec3 albedo=textureLod(earthMap,map,lod).rgb;
    float sea=1.-ss(.035,.107,max(albedo.r,albedo.g));
    vec3 pos=rd*(distanceKM*1000.)-PAD;
    float k=length(pos.xz);
    vec2 degreesLL=map*vec2(360.,-180.)+vec2(-180.,90.);
    vec2 florida=(degreesLL-vec2(-85.,33.))/vec2(9.,-9.);
    float regional=interior(florida,.116);
    vec2 coastal=(degreesLL-vec2(-81.25,29.15))/vec2(1.1,-1.1);
    float nearFL=interior(coastal,.189);
    float shallows=0.;
    if(regional>.0){
        vec3 a=textureLod(regionMap,florida,max(0.,log2(footprint*2.45))).rgb;
        float ocean=max(ss(.092,.018,a.g),ss(.0,.084,a.b-a.g));
        ocean=max(ocean,ss(.116,.029,a.r)*ss(.03,.095,a.b-a.r));
        sea=mix(sea,ocean,regional);
        albedo=mix(albedo,a*vec3(1.29,1.27,1.32),regional);
        shallows=ss(.06,.44,a.g)*ocean*regional;
    }
    if(nearFL>.0){
        vec3 a=textureLod(lagoonMap,coastal,max(0.,log2(footprint*27.))).rgb;
        float ocean=max(ss(.207,.063,a.r),ss(.067,.152,a.g-a.r)*ss(-.03,.06,a.b-a.r));
        vec3 land=pow(max(a,vec3(.016)),vec3(1.173,1.071,1.231))*vec3(.724,.792,.711);
        albedo=mix(albedo,land,nearFL);
        sea=mix(sea,ocean,nearFL);
        shallows=mix(shallows,ss(.058,.49,a.g)*.453*ocean,nearFL);
    }
    // Nested USDA/USGS orthophotos. The modern crawler staging area and
    // tower inside the fence are replaced with the authored Apollo site.
    vec2 survey=pos.xz+vec2(15.,6.);
    vec2 cape=vec2(.5)+(survey-vec2(-1810.,570.))/12400.;
    float inCape=interior(cape,.122)*ss(101000.,30000.,h*1000.);
    vec3 bed=vec3(.26,.219,0.);
    float shore=290.;
    if(inCape>.0){
        float pixel=footprint*1000.;
        float localLOD=clamp(log2(pixel/3.10),.0,11.);
        vec3 scene=textureLod(countyMap,cape,localLOD).rgb;
        vec4 coarse=textureLod(shadeMap,cape,max(.0,localLOD-1.));
        shore=textureLod(shadeMap,cape,clamp(localLOD-1.,.0,2.7)).a*(255./.826)-65.;
        float pond=coarse.b;
        vec2 site=vec2(.5)+(survey-vec2(-550.,131.))/3700.;
        float detail=interior(site,.147)*ss(19.,6.1,pixel);
        if(detail>.0){
            vec3 closeUp=textureLod(districtMap,site,max(.0,log2(pixel*.969))).rgb;
            float localMask=textureLod(shadeMap,site,max(.0,log2(pixel*.554))).g;
            scene=mix(scene,closeUp,detail);
            pond=mix(pond,localMask,detail);
        }
        float large=fb(pos*.000656),small=fb(pos*.00415);
        shore+=1.916*(small-.5)+2.294*(large-.5);
        float water=max(ss(-max(2.74,pixel),max(2.74,pixel),shore),pond*ss(-9.,-44.,shore));
        // Area coverage of the actual wetland mask at three
        // physical scales approximates shelter at the riverbank.
        if(water>.001&&shore<.0){
            vec3 width=vec3(3.04,4.77,6.62);
            vec3 cover=vec3(textureLod(shadeMap,cape,width.x).b,
                            textureLod(shadeMap,cape,width.y).b,
                            textureLod(shadeMap,cape,width.z).b);
            if(detail>.0){
                vec3 inner=vec3(textureLod(shadeMap,site,width.x+1.74).g,
                                textureLod(shadeMap,site,width.y+1.74).g,
                                textureLod(shadeMap,site,width.z+1.74).g);
                cover=mix(cover,inner,detail);
            }
            // The aerial survey contains several overlapping passes.
            // Use the low frequencies of color only. Tidal channels and
            // reeds dominate the optical depth at shorter scales.
            vec2 offset=(n4(pos*.000328).rg-.5)*.027;
            vec3 bay=textureLod(countyMap,cape+offset,4.76).rgb;
            vec3 waterTone=mix(scene,bay,.849);
            float shoal=ss(.159,.44,waterTone.g);
            float silt=ss(-.003,.211,waterTone.r-waterTone.b);
            float banks=sat(dot(1.-cover,vec3(1.19,.568,.249)));
            bed=mix(bed,vec3(shoal,silt,banks),inCape);
        }
        float value=dot(scene,lum);
        float grassMask=ss(-.028,.091,scene.g-scene.r)*ss(.76,.476,value);
        vec3 landscape=pow(max(mix(vec3(value),scene,.697),vec3(.004)),vec3(1.262));
        landscape*=mix(vec3(.891,.904,.917),vec3(.739,.802,.716),grassMask);
        landscape*=vec3(1.)+vec3(.098,.11,.073)*(small-.5)+vec3(.122,.091,.084)*(large-.5);
        float strand=ss(-69.,-26.,shore)*ss(6.,-3.,shore);
        vec3 sand=mix(vec3(.749,.723,.64),vec3(.556,.553,.49),ss(-22.,-.6,shore));
        landscape=mix(landscape,sand*(.853+.17*small+.09*large),strand);
        vec2 p=vec2(abs(pos.x),pos.z);
        float north=max(-p.y-386.,.441*p.x-.897*p.y-434.);
        float south=max(max(p.y-412.,.447*p.x+.894*p.y-446.),.856*p.x+.518*p.y-416.);
        float margin=max(max(north,south),p.x-453.);
        float cleared=ss(43.,9.,margin+large*12.-6.);
        float park=ss(653.,537.,pos.z)*ss(398.,423.,pos.z)*ss(119.,41.,abs(pos.x));
        cleared=max(cleared,park);
        water*=1.-cleared;
        vec2 shadeST=pos.xz/3072.+.5;
        float mask=(textureLod(shadeMap,shadeST,max(0.,log2(pixel*.604))).r-80./255.)
                   *interior(shadeST,.061);
        float occl=sat(mask*255./175.);
        float verge=sat(-mask*255./80.);
        if(water<.999&&shore<-.1&&distanceKM<89.){
            vec3 land=fieldCover(pos.xz,rd,view,distanceKM*1000.,cleared,large,small,verge,landscape);
            landscape=mix(landscape,land,max(cleared,ss(52.,19.,distanceKM)*ss(-63.,-84.,shore)));
            landscape*=mix(vec3(1.),vec3(.432,.496,.576),occl);
        }
        if(MODE<.5&&HEIGHT<19.&&shore<-.1&&TIME<91.){
            // Restrict to lagoons between a low camera and the pad.
            float dist=length(PAD.xz);
            pondMask=water*inCape*ss(7.,26.,-shore)*ss(316.,674.,dist)
                    *ss(3100.,2714.,dist)*ss(.97,.76,distanceKM*1000./dist);
        }
        albedo=mix(albedo,landscape,inCape);
        sea=mix(sea,water,inCape);
    }
    vec3 perturb=n4(normal*187.).rgb-.5;
    vec3 secondary=n4(normal*424.).rgb-.5;
    albedo*=1.+(.5*perturb.x+.27*secondary.z)*ss(5900.,240.,distanceKM);
    vec3 earthColor=pow(max(albedo,vec3(.01)),vec3(2.2));
    float fade=ss(7000.,440.,distanceKM);
    vec3 ocean=mix(vec3(.0087,.019,.038),vec3(.0049,.012,.025),.7*noise2(q.xz*.002));
    ocean=mix(ocean,vec3(.007,.086,.119),nearFL*.38);
    ocean+=vec3(.009,.14,.087)*shallows;
    vec3 norm=normalize(normal+(perturb*.039+secondary*.025)*fade*.74);
    float ndh=sat(dot(norm,normalize(SUN-rd)));
    float glint=.014*pow(ndh,22.)+.206*pow(ndh,192.)+1.41*pow(ndh,960.);
    glint*=sat(.26+pow5(1.-view)*2.7)*ss(.0,.257,light);
    ocean+=vec3(1.02,.926,.781)*glint;
    float nearby=ss(372.,49.,distanceKM)*ss(197.,49.,h);
    if(nearby>.0&&sea>.0){
        float offshore=shore;
        float bar=ss(16.,3.,k*.001)*ss(7.,2.,distanceKM*.1);
        vec3 seaColor=ocean-vec3(1.02,.926,.781)*glint;
        ocean=mix(ocean,coastalWater(rd,normal,pos,footprint*1000.,offshore,
                  max(bar,.89*inCape),seaColor,bed),nearby);
    }
    if(FALLING>.5&&HEIGHT<14000.&&distanceKM<171.){
        vec3 water=openWater(rd,distanceKM*1000.,normal,ocean,footprint*1000.);
        ocean=mix(ocean,water,ss(14000.,1860.,HEIGHT));
    }
    vec3 c=mix(earthColor,ocean,sea);
    c*=mix(1.,.82+.44*fb(q*.232),fade);
    if(k<56000.&&h<27.){
        vec3 toSun=SUN/max(.18,SUN.y);
        vec2 shadowCoord=(pos.xz*.001+toSun.xz*1.68+vec2(.00142,.00256)*TIME)/24.+.5;
        float shadow=textureLod(weatherField,vec3(shadowCoord,.008),0.).g;
        c*=1.-.414*(1.-shadow)*ss(54000.,39000.,k);
    }
    if(k<988.&&frame[27].w>.5){
        vec3 proj=padProject(rd*(distanceKM*1000.));
        float edge=max3(abs(proj));
        if(edge<.999){
            vec3 st=proj*.5+.5;
            st.z-=.00026;
            vec2 dt=vec2(.533,-.533)/vec2(textureSize(shadowMap,0));
            float beam=texture(shadowMap,st+vec3(dt,0.))+texture(shadowMap,st-vec3(dt,0.))
                 +texture(shadowMap,st+vec3(dt.xx,0.))+texture(shadowMap,st-vec3(dt.xx,0.));
            c*=mix(vec3(.206,.276,.376),vec3(1.),mix(beam*.25,1.,ss(.954,.999,edge)));
        }
    }
    if(k<1920.&&frame[25].w>.0){
        float light=steamLight(pos,shadeSteamA,shadeSteamB);
        float canopy=steamSky(pos,shadeSteamA,shadeSteamB);
        c*=mix(vec3(.201,.259,.362)*canopy,vec3(1.),light);
        c+=vec3(1.,.342,.064)*steamFire(pos+vec3(.0,6.,.0),shadeSteamA,shadeSteamB)*.108;
    }
    if(h<18.){
        vec3 wetHaze=vec3(.408,.538,.67)*(.081+.9*SUNVIS);
        float depth=min(distanceKM,58.)*exp(-h*.322);
        c=mix(c,wetHaze,1.-exp(-depth*.037));
    }
    float elevation=dot(normal,SUN);
    float night=ss(.1,-.07,elevation);
    vec3 day=vec3(1.832,1.759,1.662)*ss(-.08,.078,elevation)*(.056+.944*light);
    day*=mix(vec3(1.136,.634,.413),vec3(1.),ss(-.09,.101,elevation));
    c*=mix(day+night*vec3(.008,.012,.027),day*.841+night*vec3(.0037,.0091,.022),ss(2.,599.,h));
    c+=night*vec3(.00074,.00108,.00223);
    if(night>.01){
        float towns=textureLod(nightMap,map,max(0.,log2(footprint/8.69))).r;
        float lights=ss(.237,.951,towns);
        float scatter=square(sat(towns-.063));
        vec3 pattern=n4(normal*211.).rgb;
        float sharp=ss(.36,.78,pattern.x+.721*pattern.z-.347);
        float grid=ss(.306,.676,pattern.y);
        float emission=lights*(.019+.115*grid+.491*sharp)+.025*scatter;
        c+=vec3(1.,.602,.264)*emission*night*.433;
    }
    return c;
}

// Ray integration in a wind-advected water and sunlight volume. One
// texel spans 62.5 m horizontally and 50 m vertically. Displaced sampling
// and three erosion frequencies add the sub-voxel cloud boundary.
vec3 weatherPosition(vec3 p){return vec3(p.xz/24.+.5,(p.y-1.04)/2.4);}
float water(vec3 q){
    return textureLod(weatherField,weatherPosition(q),0.).r;
}
vec3 clouds(vec3 rd,vec3 bg,float groundT,float h,float jitter){
    if(h>28.)return bg;
    const float low=1.04,high=3.44;
    float mu=dot(rd,ZENITH);
    float base=hitShell(h,mu,low,h<low);
    float top=hitShell(h,mu,high,h<high);
    if((h<low&&mu<.006)||(h>high&&top<=0.))return bg;
    float start=h<low?base:(h>high?top:0.);
    float end=h<low?top:(h>high?base:(mu>0.?top:base));
    end=min(groundT>0.?groundT:1e3,min(end,48.));
    if(end<=start||start<0.)return bg;
    vec3 p=-PAD*.001+vec3(.00142,0.,.00256)*TIME;
    float angle=dot(rd,SUN);
    float phaseL=.693+.158*angle*angle+.87*phase(angle,.694);
    float trans=1.;
    vec3 emission=vec3(0.);
    float quality=QUALITY>2.5?1.74:QUALITY>1.5?1.:QUALITY>.55?.746:.531;
    float dt=max(.041,(end-start)/92.)/quality;
    float t=start+jitter*dt;
    for(int i=0;i<162;i++){
        if(t>=end||trans<.009)break;
        vec3 q=p+rd*t;
        q.y=h+mu*t+.0000785*t*t;
        q.x+=(q.y-1.4)*.112;
        // Distance to a possibly wet cell, in 200 m bricks. Reserve a
        // margin for the cell, trilinear footprint and noise displacement.
        vec3 st=weatherPosition(q);
        ivec3 brick=ivec3(fract(st.xy)*96.,4.+clamp(st.z*12.,0.,11.999));
        float safe=texelFetch(dynamics,brick,0).r*51.-.653;
        if(safe>dt*2.22){
            t+=dt*floor(safe*.89/dt);
            continue;
        }
        vec3 bias=n4(q*.061).xyz-.5;
        vec3 weather=q+vec3(.713,.166,.721)*bias;
        float test=water(weather);
        if(test>.001){
            vec3 n=n4(q*.275+vec3(.0,-.000574*TIME,.0)+.091*bias).rgb-.5;
            vec3 detail=n4(q*.913+.074*n).xyz-.5;
            vec3 drift=n*vec3(.312,.175,.316)+detail*.119;
            vec3 a=weatherPosition(weather+drift);
            vec2 cell=textureLod(weatherField,a,0.).rg;
            float fuzz=dot(n,vec3(.533,.28,.12))+dot(detail,vec3(.306,.166,.093));
            float wet=ss(.298,.97,cell.r+fuzz*1.63-.153);
            if(wet>.001){
                float penumbra=textureLod(weatherField,a+SUN.xzy*vec3(.0037,.0037,.031),0.).g;
                float diffuse=ss(.934,1.92,q.y+fuzz*.199);
                float beam=clamp(.49*cell.g+.51*penumbra+.219*fuzz,0.,1.);
                float highLight=beam*(.83+.17*diffuse);
                vec3 ambient=mix(vec3(.135,.181,.244),vec3(.317,.402,.526),diffuse);
                vec3 scattering=vec3(1.42,1.293,1.18)*phaseL*(.07+1.009*highLight);
                float absorb=1.-exp(-wet*min(dt,.265)*8.95);
                // The air between the camera and each sample belongs in front
                // of that sample. Fade distant cumuli into the local sky.
                float haze=exp(-.043*max(0.,t-1.12)-.015*max(h-4.,0.));
                vec3 source=(scattering+ambient)*SUNVIS;
                source=mix(bg,source,haze*ss(48.,32.,t));
                emission+=source*absorb*trans;
                trans*=1.-absorb;
            }
        }
        t+=dt;
    }
    return mix(bg,emission+bg*trans,ss(27.,10.,h));
}
#ifdef CLOUD_PASS
// Transport the distant weather independently of the landscape. The
// two alpha channels carry the first moment and remaining path weight,
// so the main pass can use the exact surface distance at every pixel.
void main(){
    vec3 rd=ray(uv);
    float h=HEIGHT*.001,mu=dot(rd,ZENITH);
    float groundT=hitShell(h,mu,0.,false);
    float moment=0.;
    throughput=vec4(1.);
    vec3 light=orbitalClouds(rd,vec3(0.),h,mu,groundT,rayPhase(gl_FragCoord.xy),moment);
    outColor=vec4(light,moment);
}
#else
void main(){
    vec3 rd=ray(uv);
    float j=rayPhase(gl_FragCoord.xy);
    float h=max(.0001,HEIGHT*.001),mu=dot(rd,ZENITH);
    float groundT=hitShell(h,mu,0.,false);
    float enter=h>100.?hitShell(h,mu,100.,false):0.;
    float exitT=hitShell(h,mu,100.,true);
    float dotSun=dot(rd,SUN);
    vec3 bg=vec3(.00016,.00021,.00038)*ss(34.,95.,h);
    if(groundT>0.)bg=surface(rd,groundT,h,j);
    else{
        // 1887.56 arcsec in Horizons at liftoff. Do not emit a halo here.
        // Lens scatter is computed after the solid and volume occlusions.
        float distance=length(rd-SUN);
        float radius=.004575;
        float feather=clamp(.57/PIXELS,.00003,.0035);
        float disc=ss(radius+feather,radius-feather,distance);
        float center=sqrt(sat(1.-square(distance/radius)));
        bg+=vec3(1.,.941,.841)*disc*(.411+.589*center)*136.;
        bg+=vec3(1.,.823,.601)*ss(24.,.0,h)*pow(max(dotSun,0.),266.)*.153;
    }
    if(enter>=0.&&exitT>enter){
        float airEnd=groundT>0.?groundT:exitT;
#ifdef AERIAL
        vec4 lightCloud=textureLod(cloudLight,uv,0.);
        vec4 passCloud=textureLod(cloudPass,uv,0.);
        bg=bg*passCloud.rgb+lightCloud.rgb;
        airEnd=airEnd*passCloud.a+lightCloud.a;
#else
        if(h>8.3)bg=orbitalClouds(rd,bg,h,mu,groundT,j,airEnd);
#endif
        vec3 trans;
        vec3 light=atmosphere(rd,enter,airEnd,h,mu,trans);
        // Downward aerial perspective sees relatively little sky illumination
        // along near-normal columns, with a stronger blue veil at the limb.
        if(groundT>0.){
            float incidence=-dot(rd,normalize(ZENITH*(Re+h)+rd*groundT));
            float column=ss(8.,89.,h)*ss(.06,.75,incidence);
            light*=mix(vec3(1.),vec3(.344,.366,.284),column);
        }
        bg=bg*trans+light;
    }
    // Oxygen airglow forms a narrow, slightly green arc along the limb
    // during the dark part of each parking orbit.
    if(h>98.&&mu<0.){
        float tangent=sqrt(max(.0,1.-mu*mu))*(Re+h)-Re;
        float path=clamp(-(Re+h)*mu,0.,1.e5);
        vec3 point=normalize(ZENITH*(Re+h)+rd*path);
        float night=ss(-.011,-.221,dot(point,SUN))*(1.-.78*ss(.75,.979,dotSun));
        float arc=exp(-abs(tangent-85.)*.106);
        float glow=exp(-abs(tangent-73.)*.032)*ss(-35.,70.,tangent);
        night*=ss(.0,-.081,mu)*ss(98.,134.,h);
        bg+=night*(vec3(.0022,.0033,.0052)*glow+vec3(.004,.015,.007)*arc)*ss(4900.,210.,h);
        bg+=night*vec3(.0037,.00131,.0006)*exp(-abs(tangent-61.)*.069);
    }
    if(h>31.){
        float farEarth=ss(530.,5630.,h);
        float orbit=ss(31.,171.,h);
        bg=mix(bg,vec3(dot(lum,bg)),.108*orbit+.126*farEarth);
        bg*=1.-.072*orbit-.111*farEarth;
    }
    if(h<27.){
        if(mu>.017){
            vec3 a=rd*(.018/mu)*(8.-h)-PAD*.000023+vec3(-TIME*.000166,0.,0.);
            float cirrus=ss(.55,.835,.6*fb(a*vec3(.61,1.,2.686))+.4*fb(2.49*a));
            bg+=vec3(.341,.422,.543)*cirrus*.132*ss(8.,2.,h)*ss(.01,.15,mu);
        }
        bg=clouds(rd,bg,groundT,h,j);
    }
    outColor=vec4(max(bg,vec3(0.)),1.-pondMask);
}
#endif
