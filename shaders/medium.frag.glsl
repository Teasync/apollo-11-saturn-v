in vec2 uv;
layout(location=0) out vec4 outColor;
layout(location=1) out vec2 optical;
uniform sampler2D depthTex;
uniform bool interactive;
// 16 x 8 occupied cells in each of the 21 slices. Packing them leaves
// a fragment texture unit for the depth of the tower and vehicle.
uniform highp uvec4 steamBins[21];
uniform sampler2DShadow wideShadow;
bool occupied(ivec3 bin){
    if(any(lessThan(bin,ivec3(0)))||any(greaterThanEqual(bin,ivec3(16,8,21))))return false;
    int k=bin.x+16*bin.y;
    return (steamBins[bin.z][k>>5]&(1u<<uint(k&31)))!=0u;
}
uniform sampler3D smokeField,smokeNext,windA,windB,hotA,hotB,eddyMap;
vec3 transport(vec3 v){
    v=(v-.5)*32.;
    return v*abs(v);
}

vec2 bounds(vec3 ro,vec3 rd,vec3 low,vec3 high){
    vec3 a=(low-ro)/rd,b=(high-ro)/rd;
    return vec2(max3(min(a,b)),min3(max(a,b)));
}
vec4 spray(vec3 rd,float depth,float jitter){
    vec3 up=cross(WATER_N,WATER_E);
    mat3 basis=transpose(mat3(WATER_E,up,WATER_N));
    vec3 ro=basis*(-SITE),d=basis*rd;
    vec3 lo=frame[25].xyz,dims=frame[26].xyz;
    vec2 t=bounds(ro,d,lo,lo+dims);
    float a=max(.04,t.x),b=min(t.y,depth);
    if(d.y<-.001)b=min(b,-ro.y/d.y);
    if(b<=a)return vec4(0.);
    int steps=QUALITY>2.5?124:QUALITY>1.5?72:QUALITY>.5?51:31;
    float stride=(b-a)/float(steps),advance=a+stride*jitter;
    float transmission=1.;
    vec3 sum=vec3(0.);
    float time=max(.0,WATER_TIME);
    float billow=min(1.,time*2.021+.136);
    float g=phase(dot(rd,SUN),.693);
    for(int i=0;i<124;i++){
        if(i>=steps||transmission<.01)break;
        vec3 q=ro+d*advance;
        vec3 flow=vec3(q.x-2.37*time,q.y-12.74*time+2.62*time*time,q.z);
        vec3 warp=n4(flow*.021).rgb-.5;
        vec3 coord=(q-lo)/dims+warp*vec3(.059,.094,.057)*billow;
        vec3 field=textureLod(smokeField,coord,0.).rgb;
        if(field.r>.001){
            vec3 fleck=n4(flow*.082+.184*warp).rgb-.5;
            vec3 fine=n4(flow*.319+fleck*.151).rgb-.5;
            float v=dot(fleck,vec3(.79,.766,.316))+dot(fine,vec3(.481,.471,.183));
            float mass=field.r*2.*max(.154,1.+v*1.94);
            float extinction=1.-exp(-.585*stride*mass);
            float sun=sat(.032+.973*field.g+.179*v);
            vec3 light=vec3(.076,.118,.203)*(.573+1.219*field.b);
            light+=vec3(1.218,1.121,1.022)*(.038+sun)*(.779+.417*g);
            light*=1.+.243*v;
            sum+=light*(extinction*transmission);
            transmission*=1.-extinction;
        }
        advance+=stride;
    }
    return vec4(sum,1.-transmission);
}
// The flow solve supplies mass and transport. Within that envelope the
// advected eddy tile resolves rounded condensation fronts. It carries a
// smooth union of unequal lobes in its fourth component. The two local
// coordinates are blended BEFORE the extinction law on each ray.
vec4 steamEddy(vec3 a,vec3 b,float w,float amp){
    return (mix(textureLod(eddyMap,a,0.),textureLod(eddyMap,b,0.),w)-.5)*amp;
}
float steamSigma(float loading,float shape){
    float water=loading*exp(clamp(shape,-1.86,1.44));
    float veil=loading*.061;
    return veil+.304*ss(.018,.132,water)*(1.-exp(-water*5.31));
}
// Once the last pad key is reached the cloud continues to advect and
// disperse. The earlier key no longer contributes to any interpolation.
vec4 steamField(vec3 a,vec3 b,float w){
    vec4 right=textureLod(smokeNext,b,0.);
    if(w>=1.)return right;
    return mix(textureLod(smokeField,a,0.),right,w);
}
// Trace the incident beam through the same material that attenuates the
// view ray. Beyond the near field use the two preintegrated solar sweeps.
// The long march keeps following the wind on a seek as well as in motion.
vec2 steamSun(vec3 qa,vec3 qb,vec3 a,vec3 b,float phaseW,float amp,
              vec3 turn,float shape,float mass,float sigma,float up,float nearPad){
    float blend=frame[20].x;
    vec3 axis=SUN/frame[26].xyz;
    float opticalDepth=0.;
    float stop=0.;
    int count=QUALITY>2.5?5:QUALITY>1.5?4:QUALITY>.55?2:1;
    float lengthScale=mix(.81,1.35,ss(-2.,9.,TIME));
    vec4 field=vec4(.0,1.,1.,.0);
    for(int j=0;j<5;j++){
        if(j>=count)break;
        float u=float(j+1)/float(count);
        float end=23.6*lengthScale*u*(.2+.8*u);
        float t=.5*(end+stop);
        vec3 offset=axis*t;
        field=steamField(qa+offset,qb+offset,blend);
        float edge=shape;
        if(QUALITY>1.5){
            vec3 ta=a+SUN*t,tb=b+SUN*t;
            vec4 dome=steamEddy(ta*.00419,tb*.00419,phaseW,amp);
            vec3 r=turn+.012*dome.xyz;
            vec4 detail=steamEddy(ta*.01043+r,tb*.01043+r,phaseW,amp);
            edge=(2.48-.94*nearPad)*dome.w+(1.27+.49*nearPad)*detail.w;
            if(nearPad>.026){
                vec3 small=vec3(.172,.011,.481)+.038*dome.xyz+.024*detail.xyz;
                edge+=(1.367*nearPad)*steamEddy(ta*.0234+small,tb*.0234+small,phaseW,amp).w;
            }
            edge=mix(shape,edge,ss(.0,4.24,t));
        }else edge*=.58;
        float k=steamSigma(field.x*mass,edge);
        if(j==0&&count==1)k=mix(k,sigma,.24);
        opticalDepth+=k*(end-stop);
        stop=end;
    }
    // Lower orders carry warm directional sunlight. Broader scattering
    // from the hemisphere still reaches cavities behind the lit crowns.
    float distant=field.y;
    float beam=exp(-opticalDepth)*distant;
    float sky=up*.69+field.z*.31;
    return vec2(beam,sky);
}
// Several metres of hot-side visibility. The light grid carries the
// mean thermal radiance after diffuse scattering. Add the optical-depth
// difference between a resolved fold and that coarse transport cell,
// leaving the large-scale falloff and indirect fill to the C++ sweeps.
float localFire(vec3 a,vec3 b,vec3 pa,vec3 pb,float w,float amp,
                vec3 reflected,float shape,float mass,vec3 turn){
    float margin=0.;
    int count=QUALITY>2.5?4:2;
    float stepSize=7.81/float(count);
    for(int k=0;k<4;k++){
        if(k>=count)break;
        float t=stepSize*(float(k)+.5);
        vec3 displacement=reflected*t;
        vec3 offset=displacement/frame[26].xyz;
        float raw=mix(textureLod(smokeField,a+offset,0.).r,
                      textureLod(smokeNext,b+offset,0.).r,frame[20].x)*mass;
        vec3 xa=pa+displacement,xb=pb+displacement;
        vec4 dome=steamEddy(xa*.00419,xb*.00419,w,amp);
        vec3 r=turn+.012*dome.xyz;
        vec4 roll=steamEddy(xa*.01043+r,xb*.01043+r,w,amp);
        vec3 folded=vec3(.172,.011,.481)+.038*dome.xyz+.024*roll.xyz;
        float fringe=steamEddy(xa*.0234+folded,xb*.0234+folded,w,amp).w;
        float contrast=1.54*dome.w+1.76*roll.w+1.367*fringe;
        float edge=mix(shape,contrast,ss(.0,2.73,t));
        float density=steamSigma(raw,edge);
        float mean=steamSigma(raw,.0);
        margin+=(density-mean)*stepSize;
    }
    return .421+.579*exp(clamp(-margin,-1.74,.672));
}
vec4 smoke(vec3 rd,float depth,float flameT,float flameOpacity,out float transAtFlame,float jitter){
    transAtFlame=1.;
    float cell=frame[25].w;
    if(cell<=0.)return vec4(0.);
    if(frame[26].w>1.5)return spray(rd,depth,jitter);
    vec3 dims=frame[26].xyz,b=frame[25].xyz;
    vec2 interval=bounds(-PAD,rd,max(b,frame[21].xyz),min(b+dims,frame[22].xyz));
    float first=max(interval.x,.02),last=min(depth,interval.y);
    if(last<first)return vec4(0.);
    float top=1.,front=1.;
    vec3 result=vec3(0.);
    int limit=QUALITY>2.5?334:QUALITY>1.55?149:QUALITY>.55?68:39;
    if(interactive){
        // Measure a cell in screen pixels, so the long lens can restore
        // the original integration budget from any viewing distance.
        float footprint=PIXELS*cell/max(1.,length(PAD));
        float farField=ss(8.,2.,footprint)*ss(13.,24.,TIME);
        limit=int(mix(float(limit),min(float(limit),QUALITY>1.5?62.:38.),farField)+.5);
    }
    float spacing=(QUALITY>2.5?.287:QUALITY>1.5?.55:.897)*cell;
    int steps=min(limit,max(19,int(ceil((last-first)/spacing))));
    float stride=(last-first)/float(steps);
    float t=first+stride*jitter;
    float c=dot(SUN,rd);
    float phaseLight=.752+.154*c*c+.993*phase(c,.77);
    float power=F1*ss(17.,7.,TIME)*(1.+.079*sin(65.71*TIME)+.049*cos(87.*TIME));
    vec3 origin=ENGINE-PAD;
    origin.y=clamp(origin.y-8.,-12.,40.);
    for(int i=0;i<334;i++){
        if(i>=steps||top<.008)break;
        vec3 p=rd*t-PAD;
        if(p.y>=-24.5){
            // A support bin covers the same distance in both cache sizes.
            ivec3 coarse=ivec3((p-b)/(dims.x*.075));
            bool channels=power>.001&&p.y<4.&&abs(p.z)<123.&&abs(p.x)<24.;
            if(!channels&&!occupied(coarse)){t+=stride;continue;}
            vec3 q=(p-b)/dims;
            float blend=frame[20].x,period=frame[20].y,age=frame[20].z;
            vec4 vb=textureLod(windB,q,0.);
            vec4 va=blend>=1.?vb:textureLod(windA,q,0.);
            vec3 velocity=mix(transport(va.xyz),transport(vb.xyz),blend);
            // Trace to both bracketing keys. Follow the expansion of the
            // cache grid only once. The backward and forward midpoints
            // need different velocities where the trench stream bends.
            vec3 gridVel=(p-vec3(.0,-24.5,.0))*max(.0,frame[20].w);
            vec3 relative=velocity-gridVel;
            float sec=min(period,29./max(1.,length(relative)));
            vec3 qStep=sec/dims;
            vec3 qa=q-relative*qStep*blend,qb=q+relative*qStep*(1.-blend);
            if(QUALITY>1.5&&blend<1.){
                vec3 vmA=transport(textureLod(windA,mix(qa,q,.5),0.).xyz);
                vec3 vmB=transport(textureLod(windB,mix(qb,q,.5),0.).xyz);
                vec3 left=mix(velocity,vmA,.683);
                vec3 right=mix(velocity,vmB,.683);
                qa=q-(left-gridVel)*(qStep*blend);
                qb=q+(right-gridVel)*(qStep*(1.-blend));
                velocity=mix(left,right,blend);
            }
            // Transport the secondary condensation fronts on overlapping
            // characteristics. Bound the displacement in the shear layer,
            // where the grid already resolves the fast primary motion.
            float speed=length(velocity);
            float rapid=ss(18.,91.,speed);
            vec3 outer=velocity+vec3(1.21,3.16,-1.91)*ss(19.,1.,speed);
            vec3 drift=outer*.793*inversesqrt(1.+dot(outer,outer)*.00294);
            float t0=fract(TIME/.793+.197)-.5,t1=fract(TIME/.793+.697)-.5;
            // Move the whole family of eddies with the spreading grid.
            vec3 hub=vec3(0.,-18.,0.);
            vec3 carry=(p-hub)*(.47+.53/(.97+.027*clamp(TIME,-4.,19.)))+hub;
            vec3 pa=carry-drift*t0,pb=carry-drift*t1;
            float eddyPhase=ss(.0,.5,abs(t0));
            float amp=inversesqrt(1.-1.51*eddyPhase*(1.-eddyPhase));
            vec4 large=steamEddy(pa*.00419,pb*.00419,eddyPhase,amp);
            vec3 turn=vec3(.354,.519,.017)+.009*large.xyz;
            vec3 bend=turn+.012*large.xyz;
            vec4 roll=steamEddy(pa*.01043+bend,pb*.01043+bend,eddyPhase,amp);
            vec3 f=roll.xyz;
            float nearPad=ss(143.,51.,length(p))*ss(119.,56.,p.y);
            float scale=(.274+.726*ss(6.,91.,length(p)))*(1.-.413*rapid);
            vec3 warp=(large.xyz*5.6+f*1.64)*scale;
            // The first fronts are thin relative to their radius. Let
            // unresolved lobes travel farther on the high-momentum side
            // of the roll, before the air entrained outside the trench
            // slows them. Bound the shift inside the volume support.
            vec3 slip=velocity*inversesqrt(229.+dot(velocity,velocity));
            float frontRoll=ss(51.,112.,abs(p.z))*ss(7.36,-.43,TIME);
            float reach=frontRoll*(.513+.487*rapid);
            float spread=7.17*large.w+4.54*roll.w;
            warp+=reach*((large.xyz*5.6+f*3.1)-spread*slip);
            float allowance=max(3.,32.-min(29.,length(relative)*sec));
            warp*=min(1.,allowance*inversesqrt(.001+dot(warp,warp)));
            warp/=dims;
            vec3 uvw=qa+warp;
            vec4 info=steamField(uvw,qb+warp,blend);
            float mass=2.*exp(-age*.074)*ss(57.,32.,age);
            // Two channels in the flame deflector turn the exhaust out
            // through the trench. Let the streams widen at the outlets.
            float stream=0.;
            if(channels){
                float z=abs(p.z);
                float centerY=-9.8-8.72*ss(.0,24.,z)+8.72*ss(61.,123.,z);
                float radius=5.91+ss(63.,121.,z)*12.;
                vec2 co=vec2(p.x,p.y-centerY)*vec2(.79,1.11);
                vec3 axial=n4(vec3(p.xy*.044,(z-TIME*68.)*.014)+f*.174).rgb-.5;
                float shear=1.+.737*axial.y+.282*f.x+.29*axial.x;
                stream=ss(radius*1.18,radius*.464,length(co)*shear)
                    *ss(115.,42.,z+axial.z*15.)*ss(-3.34,-2.64,TIME-z*.0067)
                    *ss(10.,4.127,TIME)*power;
            }
            if(info.x>.002||stream>.002){
                vec3 small=vec3(.172,.011,.481)+.038*large.xyz+.024*f;
                vec4 folds=steamEddy(pa*.0234+small,pb*.0234+small,eddyPhase,amp);
                float shape=(2.48-.94*nearPad)*large.w+(1.27+.49*nearPad)*roll.w
                            +(.683+.684*nearPad)*folds.w;
                shape+=frontRoll*(.734*roll.w+.821*folds.w);
                float turb=.45*roll.w+.343*folds.w+.186*f.y;
                if(QUALITY>1.5){
                    vec3 rim=small+.035*folds.xyz;
                    vec4 droplets=steamEddy(pa*.0574+rim,pb*.0574+rim,eddyPhase,amp);
                    shape+=(.347+.614*nearPad+.538*frontRoll)*droplets.w;
                    turb+=(.195+.314*nearPad+.296*frontRoll)*droplets.w;
                    if(nearPad>.026){
                        vec3 drift=rim+.024*droplets.xyz;
                        vec4 fineDrop=steamEddy(pa*.1231+drift,pb*.1231+drift,eddyPhase,amp);
                        shape+=nearPad*.786*fineDrop.w;
                        turb+=nearPad*(.357*fineDrop.w+.204*folds.x);
                    }
                }
                float temp=mix(va.w,vb.w,blend);
                if(QUALITY>1.5){
                    temp=textureLod(windB,qb+warp,0.).w;
                    if(blend<1.)temp=mix(textureLod(windA,uvw,0.).w,temp,blend);
                }
                float tracer=textureLod(hotB,qb+warp,0.).x;
                if(blend<1.)tracer=mix(textureLod(hotA,uvw,0.).x,tracer,blend);
                float raw=info.r*mass;
                float sigma=steamSigma(raw,shape);
                float absorb=1.-exp(-stride*(sigma*(1.+.295*tracer)+stream*.347));
                vec2 incoming=steamSun(uvw,qb+warp,pa,pb,eddyPhase,amp,turn,shape,mass,sigma,info.z,nearPad);
                float beam=incoming.x,up=incoming.y;
                if(frame[27].w>.5&&beam>.002){
                    vec3 proj=padProject(rd*t);
                    float border=max3(abs(proj));
                    if(border<.999){
                        vec3 st=.5+.5*proj;
                        st.z-=.00026;
                        float shade=texture(wideShadow,st);
                        beam*=mix(shade,1.,ss(.944,.999,border));
                    }
                }
                float vertical=ss(-16.,31.,p.y);
                float sky=up*(.62+.38*vertical);
                vec3 ambient=mix(vec3(.042,.055,.072),vec3(.173,.231,.309),sky);
                vec3 multiple=vec3(.218,.214,.196)*sqrt(beam)*(.54+.46*up);
                vec3 sunlight=vec3(1.61,1.434,1.236)*beam*phaseLight;
                float soot=ss(1.191,.513,up)*ss(165.,36.,p.y)*ss(.065,.396,raw);
                soot=mix(soot,1.,ss(.017,.292,tracer)*.746);
                vec3 albedo=mix(vec3(.988,.986,.97),vec3(.485,.415,.369),.884*soot);
                vec3 lit=(ambient+multiple+sunlight)*albedo;
                vec3 toFire=normalize(origin-p);
                float forwardScatter=phase(dot(rd,toFire),.426);
                float diffuse=decodeFire(info.a)*(.669+2.17*forwardScatter);
                if(QUALITY>1.5&&nearPad>.026&&diffuse>.034){
                    vec3 trench=vec3(.0,-11.,clamp(p.z,-71.,71.));
                    vec3 toward=normalize(mix(origin,trench,ss(35.,11.,p.y))-p);
                    float beamRatio=localFire(uvw,qb+warp,pa,pb,eddyPhase,amp,toward,shape,mass,turn);
                    diffuse*=mix(1.,beamRatio,nearPad*ss(.034,.21,diffuse));
                }
                vec3 tone=mix(vec3(1.,.232,.035),vec3(1.,.367,.081),ss(.28,9.4,diffuse));
                lit+=tone*diffuse*2.91*max(.168,.779+(.388+.275*nearPad)*turb+(.235+.184*nearPad)*folds.w);
                lit*=1.-.53*tracer;
                lit+=vec3(17.15,6.77,1.05)*pow(temp,3.9)*(.73+.924*turb);
                lit+=vec3(46.,14.9,2.83)*square(tracer)*temp*max(.05,.63+1.73*turb);
                lit+=stream*(vec3(24.7,5.23,.35)+vec3(32.48,11.21,2.41)*ss(.45,.97,stream))
                        *(.71+1.46*turb);
                lit=mix(lit,vec3(.549,.673,.786),1.-exp(-t*.000033));
                // The smoke segment behind the luminous jet is obscured by
                // its soot and hot products. Split the cell crossing the
                // optical centre so the two source terms vary continuously.
                float before=sat(.5+(flameT-t)/max(stride,.0001));
                result+=lit*absorb*top*(1.-flameOpacity*(1.-before));
                front*=1.-absorb*before;
                top*=1.-absorb;
            }
        }
        t+=stride;
    }
    transAtFlame=front;
    return vec4(result,1.-top);
}

