in vec2 uv;
out vec4 outColor;
uniform sampler2D mainTex,depthTex,fxTex,nextTex,lightTex;
// Preserve the full-resolution hardware silhouette. Reject low resolution
// samples that integrated a substantially longer path behind an occluder.
vec4 upsample(out float heat){
    heat=0.;
    vec4 clearAir=vec4(0.,0.,0.,1.);
    if(JET_END<=.0&&frame[25].w<=.0&&(TIME<=-4.||TIME>=-1.5))return clearAir;
    vec2 dim=vec2(textureSize(nextTex,0));
    if(dim==RES){
        heat=texture(lightTex,uv).r;
        return texture(nextTex,uv);
    }
    vec2 corner=uv*dim-.5;
    vec2 w=fract(corner);
    float logZ=-log2(max(texture(depthTex,uv).r,5.9604645e-8))/24.;
    vec4 combined=vec4(0.);
    float total=0.;
    for(int i=0;i<4;i++){
        vec2 side=vec2(i&1,i>>1);
        vec2 st=(floor(corner)+side+.5)/dim;
        vec2 optical=textureLod(lightTex,st,0.).rg;
        vec2 weight=mix(1.-w,w,side);
        float dz=abs(optical.y-logZ);
        float valid=ss(.027,.003,dz);
        float value=weight.x*weight.y*valid;
        heat+=optical.x*value;
        combined+=textureLod(nextTex,st,0.)*value;
        total+=value;
    }
    heat/=max(.0001,total);
    // Subpixel truss members may have no depth match at all. Retain
    // the foreground aerosol rather than cutting pinholes into the cloud.
    if(total>.0001)return combined/total;
    vec4 fringe=textureLod(nextTex,uv,0.);
    return frame[25].w>.0?fringe:clearAir;
}
// Small-angle ray deflection through the density gradient, using the
// same flow solution as the condensed water. Accumulate only to the
// visible surface, with a vanishing lever arm at the surface itself.
vec2 bend(vec3 rayWS){
    mat3 world=mat3(frame[9].xyz,frame[10].xyz,AXIS);
    vec3 origin=transpose(world)*(-ENGINE);
    vec3 direction=transpose(world)*rayWS;
    vec2 chord=jetClip(origin,direction,37.98,116.,0.,4.);
    float depth=sceneRange(textureLod(depthTex,uv,0.).r)/max(dot(rayWS,FORWARD),.001);
    float span=min(depth,chord.y)-chord.x;
    if(span<=.0)return vec2(0.);
    int n=QUALITY>2.5?56:QUALITY>1.5?32:18;
    float stepLength=span/float(n);
    float t=chord.x+.5*stepLength;
    vec3 sum=vec3(0.);
    for(int i=0;i<56;i++){
        if(i>=n)break;
        vec3 q=origin+t*direction;
        vec3 radial=vec3(q.xy/max(.1,length(q.xy)),0.);
        vec3 axial=vec3(0.,0.,.39);
        float gr=transonic(q+.39*radial).y-transonic(q-.39*radial).y;
        float gz=transonic(q+axial).y-transonic(q-axial).y;
        sum+=(radial*gr+vec3(0.,0.,gz))*max(.0,1.-t/depth);
        t+=stepLength;
    }
    float rho=1.225*PRESSURE*(1.+ss(0.,12000.,ALTITUDE)*.266);
    vec3 deflection=world*sum*(.000226*rho*stepLength/.78);
    return clamp(vec2(dot(deflection,RIGHT),dot(deflection,UP))*PIXELS,vec2(-2.73),vec2(2.73))/RES;
}
float column(vec2 st){
    return square(textureLod(lightTex,st,0.).x);
}
// Gladstone-Dale deflection along a ray through the hot mixture.
// The integration in the effects pass already includes the inverse
// viewing distance. A stencil approximates the optical-path derivative.
vec2 heatedAir(float heat){
    if(heat<.001||PRESSURE<.018)return vec2(0.);
    vec2 stepSize=1./vec2(textureSize(lightTex,0));
    // A long lens resolves the same shear layer across many texels.
    // Measure its gradient over a finite footprint in the jet. Keep
    // opposite taps on whole texels in the nearest-filtered heat buffer.
    float range=max(1.,length(ENGINE));
    float distant=ss(380.,2400.,range);
    vec2 footprint=PIXELS/(stepSize*RES*range);
    stepSize*=clamp(floor(.5+.21*distant*footprint),vec2(1.),vec2(9.));
    vec2 x=vec2(stepSize.x,.0),y=vec2(.0,stepSize.y);
    vec2 gradient=vec2(column(uv+x)-column(uv-x),column(uv+y)-column(uv-y));
    if(QUALITY>1.5||distant>.0){
        float a=column(uv+x+y),b=column(uv+x-y),c=column(uv-x+y),d=column(uv-x-y);
        gradient=.5*gradient+.25*vec2(a+b-c-d,a+c-b-d);
    }
    vec2 angle=-.000226*1.225/1.273*gradient*PIXELS/(stepSize*RES*2.);
    // For a source in the exhaust the lever arm is the separation of
    // the refractor and emitter, not the entire camera-to-rocket range.
    // Approximate the hot column by its first 36 m in long shots. Limit
    // unresolved bends to the reconstruction footprint at extreme zoom.
    float lever=mix(1.,min(1.,36./range),distant);
    vec2 shift=angle*(lever*PIXELS);
    float limit=min(.00362*PIXELS,mix(.029,.0032,distant)*RES.y);
    return shift*inversesqrt(1.+dot(shift,shift)/square(limit))/RES;
}
// Sheltered water has its own spectra. Read signed slopes, elevation in
// metres, and scaled curvature. Preserve the short waves across a long,
// narrow pixel instead of using the long axis for both filter directions.
uniform highp sampler2DArray dynamics;
#include "waves.glsl"
// First visible crest along a grazing ray. Bracket the nearest crossing
// then refine it. Occulted troughs cannot reflect the fire behind a crest.
vec4 pondHit(vec2 p,vec2 dir,float mu,float across,float along,float energy,
             vec3 resolved,out float offset){
    float geometry=ss(1.97,.37,along)*ss(.006,.019,mu);
    offset=.0;
    if(geometry>.001){
        float reach=.027*energy/mu;
        float start=-reach,prev=.027*energy;
        int count=QUALITY>2.5?19:QUALITY>1.5?13:7;
        float stride=2.*reach/float(count);
        float x=start;
        for(int i=0;i<=19;i++){
            if(i>count)break;
            float d=-mu*x-pondAt(p+dir*x,across,resolved).z*energy;
            if(d<=.0){
                float left=x-stride,right=x,lo=prev,hi=d;
                for(int j=0;j<3;j++){
                    float z=.5*(left+right);
                    float gap=-mu*z-pondAt(p+dir*z,across,resolved).z*energy;
                    if(gap>.0){left=z;lo=gap;}
                    else{right=z;hi=gap;}
                }
                offset=mix(left,right,lo/max(.000001,lo-hi))*geometry;
                break;
            }
            prev=d;
            x+=stride;
        }
    }
    vec4 s=pondAt(p+dir*offset,across,resolved);
    return s*energy;
}
// Close to water entry, use the true depth and lit paint of the falling
// hardware in the reflection. Only count a reflected ray if the sampled
// surface projects back to the ray at the recovered camera depth. Misses
// keep the sky and the volume reflection integrated in the sea pass.
vec3 stageInWater(vec3 bg,vec3 r){
    float v=-dot(r,ZENITH);
    float h=max(.1,HEIGHT);
    float disc=v*v-2.*h/6371000.;
    if(v<.001||disc<=.0)return bg;
    float t=2.*h/(v+sqrt(disc));
    if(t>DISTANCE+49.||t>1400.)return bg;
    vec3 up=normalize(ZENITH+r*(t/6371000.));
    float mu=max(.001,-dot(up,r));
    float pixel=(t/PIXELS)*inversesqrt(max(.014,mu))*(FILM_FRAME>.5?.562:1.);
    vec3 delta=r*t-SITE;
    vec2 st=vec2(dot(delta,WATER_E),dot(delta,WATER_N));
    vec2 d=vec2(dot(r,WATER_E),dot(r,WATER_N));
    vec2 p;
    vec4 w=seaIntersection(st,d,mu,pixel,t,p);
    vec3 point=r*t+up*w.z+(p.x-st.x)*WATER_E+(p.y-st.y)*WATER_N;
    vec3 toBody=TARGET-point;
    float range=length(toBody);
    if(range<.001)return bg;
    vec2 slope=waveSlope(p,w,pixel);
    vec3 n=normalize(up-WATER_E*slope.x-WATER_N*slope.y);
    float look=dot(reflect(r,n),toBody/range);
    if(look<.724-34./range)return bg;
    float sigma=.038+.019*ss(.11,.721,pixel);
    float angle=rayPhase(gl_FragCoord.xy)*tau;
    vec2 turn=vec2(cos(angle),sin(angle));
    vec3 result=vec3(0.);
    float total=0.;
    int rays=QUALITY>2.5?23:QUALITY>1.5?15:7;
    for(int i=0;i<23;i++){
        if(i>=rays)break;
        float k=(float(i)+.5)/float(rays);
        vec2 m=slope+sigma*sqrt(-2.*log(k))*turn;
        turn=mat2(-.737369,.67549,-.67549,-.737369)*turn;
        vec3 facet=normalize(up-WATER_E*m.x-WATER_N*m.y);
        float c=-dot(r,facet);
        if(c<=.0)continue;
        vec3 ray=reflect(r,facet);
        float along=dot(ray,FORWARD);
        float weight=c*ss(-.026,.024,dot(ray,up));
        total+=weight;
        if(weight<.0001||along<.06)continue;
        float distance=dot(ray,toBody);
        if(distance<.0||length(ray*distance-toBody)>36.)continue;
        vec4 clip=project(point+distance*ray);
        vec2 pos=clip.xy*(.5/max(.001,clip.w))+.5;
        if(max(abs(pos.x-.5),abs(pos.y-.5))>.499)continue;
        float depth=textureLod(depthTex,pos,.0).r;
        if(depth<1.e-8)continue;
        float s=(sceneRange(depth)-dot(point,FORWARD))/along;
        if(s<.0||abs(s-distance)>39.)continue;
        clip=project(point+ray*s);
        pos=clip.xy*(.5/max(.001,clip.w))+.5;
        float residual=abs(sceneRange(textureLod(depthTex,pos,.0).r)-clip.w);
        float hit=ss(6.6,.76,residual)*ss(.5,.48,max(abs(pos.x-.5),abs(pos.y-.5)));
        vec3 reflection=textureLod(mainTex,pos,.0).rgb;
        result+=weight*hit*seaFresnel(c)*(reflection-bg);
    }
    return max(vec3(0.),bg+result*(ss(-2.6,-1.4,WATER_TIME)*ss(.18,-.046,WATER_TIME)
                         /max(.0001,total)));
}
vec3 backdrop(vec2 location){
    vec4 aerosol=textureLod(fxTex,location,.0);
    vec3 b=textureLod(mainTex,location,.0).rgb;
    b=b*(1.-aerosol.a)+aerosol.rgb;
    if(JET_END>.0||frame[25].w>.0||(TIME>-4.&&TIME< -1.5)){
        vec4 gas=textureLod(nextTex,location,.0);
        b=b*gas.a+gas.rgb;
    }
    return b;
}
vec3 lagoon(vec3 bg,vec3 r,float mask){
    float vertical=-dot(r,ZENITH);
    if(vertical<.00071)return bg;
    float t=2.*HEIGHT/(vertical+sqrt(max(.0,vertical*vertical-2.*HEIGHT/6371000.)));
    float distance=length(PAD.xz);
    if(t>=distance||t<=0.)return bg;
    vec2 dir=normalize(r.xz);
    vec2 pos=r.xz*t-PAD.xz;
    float across=t/PIXELS,along=across/vertical;
    vec3 gust,packet;
    vec2 warp;
    float energy=pondGust(pos,gust,packet,warp);
    float subpixel=FILM_FRAME>.5?.264:.632;
    float footprint=along*subpixel;
    float extent=sqrt(footprint*max(across*.41,footprint*.056));
    vec3 resolved=vec3(ss(2.37,.355,extent),ss(.536,.085,extent),ss(.122,.014,extent));
    float offset;
    vec4 s=pondHit(pos+warp,dir,vertical,across*.689,footprint,energy,resolved,offset);
    t+=offset;
    // Variance left below this pixel. More energy travels downwind than
    // crosswind. Integrate only those slopes, around the resolved normal.
    vec3 missing=1.-resolved*resolved;
    float variance=dot(missing,vec3(.000676,.001369,.000576));
    vec2 spread=energy*sqrt(vec2(.000012,.000018)+variance*vec2(.351,.649));
    vec3 waterUp=normalize(ZENITH+r*(t/6371000.));
    vec2 slope=s.xy*(1.+.91*clamp(s.w,-.37,.58));
    float total=0.;
    vec3 result=vec3(.0);
    int count=QUALITY>2.5?37:QUALITY>1.5?23:QUALITY>.5?13:7;
    float start=rayPhase(gl_FragCoord.xy)*tau;
    vec2 turn=vec2(cos(start),sin(start));
    vec3 under=vec3(.007,.036,.029)*(.926+.91*gust.z+.38*packet.y);
    vec3 horizonSky=vec3(.229,.413,.661)+vec3(.091,.098,.107)*gust.y;
    for(int i=0;i<37;i++){
        if(i>=count)break;
        float k=(float(i)+.5)/float(count);
        vec2 m=slope+spread*sqrt(-2.*log(k))*turn;
        turn=mat2(-.737369,.67549,-.67549,-.737369)*turn;
        vec3 n=normalize(waterUp-vec3(m.x,.0,m.y));
        float mu=-dot(r,n);
        if(mu<=0.)continue;
        vec3 reflected=r+2.*mu*n;
        float elevation=dot(reflected,waterUp);
        float f=seaFresnel(mu);
        // Intersect the reflected direction with the vertical plane
        // through the launcher. Reproject the integrated HDR radiance,
        // including smoke, occlusion by hardware and the actual flames.
        float end=(distance-t)/max(.62,dot(reflected.xz,dir));
        vec3 q=r*t+reflected*end;
        vec4 clip=project(q);
        vec2 st=clip.xy*(.5/max(.001,clip.w))+.5;
        float rim=ss(1.,.952,max(abs(2.*st.x-1.),abs(2.*st.y-1.)));
        float visible=ss(-.001,.009,elevation);
        vec3 fallback=mix(horizonSky,vec3(.034,.149,.374),ss(.0,.46,elevation));
        vec3 scene=fallback;
        if(rim>.0&&visible>.0)scene=mix(fallback,backdrop(st),rim);
        vec3 bounced=vec3(.01,.032,.051)+.029*bg;
        scene=mix(bounced,scene,visible);
        // Projected solid angle and Smith-style masking of grazing facets.
        float e=max(.0,elevation);
        float g=e/max(.0002,e+.413*spread.y);
        float weight=mu*(.31+.69*g);
        result+=weight*mix(under,scene,f);
        total+=weight;
    }
    vec3 reflected=result/max(.00001,total);
    reflected=mix(under+.091*horizonSky,reflected,ss(.001,.061,total));
    return mix(bg,reflected,mask);
}
// Apply local occlusion to the opaque radiance, before light from
// volumetric gases is added. Each aperture and shutter position has its
// own depth image, with its own small rotation of the integration kernel.
vec3 reconstruct(vec2 pos){
    float z=sceneRange(textureLod(depthTex,pos,0.).x);
    return vec3((pos*2.-1.+GATE)*vec2(ASPECT,1.)*TANF,1.)*min(2.e7,z);
}
float obscurance(vec2 uv){
    vec3 p=reconstruct(uv);
    if(p.z>89900.)return 1.;
    vec2 texel=1./RES;
    vec3 dx=reconstruct(uv+vec2(texel.x,0.))-p;
    vec3 dy=reconstruct(uv+vec2(0.,texel.y))-p;
    vec3 x0=p-reconstruct(uv-vec2(texel.x,0.));
    vec3 y0=p-reconstruct(uv-vec2(0.,texel.y));
    dx=abs(dx.z)<abs(x0.z)?dx:x0;dy=abs(dy.z)<abs(y0.z)?dy:y0;
    vec3 g=cross(dx,dy);
    vec3 n=-g*inversesqrt(max(dot(g,g),1.e-28));
    float a=fract(hash12(gl_FragCoord.xy)+SAMPLE_PHASE)*tau;
    vec2 dir=vec2(cos(a),sin(a));
    float rad=clamp(PIXELS*1.74/p.z,4.,24.);
    float wr=rad*p.z/PIXELS;
    float sum=0.;
    for(int j=0;j<14;j++){
        float s=float(j)/14.;
        vec2 sampleUV=uv+dir*texel*(rad*s*s+1.22);
        vec3 v=reconstruct(sampleUV)-p;
        float z=length(v);
        sum+=max(0.,dot(v,n)/max(.001,z)-.12)*ss(2.2*wr,.0,z);
        dir=mat2(-.73736,.67549,-.67549,-.73736)*dir;
    }
    return clamp(1.-sum*.156,.437,1.);
}
void main(){
    float heat;
    vec4 gas=upsample(heat);
    vec2 d=heatedAir(heat);
    // Mirage along a long telephoto line of sight across the causeway.
    if(MODE<.5&&DISTANCE>600.){
        vec3 coord=vec3(uv*vec2(16.92,7.21),TIME*.427);
        vec3 shimmer=n4(coord).xyz-.5;
        vec2 ripple=n4(coord*2.37+shimmer*.146).xy-.5;
        float mirage=ss(506.,7800.,DISTANCE)*ss(130000.,8000.,ALTITUDE);
        d+=(shimmer.xy+shimmer.z*.35+ripple*.411)*mirage*vec2(.00069,.00158);
    }
    // A fraction of the light in the jet has also crossed the
    // refracting boundary before leaving the plume.
    if(heat>.001&&JET_END>0.){
        vec4 rear=textureLod(nextTex,uv+d*.61,0.);
        gas=mix(gas,rear,.691*ss(.024,.117,heat));
    }
    vec4 fog=texture(fxTex,uv+d);
    if(TIME>56.&&TIME<84.&&QUALITY>.5)d+=bend(ray(uv));
    vec4 surface=texture(mainTex,uv+d);
    vec3 background=surface.rgb;
    if(QUALITY>0.&&gas.a*(1.-fog.a)>.014&&textureLod(depthTex,uv+d,.0).r>1.e-8)
        background*=obscurance(uv+d);
    if(MODE<.5&&surface.a<.994&&textureLod(depthTex,uv+d,.0).r==.0)
        background=lagoon(background,ray(uv+d),1.-surface.a);
    if(FALLING>.5&&WATER_TIME>-2.6&&WATER_TIME<.18&&textureLod(depthTex,uv+d,.0).r==.0)
        background=stageInWater(background,ray(uv+d));
    vec3 color=background*(1.-fog.a)+fog.rgb;
    outColor=vec4(color*gas.a+gas.rgb,gas.a*(1.-fog.a));
}