// The texture contains successive physical cross sections of the stream
// tubes, computed in double precision by Gas::solve for this exact MET.
uniform sampler2D gasTube;
uniform sampler3D shearMap,jetMap,carrierMap;
vec4 profileAt(float z,float radius,float level){
    // A section of the axisymmetric flow field at the local back pressure.
    // The atlas holds partial density, static temperature, film fraction
    // and static pressure relative to the reference gas at the outlet.
    vec4 v=textureLod(jetMap,vec3(z/44.592,radius/22.296,level*.125),0.);
    return vec4(v.x*v.x/.49,v.y*(2080./.679),v.z,v.w*v.w/.431);
}
vec4 shroud(float a,float d,float cycle){
    return textureLod(jetMap,vec3((.5+191.*fract(a))/192.,(.5+95.*sat(d/5.85))/96.,
                                 (16.5+111.*fract(cycle))/128.),0.);
}
vec2 shearAt(vec2 r,float axial,float age){
    // Two scalars follow the turbulent layer in its convective frame.
    // Map the radius onto the section's instantaneous rms width.
    vec2 p=clamp(r/4.57+.5,vec2(.00626),vec2(.99374));
    float a=clamp(age*.8,.0,7.9999);
    vec2 q=vec2(mod(floor(a),3.),floor(a/3.));
    vec2 v=vec2(mod(floor(a)+1.,3.),floor((a+1.)/3.));
    vec2 start=textureLod(shearMap,vec3((p+q)/3.,axial),0.).rg;
    vec2 end=textureLod(shearMap,vec3((p+v)/3.,axial),0.).rg;
    return mix(start,end,fract(a));
}
vec4 gasAt(float u,float row){
    return textureLod(gasTube,vec2(u,(.5+row)*.2),0.);
}
// Approximate the sunlight path through the independently moving streams
// in the same expanding grid used for eye rays. Stop at either cap.
float clusterColumn(vec3 p){
    if(p.z<.0||p.z>640.)return .0;
    float x=(sqrt(676.+2456.*p.z)-26.)*(.5/614.);
    float u=(.5+383.*x)/384.;
    vec2 beam=gasAt(u,4.).xy;
    float span=1.095*(beam.y+1.92*beam.x);
    vec2 st=p.xy*(.5/span)+.5;
    if(max(abs(st.x-.5),abs(st.y-.5))>.493)return .0;
    vec3 density=textureLod(carrierMap,vec3(st,(.5+95.*x)/96.),0.).rgb;
    return dot(density*density,vec3(16.,32.,64.)*vec3(.166,.184,.083))*gasAt(u,1.).y;
}
float sunward(vec3 q,vec3 ray,float size){
    float integrated=.437*clusterColumn(q+ray*(.2185*size))
        +.774*clusterColumn(q+ray*(.824*size))
        +1.219*clusterColumn(q+ray*(1.8205*size))
        +1.784*clusterColumn(q+ray*(3.322*size));
    return exp(-integrated*size);
}
vec3 blackBody(float kelvin){
    // Planck radiance integrated against the CIE 1931 colour matching
    // functions every nanometre. The fit in tools/thermal.py uses the
    // same radiometric scale as sunColor(). Clamp at the gamut boundary.
    float t=clamp(kelvin,850.,2750.);
    float x=(t-1800.)*.001;
    vec3 v=vec3(-.07257985,-.00216110,.00183517);
    v=v*x+vec3(.08210544,.00525735,-.00755822);
    v=v*x+vec3(-.00201239,-.00774550,.00226303);
    v=v*x+vec3(-.02022497,-.01381910,.06497261);
    v=v*x+vec3(.00137734,.24667017,.06178565);
    v=v*x+vec3(2.75447237,.20798521,-.00685817);
    float r=exp(23000.*(1./1800.-1./t)+v.x);
    return r*vec3(1.,max(vec2(0.),v.yz));
}
vec4 jetProfile(vec4 r2,float sharpness){
    return exp(-r2*(sharpness*r2+(1.-sharpness)));
}
vec4 exhaust(vec3 rd,float depth,float jitter,out float tJet,out float heat){
    tJet=1.e12;heat=0.;
    if(JET_END<=.001)return vec4(0.);
    bool carbon=STAGE<1.5,one=STAGE>2.5;
    float vacuum=1.-pow(max(.0,PRESSURE),.309);
    // The F-1 cluster recirculates a little spent gas between the bells
    // and the heat shield. Its optical depth falls as the plume expands.
    float returning=carbon?ss(.19,.062,PRESSURE):0.;
    // D5-15796-1, p. 4-2. From about 28 to 40 km, combustion
    // luminosity gives way to sunlight scattered by the expanding fan.
    // Treat the narrow near-base region separately from the mixed column.
    float ash=carbon?ss(27800.,40500.,ALTITUDE):0.;
    float height=carbon?min(JET_END,ALTITUDE+13.6):min(JET_END,265.);
    mat3 worldJet=transpose(mat3(frame[9].xyz,frame[10].xyz,-AXIS));
    vec3 ro=worldJet*(-ENGINE),v=worldJet*rd;
    if(!carbon&&!one){
        ro.xy=mat2(.711,-.703,.703,.711)*ro.xy;
        v.xy=mat2(.711,-.703,.703,.711)*v.xy;
    }
    float r0=one?2.43:carbon?9.82:6.19;
    vec2 chord=jetClip(ro,v,r0,height,JET_SPREAD*1.23,-.131);
    if(returning>.0){
        vec2 back=jetClip(ro,v,8.7,2.,.0,-5.8*ss(.0,.21,returning));
        if(back.y>back.x){
            if(chord.y>chord.x)chord=vec2(min(back.x,chord.x),max(back.y,chord.y));
            else chord=back;
        }
    }
    float first=max(.0,chord.x),last=min(chord.y,depth);
    if(last<=first)return vec4(0.);
    tJet=(first+last)*.5;
    float trans=1.;
    vec3 light=vec3(0.);
    float close=ss(169.,25.,length(ENGINE))*ss(.061,.217,PRESSURE);
    int steps=QUALITY>2.5?130+int(close*108.):QUALITY>1.5?78+int(close*77.):QUALITY>.5?48:31;
    if(!carbon)steps=int(float(steps)*.683);
    // Distribute steps roughly logarithmically for nearly axial views.
    // This preserves the thin shear layer at the lip of every nozzle.
    float nearZ=max(.0,ro.z+first*v.z)+17.;
    float farZ=max(.0,ro.z+last*v.z)+17.;
    float ratio=clamp(farZ/nearZ,.046,23.);
    float start=first;
    // In a foreshortened view the entry depth changes rapidly across
    // the cone. A per-ray grid leaves concentric bands under magnification.
    // Share planes perpendicular to the engine axis and clip the end cells.
    bool axial=carbon&&dot(FORWARD,AXIS)>.62&&v.z<-.46&&TANF<.041&&length(ENGINE)>900.;
    float zIn=.0,layerID=.0,plane=.0,ratioZ=.0;
    if(axial){
        // log((z+14)/8) spans 0 to 4.41 between -6 m and +640 m.
        float pitch=4.41/(QUALITY>2.5?228.:QUALITY>1.5?161.:QUALITY>.5?103.:73.);
        zIn=ro.z+v.z*first;
        layerID=floor(log(max(1.,(zIn+14.)/8.))/pitch);
        plane=8.*exp(pitch*layerID);
        ratioZ=exp(-pitch);
        steps=238;
    }
    float scintillation=1.+.038*sin(TIME*62.561)+.027*sin(TIME*104.584);
    float hot=0.,moment=0.;
    vec3 localSun=worldJet*SUN;
    float profileZ=(.5+15.*sqrt(sat(-.1*log(max(.00001,PRESSURE)))))/16.;
    float forwardGain=.793+.893*phase(dot(rd,SUN),.683);
    for(int i=0;i<238;i++){
        if(i>=steps||trans<.009||start>=last)break;
        float end;
        float fraction=jitter;
        if(axial){
            end=clamp(first+(plane-14.-zIn)/v.z,start,last);
            // Decorrelate the sample in successive strata. Adjacent rays
            // measure nearly the same column even at maximum magnification.
            float phase=fract(.5+(layerID-float(i))*.618034);
            fraction=mix(phase,jitter,.16);
            plane*=ratioZ;
        }else{
            float u=float(i+1)/float(steps);
            end=mix(first,last,u/(ratio*(1.-u)+u));
        }
        float dt=end-start;
        float sampleT=mix(start,end,fraction);
        vec3 q=ro+v*sampleT;
        start=end;
        float d=max(0.,q.z);
        float x=(sqrt(676.+2456.*d)-26.)*(.5/614.);
        float coord=(.5+383.*x)/384.;
        vec4 sec=gasAt(coord,0.);
        float width=sec.x,space=sec.y,mixing=sec.z;
        float r=length(q.xy);
        if(r>space+width*2.165)continue;
        vec4 gas=gasAt(coord,1.),momentum=gasAt(coord,2.);
        vec4 thrust=gasAt(coord,3.);
        float rho=gas.y,temperature=gas.x,stir=ss(.0,7.1,d);
        // Follow the retarded time and width of the expanding sections.
        // Three convective scales break up the reacting shear surface.
        float lift=ss(.066,.001,PRESSURE);
        float porous=lift*ss(7.,58.,d);
        vec2 local=q.xy/max(1.,width);
        vec3 co=vec3(local*.043,sec.w*9.68-TIME*1.682);
        vec3 roll=textureLod(eddyMap,co,0.).rgb-.5;
        vec3 fold=n4(vec3(local*.113,sec.w*22.81-TIME*3.88)+roll*.211).rgb-.5;
        vec3 fine=n4(vec3(local*.289,sec.w*58.26-TIME*9.74)+fold*.147+roll*.19).rgb-.5;
        vec3 torn=n4(vec3(local*.835,sec.w*92.7-TIME*17.397)+fine*.172+fold*.152).rgb-.5;
        float turbulent=dot(roll,vec3(.98,.57,.41))+dot(fold,vec3(.53,.68,.45))
                      +.58*fine.g+.29*torn.r;
        vec2 warp=roll.xy*1.14+fold.xy*.717+fine.xy*.328+torn.xy*.114;
        float breakUp=(.517+.783*mixing)*(.138*ss(.0,1.36,d)+.862*stir)*(1.-.623*lift);
        vec2 pos=q.xy+warp*width*breakUp;
        float radius=length(pos);
        vec4 offset=pos.xyxy*vec4(1.,1.,-1.,-1.);
        float stretch=1.+breakUp*(.34*fold.y+.37*roll.z);
        float widthInv=1./max(.1,width*stretch*(1.-.132*porous));
        float invW2=widthInv*widthInv;
        vec4 r2=max(vec4(0.),vec4(radius*radius+space*space)-2.*space*offset)*invW2;
        float central=radius*radius*invW2;
        float sharpen=mix(.94,.405,mixing);
        float merge=one?0.:.188*stir*mixing;
        vec4 power=thrust*thrust;
        float middle=momentum.w*momentum.w;
        float f=dot(power,jetProfile(r2,sharpen))+middle*exp(-central*(sharpen*central+1.-sharpen));
        float inner=min(central,mix(1.e4,min(min(r2.x,r2.y),min(r2.z,r2.w)),one?0.:1.));
        float minRadius=sqrt(max(.0,inner));
        vec2 layer=vec2(0.);
        float coherence=0.,chamber=0.,wallGas=0.,shockHeat=0.,bend=0.,exitPower=0.;
        float shell=0.,lipWave=0.;
        vec4 jacket=vec4(.0);
        float interfaceK=0.;
        vec3 reflectedSheath=vec3(.0);
        if(carbon&&minRadius<2.051){
            // Track the shear about each F-1 separately until they merge.
            bool major=abs(pos.x)>abs(pos.y);
            float lateral=major?pos.x:pos.y;
            vec2 n=major?vec2(sign(lateral),0.):vec2(0.,sign(lateral));
            float nearDrive=major?(pos.x>0.?power.x:power.z):(pos.y>0.?power.y:power.w);
            if(central==inner){n=vec2(0.);nearDrive=middle;}
            vec2 localJet=(pos-n*space)*widthInv;
            float offset=dot(n,vec2(.278,.396));
            // The advection speed is a fraction of the core speed. A
            // second, slower roll describes the large mixing structures.
            float z=(sec.w*137.18-TIME*64.343)+offset+.062*roll.z;
            float age=28.67*mixing+.56*stir;
            layer=shearAt(localJet,z,age);
            float original=exp(-inner*(sharpen*inner+1.-sharpen));
            float weight=ss(2.04,1.57,minRadius)*ss(.582,.243,mixing);
            // Do not introduce seams at a boundary of two chambers.
            float gap=abs(max(abs(pos.x),abs(pos.y))-space*.5);
            float other=abs(abs(pos.x)-abs(pos.y));
            float edge=ss(.0,.677*width,min(gap/1.22,other+ss(space*.5,.0,radius)*space));
            coherence=weight*(.087+.913*edge);
            f=max(.0,f+coherence*nearDrive*(layer.r-original));
            if(d<44.49){
                float nearR=length(pos-n*space);
                float widthBlend=ss(38.04,12.47,d)*ss(1.991,1.26,minRadius);
                float nearLip=ss(1.866+(1.-PRESSURE)*.57*d+.263*d,1.791+.089*d,nearR);
                widthBlend*=mix(nearLip,1.,ss(.044,5.41,d));
                // To first order a wrinkled shear interface displaces
                // all the mean scalar profiles by the same amount.
                float shift=(layer.g-.243)*(.129+.431*stir)*coherence;
                float axial=d*max(.69,1.+.095*turbulent+.083*fold.x);
                vec4 profile=profileAt(axial,max(.0,nearR+shift),profileZ);
                chamber=widthBlend*(.27+.73*edge);
                float fraction=profile.x/(.066+profile.x);
                float scalar=sat(profile.z*1.21);
                exitPower=nearDrive;
                shockHeat=clamp(profile.y+scalar*798.-temperature,-604.,429.)*fraction;
                float partial=profile.x*mix(1.,.557,scalar)/max(.007,rho);
                float adj=clamp(partial-.914*original,-.78*original,.621);
                f=max(.0,f+chamber*nearDrive*adj);
                wallGas=scalar*fraction;
                // A cool shear layer surrounds the incandescent core. Its
                // residence time varies along the corrugated interface.
                // Convect small folds with the outer, slower part of the jet.
                vec3 advected=vec3(localJet*.272,sec.w*152.68-TIME*5.137+offset);
                vec3 eddy=n4(advected+fold*.163).xyz-.5;
                vec3 crack=n4(advected*2.63+eddy*.192+fine*.072).xyz-.5;
                float wave=dot(eddy,vec3(.482,.813,.673))+dot(crack,vec3(.397,.468,.21));
                lipWave=wave*ss(16.,5.,d)*edge;
                shell=exitPower*ss(.0,.43,d)*ss(12.36,4.86,d)*ss(1.468,1.022,minRadius);
                shell*=ss(.348,.72,.436+.476*layer.g+.571*wallGas);
                bend=clamp(abs(profile.w-PRESSURE/.673),.0,1.);
                // A second, thinner flow follows the cooler outer layer
                // until the surrounding hot material disperses it. Resolve
                // the radial profile from its integrated column, centroid,
                // variance and transient luminous fraction.
                if(d<6.35&&PRESSURE>.022&&nearR>.571&&exitPower>.001){
                    vec2 point=q.xy-n*space;
                    float azimuth=atan(point.y,point.x)/tau;
                    float travel=d*(1.-.32*vacuum);
                    float phase=TIME*(18.34+.64*offset)+.8*offset+.037*roll.y;
                    // Follow an angular material element, with additional
                    // irregularity where the film stretches across it.
                    float a=azimuth+.379*offset+TIME*(.162+offset*.152);
                    vec2 rim=point;
                    float turn=ss(.087,1.361,travel);
                    vec3 path=vec3(rim*.211,(travel-TIME*75.24)*.18+offset);
                    vec3 curl=textureLod(eddyMap,path,0.).xyz-.5;
                    vec3 rough=textureLod(eddyMap,path*2.41+curl*.085,0.).yzx-.5;
                    vec3 fringe=n4(path*5.38+rough*.071+curl*.108+offset).xyz-.5;
                    float small=dot(rough,vec3(.472,.56,.461))+dot(fringe,vec3(.48,.55,.416));
                    float bendA=dot(curl,vec3(.481,.721,.729))+.786*small;
                    float u=travel+(.28*bendA+.177*crack.x+.137*roll.z)*turn;
                    float v=a+.0046*small+.0061*curl.y;
                    vec4 coat=shroud(v,u,u*.151-phase);
                    vec4 shear=shroud(-v+.642,u,1.447*phase-u*.216+.024*small);
                    // Restore column energy before combining the
                    // populations travelling at different slip speeds.
                    float ma=square(coat.r/.537)*.687,mb=square(shear.r/.537)*.313;
                    vec4 contour=mix(coat,shear,mb/max(.00012,ma+mb));
                    float mean=1./(1.+.456*travel+.269*travel*travel);
                    float column=mix(ma+mb,mean,.241);
                    column*=exp(turn*(.261*bendA+.198*small+.233*fringe.y-.011));
                    float location=(contour.g-.5)/.615-.15;
                    float deviation=contour.b/1.921;
                    float ion=square(contour.a/1.24);
                    float warm=sat(1.-column+.86*ion);
                    float ripple=.26*crack.y+.38*eddy.z+.414*bendA;
                    float blend=ss(5.85,3.68,travel)*ss(.022,.251,PRESSURE)*ss(.023,.568,exitPower);
                    blend*=ss(1.725,1.316,minRadius)*ss(.0,.41,edge);
                    float radial=length(point)-1.858*mix(1.,width/1.858,.679)
                               -location-.242*ripple*turn-.192*width*breakUp*dot(warp,normalize(point));
                    float sigma=.029+deviation;
                    float support=ss(.143,.431,column);
                    float curtain=19.53*column*support;
                    float skin=curtain*.398942/sigma*exp(-.5*square(radial/sigma));
                    jacket=vec4(skin,blend,support*ss(-2.63*sigma,-.23*sigma,radial),warm);
                    // The dark sheath sees the incandescent stream below
                    // and its neighbours across each narrow gap. A vertical
                    // cylinder presents a different solid angle of fire on
                    // its inward and outward sides. Follow ribbon structure
                    // with the slower population of the annular flow.
                    vec2 outwards=point/max(length(point),.01);
                    vec3 filament=textureLod(eddyMap,vec3(outwards*.252,
                        .017*travel-.109*phase)+.031*curl+.021*roll,0.).rgb-.5;
                    float bands=dot(filament,vec3(.88,.926,.512));
                    float exposure=sat(.53-.46*dot(n,outwards));
                    float fuel=sat(.555+.679*bands+.403*bendA-.131*small);
                    float incident=(.17+.614*square(warm)+.201*ss(.26,2.23,travel))*
                        (.45+1.074*exposure)*(.51+1.24*fuel);
                    reflectedSheath=incident*vec3(.31,.105,.023)
                        +vec3(.018,.026,.031)*sat(.43+dot(localSun.xy,outwards)*.481);
                    interfaceK=1003.+288.*warm+145.*ripple+134.*ss(.016,.134,ion)+119.*small+58.*bands;
                }
            }
        }
        float high=carbon?ss(.061,.008,PRESSURE):.0;
        float transition=high*ss(5.,27.,d);
        float freeFlight=ss(.00364,.0002,PRESSURE);
        vec3 ensemble=vec3(.0);
        float carbonK=1250.;
        if(transition>0.){
            vec2 dims=gasAt(coord,4.).xy;
            float span=1.095*(dims.y+1.92*dims.x);
            // The slab is indexed in the expanding coordinate system. A
            // small eddy displaces all concentrations together. Do not
            // recalculate a mean blur across the four separated streams.
            vec2 st=(q.xy+(.618*warp+.211*fine.xy+.113*torn.yz)*width*breakUp)*(.5/span)+.5;
            vec4 aerosol=textureLod(carrierMap,vec3(st,(.5+95.*x)/96.),0.);
            ensemble=aerosol.xyz*aerosol.xyz*vec3(16.,32.,64.);
            carbonK=750.+1900.*aerosol.w;
            float density=dot(ensemble,vec3(.653,.269,.078));
            f=mix(f,density,transition);
        }
        float shape=1.-exp(-.84*f);
        float mixed=shape+merge*ss(1.42,.03,radius/(space+width))*FIRE;
        float gate=ss(-.084,.057,q.z)*ss(640.,461.,d);
        if(carbon){
            float rim=1.85+d*(.116+.383*vacuum);
            gate*=mix(ss(rim+.056,rim-.116,minRadius/widthInv),1.,ss(.0,6.89,d));
        }
        float mass=f*gate*rho;
        if(!carbon){
            // A tenuous hydrogen exhaust. Keep the bright annular
            // boundary separate from the much more transparent core.
            // Use the age and expansion of each parcel for the short,
            // warm ignition transient and the longer-lived blue light.
            float age=sec.w;
            float startAt=one?(TIME<8500.?552.2:9856.2):164.;
            float localTime=TIME-startAt-age;
            float burn=one?(TIME<8500.?2.:3.):1.3;
            float flash=ss(.0,1.16,localTime)*ss(1.39,.612,localTime/burn);
            float flare=ss(1.23,.66,localTime/burn);
            float energy=sat(temperature/1370.);
            float lip=exp(-d*.418);
            // Keep a small proportion of coherent streaks parallel to the
            // spreading gas. The features advect with a separate velocity
            // for the entrained edge. Avoid stationary radial ripples.
            vec2 stream=q.xy/(width+space);
            vec3 slow=textureLod(eddyMap,vec3(stream*.153,(age-TIME*.346)*3.38)+.711,0.).xyz-.5;
            vec3 streak=n4(vec3(stream*.513+slow.xy*.106,(age-TIME*.269)*5.96)).rgb-.5;
            float striation=dot(slow,vec3(.713,.413,.597))+dot(streak,vec3(.91,.71,.2));
            float shear=stir*(.16*striation+.039*fold.x);
            float edge=.927-shear;
            float band=max(.087,.124+.076*stir+.041*striation);
            vec4 rings=exp(-pow(abs(sqrt(r2)-edge)/band,vec4(2.)));
            float centre=exp(-square((minRadius-edge)/band));
            float skin=dot(rings,power)+middle*exp(-square((sqrt(central)-edge)/band));
            float braid=clamp(1.+.798*turbulent+1.78*striation,.061,2.611);
            float path=rho*gate*ss(171.,54.,d);
            float core=mass*max(.053,1.+.579*turbulent+.963*striation);
            float sheet=skin*path*braid;
            float ions=pow(max(.01,rho),.188)*(.143+.857*energy*energy);
            float under=1.-exp(-.72*d);
            float glow=(.334+.631*ions)*(.828+.289*lip);
            float blue=ions*(.27*core+.652*sheet)+.118*core*under;
            vec3 source=vec3(.162,.337,.654)*blue;
            source+=vec3(.675,.321,.157)*glow*(.314*lip*core+(.406*lip+.062*ions)*sheet);
            // As the ignition front clears the nozzle the radiating
            // volume expands and cools quickly. Preserve the visible
            // temperature variation across the leading edge.
            float front=flash*glow*(.466*core+sheet)*(.61+.63*flare);
            vec3 warm=mix(vec3(.538,.547,.724),vec3(1.,.647,.391),sat(.196+.847*energy+striation));
            source+=warm*front;
            source+=vec3(.077,.157,.263)*core*glow*(.486+.798*centre);
            float opticalDepth=(.021*core+.039*sheet)*dt;
            float miss=exp(-opticalDepth);
            float travel=opticalDepth<.001?dt:dt*(1.-miss)/opticalDepth;
            light+=source*((one?.497:.323)*travel*trans);
            moment+=sampleT*trans*(1.-miss);
            trans*=miss;
            continue;
        }
        // Cooler fuel-rich gas flows along the outside of each stream.
        // It absorbs light from the core until it entrains enough oxygen.
        float film=exp(-square((minRadius-.851+.117*fold.z+.089*fine.y)/.213));
        film=mix(film,layer.g*1.142,coherence);
        film=mix(film,wallGas,.581*chamber);
        float stripe=dot(fine,vec3(.946,.82,.34))+.81*fold.z+.67*torn.g;
        float wear=clamp(2.59*lipWave+.385*stripe,-.91,.95)*ss(11.,3.,d);
        float remnants=gas.w*exp(clamp(2.66*stripe+1.37*roll.y+1.57*fold.x-.046*d+wear,-2.34,1.747));
        float veil=film*remnants*rho*gate*5.961*ss(.048,.386,f);
        veil+=chamber*exitPower*wallGas*gate*exp(-d*.293)*.441*ss(.175,.74,f);
        veil*=exp(wear*.887);
        veil=mix(veil,gate*jacket.x,jacket.y);
        float dye=ss(.037,.612,mixed+.123*turbulent*stir);
        float flicker=clamp(.52+1.21*turbulent,.0,1.);
        float reaction=gas.z;
        float mixHeat=(dye-.726)*(.49+.51*stir);
        float incandescent=layer.r-layer.g;
        float reactionZone=sat(4.*layer.r*(1.-layer.r));
        float temp=temperature-78.-112.*reaction+mixHeat*746.
                   +(467.*turbulent+124.*stripe)*(.546+.454*stir)*(1.-.63*porous)
                   +coherence*(91.*incandescent+224.*reactionZone-171.*layer.g);
        temp+=chamber*shockHeat*.57;
        temp+=shell*(286.*ss(.27,-.684,wear)-246.*lipWave);
        temp+=176.*vacuum+122.*ss(86.,193.,d);
        temp-=sat(remnants)*(453.+328.*film)*(1.-.879*jacket.y);
        temp*=.803+.197*sqrt(sat(f*1.84));
        temp+=porous*(187.+223.*ss(.001,.35,f)-85.*ss(85.,344.,d));
        float rarefied=mix(.912,.468,porous);
        float k=mass*(.518+.396*reaction)*rarefied*ss(998.,1723.,temp);
        float sootTemp=758.+494.*ss(.93,.0,remnants)+357.*flicker;
        k*=1.-jacket.y*jacket.z;
        sootTemp=mix(sootTemp,interfaceK,jacket.y);
        float back=0.;
        if(returning>.0&&q.z<2.){
            // D5-15796-1 §4.1.1. Gas trapped between the merging
            // streams spreads radially at the 3.49 m base shield.
            // Keep it out of the bells and let it cool in the skirt.
            float h=-q.z;
            float turn=ss(1.1,3.49,h);
            float clearance=length(vec2(max(abs(q.x),abs(q.y))-4.47,min(abs(q.x),abs(q.y))));
            float gap=min(r,clearance)-mix(1.86,1.2,ss(.0,2.76,h));
            vec3 drift=vec3(q.xy*(1.-.18*turn),h+.45*turn*r-TIME*8.);
            vec3 eddy=n4(drift*.024).xyz-.5;
            float curl=n4(drift*.071+eddy*.18).z-.5;
            float pockets=sat(.54+1.23*eddy.x+.77*curl);
            float edge=5.52+.94*turn+.69*eddy.y+.44*curl;
            float pocket=ss(-.19,.52,gap)*ss(edge+1.1,edge-.8,r);
            float ceiling=mix(3.49,5.75,ss(4.83,6.17,r));
            ceiling*=ss(.0,.21,returning);
            float trapped=ss(-1.96,.36,h)*ss(ceiling,ceiling-1.94,h);
            float dilution=mix(.085,1.,ss(.002,.066,PRESSURE))*(.24+.76*CENTRE);
            float flash=residualGlow(TIME);
            back=returning*FIRE*pocket*trapped*(.061+.164*pockets)*(dilution+.24*flash);
            float baseK=1362.+224.*pockets-214.*turn+184.*flash;
            sootTemp=mix(sootTemp,baseK,sat(back*16.));
        }
        // Cooled carbon remains an absorber after it stops glowing.
        // The outer surface scatters sunlight, the core sees skylight
        // and emission from neighbouring hot products.
        float diluted=ss(1852.,1143.,temp)*(1.-lift);
        float cold=mass*diluted*ss(7.1,54.,d)*(.466+.326*reaction);
        // After expansion the residual particles scatter sunlight even
        // when the gas is too cool for appreciable visible emission.
        float mist=mass*porous*(.052+.24*ss(1880.,973.,temp));
        cold+=mist;
        // Pass extinction to the advected mixed column in the lower
        // atmosphere. Keep the high altitude expanding lobes separate.
        float merged=ss(.018,.083,PRESSURE)*ss(87.,217.,d);
        cold*=1.-merged;
        k*=1.-merged*ss(133.,282.,d);
        float exting=k+veil+back+cold;
        vec3 diluteEnergy=vec3(.0);
        if(transition>0.){
            // Scattering by cooling particles gradually overtakes emission.
            // Cold combustion products remain sunlit after the last hot
            // material is carried away from the base of the vehicle.
            float env=ss(.087,.37,ensemble.r);
            // The sharp transverse concentration differences within each
            // stream indicate entrainment before complete thermal mixing.
            float coating=min(1.,ensemble.y/max(.042,ensemble.x)*.413);
            float contact=4.*coating*(1.-coating);
            float pocket=clamp(.87+.816*turbulent+.387*stripe,.27,1.61);
            float shed=mix(.83+.189*turbulent,pocket,.37+.626*contact);
            float coreK=carbonK+(.39+.61*env)*(163.+81.*reaction+119.*turbulent+37.*stripe)
                +54.*ss(8.,95.,d)+contact*68.;
            float bright=max(.0,coreK);
            float mixedAsh=ash*ss(5.,47.,d);
            float packet=residualGlow(TIME-sec.w)*ss(121.,14.,d);
            float cool=ss(.00092,.000133,PRESSURE);
            float fill=mix(.121,.026,freeFlight)*(1.-.831*cool);
            fill*=exp(-5.61*mixedAsh);
            float excess=exp(-max(.0,d-11.)/(18.+7.*turbulent+7.*packet));
            fill+=(.086+.414*packet)*excess*ss(24000.,46000.,ALTITUDE);
            bright+=packet*151.;
            vec3 emitted=blackBody(clamp(bright,780.,2468.))*fill;
            // A two-lobe phase function resolves forward and reverse views.
            // The rarefied layers transmit most of the background.
            float scatter=.736*phase(dot(rd,SUN),.572)+.264*phase(dot(rd,SUN),-.277);
            float lit=sat(.658+dot(q.xy,localSun.xy)*.369/(space+width)+.153*turbulent);
            if(QUALITY>1.5&&ensemble.r+ensemble.g+ensemble.b>.014)
                lit=sunward(q,localSun,width);
            vec3 daylight=vec3(.083,.126,.193)+sunColor()*scatter*SUNVIS*(.273+1.179*lit);
            float suspended=dot(ensemble,vec3(.13,.082,.086))*(.36+.71*freeFlight);
            // The broad population is carried by gas moving across the
            // four streams. It dominates the light between the heavier,
            // narrower curtains in a ground-based tracking image.
            suspended+=mixedAsh*dot(ensemble,vec3(.277,.048,.019));
            float luminous=dot(ensemble,vec3(.029,.274,.112))*ss(973.,1547.,bright);
            float absorb=dot(ensemble,vec3(.052,.037,.047));
            float clear=1.-.82*max(freeFlight,mixedAsh);
            float norm=suspended+clear*(luminous+absorb);
            float strength=transition*rho*gate*shed;
            diluteEnergy=strength*(emitted*luminous+daylight*suspended+vec3(.016,.012,.009)*absorb*clear);
            // Interpolate absorption and emission coefficients before
            // integration to avoid a discontinuity during rarefaction.
            exting=exting*(1.-transition)+strength*norm;
        }
        if(exting>.000001){
            float shadow=sat(.47+dot(q.xy,localSun.xy)*.49/(space+width)+.223*turbulent);
            float glow=ss(161.,49.,d)*ss(5.,31.,d);
            vec3 onCloud=vec3(.047,.055,.071)+vec3(.306,.264,.213)*square(shadow)*forwardGain;
            onCloud+=vec3(.781,.269,.053)*glow*(.364+1.239*ss(.12,.92,f))*(1.-.83*porous);
            onCloud+=max(merged,ss(158.,409.,d)*ss(.003,.062,PRESSURE))*
                     vec3(.841,.766,.623)*(.44+.912*shadow)*forwardGain;
            vec3 fire=blackBody(clamp(temp,720.,2556.))*scintillation;
            // Only part of a mixed volume is incandescent. Reduce this
            // filling fraction as a rarefied jet opens into the upper air.
            float lumScale=mix(.138,.063,lift)*(.644+.356*ss(.18,.964,f));
            fire*=lumScale*mix(1.,1.820,ss(10.,3.,d)*ss(.025,.37,PRESSURE)*ss(.47,.976,f+exitPower*.44));
            fire+=onCloud*diluted;
            vec3 hazy=blackBody(sootTemp)*mix(.233,.044,returning)+vec3(.021,.018,.016)+.093*onCloud;
            // The cooler absorbing skin is also illuminated from below
            // and by the sky. Keep emission in scene-linear units.
            hazy+=jacket.y*reflectedSheath;
            vec3 emitted=((1.-transition)*(fire*k+hazy*(veil+back)+cold*onCloud)+diluteEnergy)/exting;
            float miss=exp(-dt*exting);
            moment+=sampleT*trans*(1.-miss);
            light+=trans*(1.-miss)*emitted;
            trans*=miss;
        }
        // Refractivity is proportional to bulk density. Around an F-1 the
        // optically clear, heated air extends beyond the incandescent soot.
        // Include the low-pressure interval downstream of each compression.
        // Integrate the path divided by distance to the camera, so a
        // difference of two adjacent rays gives the transverse gradient.
        if(PRESSURE>.018&&trans>.007){
            float airK=mix(305.,225.,ss(0.,14000.,ALTITUDE));
            float radial=minRadius-.175*stripe-.094*fine.r-.092*fold.x;
            float blend=ss(1.244+.677*stir,.824,radial);
            float reach=blend*ss(.0,.76,d)*ss(508.,273.,d)*max(FIRE,sat(f));
            float mixedK=airK+max(.0,temp-airK)*sat(.614*f+.296*reach);
            float ratioP=1.+chamber*(.34*bend-.167);
            float deficit=(1.-ratioP*airK/max(airK,mixedK));
            float lever=max(.0,1.-sampleT/depth);
            hot+=deficit*reach*trans*dt*mix(.31,1.,lever)/max(1.,sampleT);
        }
    }
    if(trans<.9999)tJet=moment/(1.-trans);
    heat=sqrt(sat(hot*PRESSURE*1.273));
    float attenuation=exp(-length(ENGINE)*.000022*exp(-HEIGHT*.000099));
    return vec4(light*attenuation,(1.-trans)*attenuation);
}

// Recirculating layer over the launcher. Local +y points toward the
// heat shield. The full-resolution scalar field occupies the first 80
// rows and the half-resolution transport field starts at row 80.
uniform sampler3D startA,startB;
vec4 lightoff(vec3 rd,float depth,float jitter,inout float tJet,inout float heat,vec4 jet){
    if(TIME<=-4.||TIME>=-1.5)return jet;
    mat3 world=transpose(mat3(frame[9].xyz,AXIS,frame[10].xyz));
    vec3 ro=world*(-ENGINE),v=world*rd;
    const vec3 lo=vec3(-14.,-3.0625,-14.),dim=vec3(28.,17.5,28.);
    vec2 ray=bounds(ro,v,lo,lo+dim);
    float a=max(.02,ray.x),b=min(depth,ray.y);
    if(b<=a)return jet;
    float u=fract((TIME+4.)*32.);
    float trans=1.,front=1.,moment=0.;
    vec3 sum=vec3(0.);
    float limit=QUALITY>2.5?229.:QUALITY>1.5?146.:QUALITY>.5?74.:51.;
    int steps=int(ceil(min(limit,max(14.,(b-a)*(QUALITY>2.5?12.:8.)))));
    float dt=(b-a)/float(steps);
    float fade=ss(-1.51,-2.26,TIME);
    const vec3 unit=vec3(28.,26.25,28.);
    for(int i=0;i<229;i++){
        if(i>=steps||trans<.005)break;
        float t=a+dt*(float(i)+jitter);
        vec3 p=ro+v*t;
        vec3 q=(p-lo)/unit;
        vec3 flow=vec3(.0,.6666667,.0)+.5*q;
        flow=clamp(flow,vec3(.00391,.67084,.00391),vec3(.49609,.9958,.49609));
        vec3 va=textureLod(startA,flow,0.).rgb;
        vec3 vb=textureLod(startB,flow,0.).rgb;
        vec3 speed=(mix(va,vb,u)-.5)*48.;
        vec3 shift=speed*(1./32.);
        // Two staggered eddy phases sampled in the moving gas. The larger
        // vortices and the displaced air are already in the pressure solve.
        float k=fract(TIME*5.17)-.5;
        float m=fract(TIME*5.17+.5)-.5;
        vec3 h=p-speed*(k/5.17),l=p-speed*(m/5.17);
        float weight=ss(.038,.456,abs(k));
        vec3 eddy=mix(textureLod(eddyMap,h*.077,0.),textureLod(eddyMap,l*.077,0.),weight).xyz-.5;
        vec3 curl=mix(n4(h*.184+eddy*.196),n4(l*.184+eddy*.196),weight).yzx-.5;
        vec3 warp=eddy*.968+curl*.519;
        vec3 uvA=q+(warp-shift*u)/unit;
        uvA.y=min(uvA.y,79.49/120.);
        vec4 sa=textureLod(startA,uvA,0.);
        vec3 uvB=q+(warp+shift*(1.-u))/unit;
        uvB.y=min(uvB.y,79.49/120.);
        vec4 sb=textureLod(startB,uvB,0.);
        vec4 field=mix(sa,sb,u);
        if(field.r<.029)continue;
        vec3 sub=curl*.134+eddy*.197;
        vec3 small=mix(n4(h*.348+sub),n4(l*.348+sub),weight).rgb-.5;
        vec3 sparks=mix(n4(h*.746+sub+small*.151),n4(l*.746+sub+small*.151),weight).xyz-.5;
        float fold=dot(eddy,vec3(.527,.416,.331))+dot(curl,vec3(.76,.72,.493))
            +dot(small,vec3(.51,.482,.611))+dot(sparks,vec3(.417,.231,.129));
        float mass=2.45*square(field.r)*fade*ss(13.82,11.61,max(max(abs(p.x),abs(p.z)),p.y))*ss(-3.05,-1.47,p.y);
        float cloud=mass*max(.077,1.+1.326*fold);
        float gas=sat(cloud*1.78);
        float temp=316.+max(.0,1.46*field.g+.438*fold)*1648.;
        float soot=field.b;
        float glow=field.a;
        float hot=ss(710.,1590.,temp);
        float opacity=1.-exp(-dt*cloud*(1.063+.774*soot+.211*hot));
        vec3 haze=vec3(.022,.025,.028)*(.421+1.43*sat(p.y*.23+.523*fold));
        haze+=vec3(1.042,.231,.031)*glow*(.317+gas*.57+.531*fold);
        vec3 emission=blackBody(min(temp,2376.))*(.133+.069*gas);
        vec3 lit=haze+emission*(.512+.488*soot);
        float before=sat(.5+(tJet-t)/dt);
        float fraction=opacity*trans;
        sum+=lit*fraction*(1.-jet.a*(1.-before));
        moment+=fraction*t;
        front*=1.-before*opacity;
        trans*=1.-opacity;
    }
    if(trans<.99999){
        float mass=jet.a*front;
        tJet=(moment+mass*tJet)/(1.-trans+mass);
        heat=max(heat,.26*(1.-trans));
    }
    return vec4(sum+front*jet.rgb,1.-(1.-jet.a)*trans);
}

void main(){
    vec3 rd=ray(uv);
    float z=texture(depthTex,uv).r;
    float depth=sceneRange(z)/max(.00001,dot(rd,FORWARD));
    float noise=rayPhase(gl_FragCoord.xy);
    float tJet,heat,front;
    vec4 plume=exhaust(rd,depth,noise,tJet,heat);
    plume=lightoff(rd,depth,fract(noise+.377),tJet,heat,plume);
    vec4 soot=smoke(rd,depth,tJet,plume.a,front,fract(noise+.618));
    outColor=vec4(soot.rgb+plume.rgb*front,(1.-plume.a)*(1.-soot.a));
    optical=vec2(heat,-log2(max(z,5.9604645e-8))/24.);
}
