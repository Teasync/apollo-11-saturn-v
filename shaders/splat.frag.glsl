in vec2 local;
flat in vec3 localLight;
flat in vec4 lineOrigin;
flat in vec4 info;
flat in vec4 sizeAndDist;
out vec4 outColor;
uniform sampler2D depthTex;
uniform sampler3D ventA,ventB;
uniform sampler2DShadow shadowMap,wideShadow;
uniform sampler2D wakeCurve;
// Clip a chord against the shared, angle-bisecting end planes. The same
// world plane limits the preceding and following integrals at a corner.
void clipWake(inout vec2 interval,vec3 rd,vec3 p,vec3 n){
    float s=dot(p,n),d=dot(rd,n);
    if(d>.0000001)interval.x=max(interval.x,s/d);
    else if(d<-.0000001)interval.y=min(interval.y,s/d);
    else if(s>.0)interval.y=-1.;
}
// Measure the column along both the eye and sun rays through the
// same break-up field. The slower motions survive once individual
// parcels have nearly come to rest relative to the surrounding air.
float smokeDye(vec2 xy,float phase,float rise,bool coarse){
    float radius2=dot(xy,xy);
    if(radius2>5.55)return .0;
    vec3 co=vec3(xy*.068,phase);
    vec3 broad=n4(co*.574+vec3(.023,-.042,.025)*rise).rgb-.5;
    vec3 roll=n4(co*1.41+.161*broad+vec3(-.049,.072,.081)*rise).rgb-.5;
    vec3 curl=n4(co*3.64+.13*roll+.171*broad).rgb-.5;
    vec3 micro=vec3(0.);
    if(!coarse)micro=n4(co*10.51+.144*curl+.263*roll).rgb-.5;
    vec2 warp=xy+1.615*broad.xy+.974*roll.xy+.412*curl.xy+.198*micro.xy;
    float r2=dot(warp,warp);
    float shear=dot(roll,vec3(.624,.37,.739))+dot(curl,vec3(.51,.464,.29))
               +.581*micro.x+.862*broad.z;
    float local=sat(1.17-r2*.42+shear*1.11);
    float distribution=exp(-1.594*r2+clamp(3.25*shear,-2.87,1.57))*local;
    return distribution*ss(5.55,3.04,radius2);
}
vec4 wake(float depth,vec3 rd){
    int i=int(info.x)-1;
    vec4 a=texelFetch(wakeCurve,ivec2(i,0),0),b=texelFetch(wakeCurve,ivec2(i+1,0),0);
    vec4 n0=texelFetch(wakeCurve,ivec2(i,1),0),n1=texelFetch(wakeCurve,ivec2(i+1,1),0);
    vec4 v0=texelFetch(wakeCurve,ivec2(i,2),0),v1=texelFetch(wakeCurve,ivec2(i+1,2),0);
    vec3 axis=localLight;
    float len=info.w;
    vec3 mid=mix(a.xyz,b.xyz,.5);
    float z=dot(mid,rd);
    float bound2=square(lineOrigin.w)+.25*len*len;
    vec3 nearest=rd*z-mid;
    float d2=bound2-dot(nearest,nearest);
    if(d2<=.0)discard;
    vec2 clip=vec2(max(.012,z-sqrt(d2)),min(depth/max(dot(rd,FORWARD),.001),z+sqrt(d2)));
    clipWake(clip,rd,a.xyz,n0.xyz);
    clipWake(clip,rd,b.xyz,-n1.xyz);
    if(clip.y<=clip.x)discard;
    float stepCount=(clip.y-clip.x)/max(1.,min(a.w,b.w));
#ifdef DISTANT_WAKE
    // Adjacent sections share an end plane. Keep the entire chord and
    // account for its optical length even if it is a fraction of a pixel.
    int steps=int(clamp(ceil(stepCount*(QUALITY>1.5?4.9:3.45)),2.,32.));
#else
    int steps=int(clamp(ceil(stepCount*(QUALITY>2.5?10.1:QUALITY>1.5?7.2:4.6)),3.,QUALITY>2.5?84.:49.));
#endif
    float ds=(clip.y-clip.x)/float(steps);
    float s=clip.x+ds*rayPhase(gl_FragCoord.xy);
    float trans=1.;
    vec3 result=vec3(0.);
    float mu=dot(rd,SUN);
    float forward=.78+1.91*phase(mu,.688)+.095*mu*mu;
    float tilt=1./max(.305,length(cross(axis,SUN)));
    float lastSun=-1.e9,shadowSum=.0;
    for(int k=0;k<84;k++){
        if(k>=steps||trans<.006)break;
        vec3 q=rd*s-a.xyz;
        s+=ds;
        float u0=dot(q,n0.xyz),u1=dot(axis*len-q,n1.xyz);
        float f=sat(u0/max(.01,u0+u1));
        vec4 props=mix(v0,v1,f);
        float r=mix(a.w,b.w,f);
        vec3 offset=(q-f*axis*len)/r;
        vec3 tangent=normalize(mix(n0.xyz,n1.xyz,f));
        vec3 side=normalize(cross(tangent,vec3(0.,0.,1.)));
        vec3 up=cross(side,tangent);
        vec2 xy=vec2(dot(offset,side),dot(offset,up));
        if(dot(xy,xy)>5.57)continue;
        // Axial phase rides with the emission. A slower cross-stream
        // circulation breaks up the surviving rolls as the plume ages.
        float rise=log(1.+props.w);
        float distribution=smokeDye(xy,props.x,rise,false);
        float density=mix(n0.w,n1.w,f);
        float alpha=1.-exp(-ds*density*distribution);
        if(alpha<.00013)continue;
        // Estimate transmittance with exponentially expanding steps
        // along the sun ray. Use the integrated Gaussian solution for
        // small projected widths or economical quality levels.
        vec2 sun=vec2(dot(SUN,side),dot(SUN,up));
        vec2 direction=sun*tilt;
        float h=dot(xy,direction);
        float chord=exp(-1.59*max(.0,dot(xy,xy)-h*h))*1.411/(1.+exp(2.781*h));
        float optical=chord*tilt;
        float pixels=r*PIXELS/max(1.,s);
        if(QUALITY>.5&&pixels>3.){
            // Self-shadowing varies more slowly than density. Reuse the
            // incoming column only over a short distance on this ray.
            // Every slice and frame starts with a fresh light integral.
#ifdef DISTANT_WAKE
            if(s-lastSun>r*.72)
#endif
            {
                lastSun=s;
                shadowSum=.0;
                float previous=.0;
                float dphase=dot(tangent,SUN)*r*(v1.x-v0.x)/len;
                int n=QUALITY>2.5?12:QUALITY>1.5?8:4;
                float reach=min(3.32,max(.84,2.014-h)*tilt);
                for(int j=1;j<=12;j++){
                    if(j>n)break;
                    float dist=reach*square(float(j)/float(n));
                    float offset=mix(previous,dist,.529);
                    shadowSum+=smokeDye(xy+sun*offset,props.x+dphase*offset,rise,true)*(dist-previous);
                    previous=dist;
                }
            }
            optical=mix(optical,shadowSum,.92*ss(3.,9.,pixels));
        }
        float shadow=exp(-density*r*optical*1.252);
        float inner=1.-exp(-density*r*distribution*.977);
        vec3 skylight=mix(vec3(.096,.136,.194),vec3(.24,.31,.41),props.y);
        vec3 sunlit=mix(vec3(.877,.857,.799),vec3(1.339,1.261,1.16),props.y);
        vec3 light=skylight+sunlit*(.11+.89*shadow)*forward*(.94-.183*inner);
        light+=vec3(2.178,.807,.249)*props.z*(.53+.88*sat(distribution));
        result+=light*alpha*trans;
        trans*=1.-alpha;
    }
    float alpha=1.-trans;
    if(alpha<.00001)discard;
    return vec4(alpha*atmosphericFog(result/alpha,z,rd,dot(rd,ZENITH)),alpha);
}
#ifdef DISTANT_WAKE
uniform vec2 wakeSize;
void main(){
    vec2 st=gl_FragCoord.xy/wakeSize;
    outColor=wake(sceneRange(textureLod(depthTex,st,0.).r),ray(st));
}
#else
float vaporDensity(vec3 q){
    return mix(textureLod(ventA,q,0.).x,textureLod(ventB,q,0.).x,info.x-1.);
}
vec4 venting(float depth){
    vec3 rd=ray(gl_FragCoord.xy/RES);
    vec3 dims=vec3(textureSize(ventA,0));
    dims*=info.w/dims.y;
    vec3 base=lineOrigin.xyz-vec3(.5,0.,.5)*dims;
    vec3 a=base/rd,b=(base+dims)/rd;
    float nearEnd=max(.01,max3(min(a,b)));
    float farEnd=min(depth/max(dot(rd,FORWARD),.001),min3(max(a,b)));
    if(farEnd<=nearEnd)discard;
    int steps=int(clamp(ceil((farEnd-nearEnd)*(QUALITY>2.5?2.96:1.93)),8.,QUALITY>2.5?166.:QUALITY>1.5?109.:QUALITY>.5?75.:54.));
    float ds=(farEnd-nearEnd)/float(steps);
    float distance=nearEnd+ds*rayPhase(gl_FragCoord.xy);
    float top=1.;
    vec3 flux=vec3(0.);
    float mu=dot(rd,SUN);
    float angular=.79+.216*mu*mu+1.34*phase(mu,.727);
    for(int i=0;i<166;i++){
        if(i>=steps||top<.005)break;
        vec3 p=rd*distance;
        distance+=ds;
        vec3 q=(p-base)/dims;
        float amount=vaporDensity(q);
        if(amount<.00046)continue;
        vec3 localPoint=p-PAD;
        float high=localPoint.y*.0057+.129;
        // Advection in the coarse grid is physical. Only the small
        // unresolved filaments use a wind-following coordinate frame.
        vec3 wind=vec3(2.54*high,-.793,-1.-4.44*high);
        vec3 co=(localPoint-wind*TIME)*.0365;
        vec3 roll=n4(co).xyz-.5;
        vec3 small=n4(co*2.893+roll*.137).xyz-.5;
        vec3 fine=n4(co*7.52+small*.186+roll*.253).xyz-.5;
        float variation=dot(roll,vec3(.643,.27,.52))+dot(small,vec3(.442,.31,.28))+.368*fine.x;
        q+=(roll*.571+small*.282+fine*.102)/dims;
        float d=.174*amount+.826*vaporDensity(q);
        float scatter=d*max(.06,.874+1.31*variation);
        if(scatter<.0013)continue;
        vec3 rayToSun=SUN/dims;
        float mist=vaporDensity(q+rayToSun*.427)*.714+vaporDensity(q+rayToSun*1.372)*1.27+
                  vaporDensity(q+rayToSun*3.128)*2.013+vaporDensity(q+rayToSun*5.661)*3.21;
        float direct=1.;
        vec3 uv=lightProject(p);
        if(max3(abs(uv))<.999){
            uv=uv*.5+.5;uv.z-=.000762;
            direct=texture(shadowMap,uv);
        }else if(frame[27].w>.5){
            uv=padProject(p)*.5+.5;uv.z-=.00056;
            direct=texture(wideShadow,uv);
        }
        float sun=angular*exp(-mist*1.74)*(.073+.927*direct);
        vec3 radiance=vec3(.316,.413,.574)*(.894+.193*variation)+vec3(1.47,1.34,1.18)*sun;
        float glow=F1*(793./(dot(ENGINE-p,ENGINE-p)+68.));
        radiance+=vec3(1.,.372,.083)*glow;
        float absorbed=1.-exp(-ds*scatter*2.472);
        flux+=radiance*top*absorbed;
        top*=1.-absorbed;
    }
    float transmittance=exp(-nearEnd*.000022);
    return vec4(flux,1.-top)*transmittance;
}
// Compute the radiance along the part of a small exhaust or
// condensation sheet that a particular camera ray passes through.
vec4 condensation(vec3 p,vec3 d,vec2 interval,vec3 sun,float mu){
    int count=QUALITY>2.5?196:QUALITY>1.5?106:QUALITY>.5?53:36;
    float stepSize=(interval.y-interval.x)/float(count);
    float t=interval.x+stepSize*rayPhase(gl_FragCoord.xy);
    float trans=1.;
    vec3 integral=vec3(0.);
    float sunlight=.531+.156*mu*mu+phase(mu,.747)*2.6+phase(mu,-.406)*1.092;
    mat3 toWorld=mat3(frame[9].xyz,frame[10].xyz,AXIS);
    for(int i=0;i<196;i++){
        if(i>=count||trans<.004)break;
        vec3 q=p+d*t;
        t+=stepSize;
        if(q.z<6.||q.z>98.)continue;
        q.z=120.-q.z;
        float mass=moistAir(q,true);
        if(mass<.00000045)continue;
        // Droplet extinction and a second, broad illumination lobe
        // accounting for the indirect skylight scattered in the mist.
        const float extinction=1074.;
        float a=1.-exp(-stepSize*mass*extinction);
        float optical=extinction*dropletShadow(q,sun);
        vec3 uv=lightProject(ENGINE+toWorld*q);
        float direct=1.;
        if(max3(abs(uv))<.999){
            uv=uv*.5+.5;uv.z-=.000631;
            direct=texture(shadowMap,uv);
        }
        // The direct phase peaks at a grazing backlight. Wide-angle
        // multiple scattering decays more slowly and takes the bluer
        // colour of the diffuse hemisphere in the vehicle shadow.
        float beam=exp(-optical*.91)*direct;
        float fill=exp(-optical*.194)*(.337+.663*direct);
        vec3 lighting=vec3(.184,.258,.369)*(.761+.239*fill)
            +vec3(1.,.981,.953)*(1.536*beam*sunlight+.345*fill);
        integral+=lighting*(a*trans);
        trans*=1.-a;
    }
    float depth=exp(-.000024*length(lineOrigin.xyz)*exp(-.000125*HEIGHT));
    return vec4(integral,1.-trans)*depth;
}
vec4 smallVolume(float z){
    vec3 rd=ray(gl_FragCoord.xy/RES);
    vec3 axis=localLight;
    vec3 a=normalize(cross(axis,abs(axis.x)<.76?vec3(1,0,0):vec3(0,0,1)));
    mat3 worldToJet=transpose(mat3(a,cross(axis,a),axis));
    if(info.z>5.5&&info.z<=6.5)worldToJet=transpose(mat3(frame[9].xyz,frame[10].xyz,-AXIS));
    vec3 p=worldToJet*(-lineOrigin.xyz),d=worldToJet*rd;
    float r=lineOrigin.w,len=info.w,k=info.y;
    vec2 hit=jetClip(p,d,r,len,k,0.);
    hit.y=min(hit.y,z/max(.0001,dot(rd,FORWARD)));
    if(hit.x>=hit.y)discard;
    bool reentry=info.z>6.5;
    bool cloud=info.z>5.5&&!reentry;
    if(cloud)return condensation(p,d,hit,(worldToJet*SUN)*vec3(1.,1.,-1.),dot(rd,SUN));
    bool rcs=info.z>4.5;
    int steps=reentry?(QUALITY>2.5?44:QUALITY>.5?24:15):(QUALITY>2.5?26:QUALITY>.5?13:8);
    float stride=(hit.y-hit.x)/float(steps);
    float x=hit.x+stride*rayPhase(gl_FragCoord.xy);
    float time=mod(TIME,51.);
    float total=0.,hot=0.;
    for(int i=0;i<44;i++){
        if(i>=steps)break;
        vec3 q=p+d*x;
        float u=sat(q.z/len);
        float size=max(.001,r+q.z*k);
        float edge=length(q.xy)/size;
        if(reentry){
            vec3 flow=n4(vec3(q.xy*.013,(q.z-time*130.)*.006)).xyz-.5;
            vec3 small=n4(q*.044+flow*.16-vec3(0.,0.,time*1.31)).rgb-.5;
            float wave=ss(.0,.118,u);
            float r0=.698+.142*flow.x+.119*small.y;
            float f=edge+.387*flow.y*wave+.163*small.x;
            float front=ss(.0,.019+.063*square(edge),u);
            float sheet=ss(.277,.039,abs(f-r0))*front;
            float core=ss(.82,.452,f)*wave;
            float fit=ss(.984,.0,u+.229*flow.z);
            float density=(.56*sheet+.416*core)*fit*fit*max(.0,1.+.881*flow.r+.682*small.x);
            total+=density;
            hot+=ss(.44,.0,u)*density*sheet;
        }else{
            vec3 flow=n4(vec3(q.xy*.213,(q.z-17.6*time)*.154)/max(.56,r*7.)).xyz-.5;
            float e=max(0.,edge+.271*flow.x+.137*flow.z);
            float fuel=exp(-3.74*e*e)*ss(1.,.729,edge)*(1.+.55*flow.y);
            float thin=square(r/(r+q.z*k*.72))*ss(1.,.21,u);
            total+=thin*fuel;
            hot+=thin*fuel*ss(.387,.022,u);
        }
        x+=stride;
    }
    total*=info.x*stride;
    hot*=info.x*stride;
    float norm=1./max(.01,r);
    if(reentry){
        float opacity=1.-exp(-total*norm*.41);
        vec3 radiance=vec3(1.28,.194,.021)*square(info.x)*total*norm
             +vec3(2.72,1.34,.879)*hot*norm*info.x;
        return vec4(radiance+vec3(.224,.206,.213)*opacity,opacity);
    }
    vec3 emitted=rcs?(vec3(.061,.104,.156)*total+vec3(.192,.196,.249)*hot)*norm
                     :(vec3(3.31,1.64,.568)*total+vec3(8.71,5.339,1.714)*hot)*norm;
    float opacity=1.-exp(-total*norm*(rcs?.052:.863));
    return vec4(emitted,opacity);
}
// Transported scatter and the surviving hot fraction of the solid
// motor clouds. The 3D texture occupies the sonic sampler on this pass.
vec2 stageDye(vec3 p){
    vec3 uvw=p/vec3(2.*lineOrigin.w,2.*lineOrigin.w,info.w)+vec3(.5,.5,0.);
    vec2 f=textureLod(sonicMap,uvw,0.).xy;
    return f*f*vec2(.49896,.25);
}
vec4 stagingCloud(float z){
    vec3 rd=ray(gl_FragCoord.xy/RES);
    vec3 across=normalize(cross(localLight,SUN));
    mat3 localFromWorld=transpose(mat3(across,cross(localLight,across),localLight));
    vec3 p=localFromWorld*(-lineOrigin.xyz),d=localFromWorld*rd;
    vec2 hit=jetClip(p,d,lineOrigin.w,info.w,.0,.0);
    hit.y=min(hit.y,z/max(.0001,dot(rd,FORWARD)));
    if(hit.x>=hit.y)discard;
    vec3 sun=localFromWorld*SUN;
    float span=hit.y-hit.x;
    int n=min(QUALITY>2.5?134:QUALITY>1.5?92:44,int(span*.873)+1);
    float dt=span/float(n),t=hit.x+dt*rayPhase(gl_FragCoord.xy);
    float trans=1.,age=TIME-162.1;
    vec3 sum=vec3(.0);
    float beam=.75*phase(dot(rd,SUN),.514)+.25*phase(dot(rd,SUN),-.218);
    float light=ss(.195,.326,age)*ss(.925,.68,age);
    for(int i=0;i<134;i++){
        if(i>=n||trans<.009)break;
        vec3 q=p+d*t;
        t+=dt;
        float r=length(q.xy);
        if(r>lineOrigin.w||r<3.66)continue;
        vec2 a=stageDye(q);
        if(a.x<.000015)continue;
        float taper=ss(lineOrigin.w,.688*lineOrigin.w,r)*ss(info.w,.79*info.w,q.z)
            *ss(.0,18.,q.z)*ss(4.6,6.5,r);
        vec3 u=q*.0125+vec3(.0,.0,-age*2.34);
        vec3 swirl=n4(u+.097*n4(u*.41).xyz).rgb-.5;
        vec3 wisp=n4(u*2.647+swirl*.327).xyz-.5;
        vec3 eddy=n4(u*.321+swirl*.348).xyz-.5;
        float wave=ss(8.,42.,r);
        vec3 pos=q+(swirl*5.68+wisp*2.29+eddy*12.21)*(.37+wave);
        vec2 b=mix(a,stageDye(pos),.912);
        float modulation=clamp(1.+dot(swirl,vec3(.85,1.3,.57))+dot(wisp,vec3(.63,.24,.461))+1.08*eddy.r,.25,2.);
        float extinction=b.x*taper*modulation*modulation;
        float heat=sat(b.y/max(.0001,b.x));
        float column=stageDye(pos+sun*2.9).x*5.8+stageDye(pos+sun*11.).x*12.3
             +stageDye(pos+sun*25.).x*20.6+stageDye(pos+sun*51.).x*32.;
        float direct=exp(-column);
        vec3 proj=lightProject(rd*(t-dt));
        if(max3(abs(proj))<.986&&frame[27].w>.5){
            proj=proj*.5+.5;proj.z-=.00056;
            direct*=.23+.77*texture(shadowMap,proj);
        }
        vec3 daylight=vec3(.092,.138,.207)+sunColor()*beam*SUNVIS*(.21+1.29*direct);
        vec3 thermal=mix(vec3(.728,.231,.037),vec3(1.,.723,.417),ss(.064,.579,heat));
        vec3 radiance=daylight+thermal*heat*(.74+4.68*heat+1.143*light);
        float retain=exp(-extinction*dt);
        sum+=radiance*(trans*(1.-retain));
        trans*=retain;
    }
    return vec4(sum,1.-trans);
}
void main(){
    if(info.z>9.5){
        outColor=stagingCloud(sceneRange(texelFetch(depthTex,ivec2(gl_FragCoord.xy),0).r));
        return;
    }
    if(info.z>8.5){
        outColor=wake(sceneRange(texelFetch(depthTex,ivec2(gl_FragCoord.xy),0).r),ray(gl_FragCoord.xy/RES));
        return;
    }
    if(info.z>7.5){
        outColor=venting(sceneRange(texelFetch(depthTex,ivec2(gl_FragCoord.xy),0).r));
        return;
    }
    if(info.z>=3.5){
        outColor=smallVolume(sceneRange(texelFetch(depthTex,ivec2(gl_FragCoord.xy),0).r));
        return;
    }
    float r2=dot(local,local);
    if(r2>1.)discard;
    float d=sceneRange(texelFetch(depthTex,ivec2(gl_FragCoord.xy),0).r);
    float radius=sizeAndDist.x;
    float soft=ss(-.73,.78,(d-sizeAndDist.y)/radius);
    if(soft<=.001)discard;
    if(info.z<-.5){
        // Sheet breakup follows the velocity of the individual parcels.
        // Wet filaments scatter sunlight across the atomising fan.
        vec3 p=lineOrigin.xyz;
        vec3 st=lightProject(p);
        float sun=1.;
        if(max3(abs(st))<.999){
            st=st*.5+.5;st.z-=.000373;
            sun=texture(shadowMap,st);
        }else if(frame[27].w>.5){
            st=padProject(p)*.5+.5;st.z-=.00039;
            sun=texture(wideShadow,st);
        }
        vec3 view=normalize(p);
        float g=phase(dot(view,SUN),.761);
        vec3 q=vec3(local*vec2(.089,.024),info.y);
        vec3 drop=n4(q).rgb-.5;
        float filaments=ss(.116,.29,drop.x+.715*drop.z);
        vec3 streak=n4(q*2.67+.054*drop).xyz-.5;
        float mist=ss(-.241,.379,drop.y+streak.x*.618);
        float breakup=.114+.91*mist+1.13*filaments;
        float sparkle=1.761*square(filaments)*square(info.y);
        vec3 light=vec3(.179,.228,.314)+sun*vec3(1.08,1.03,.94)*(.591+.776*g+sparkle);
        light+=F1*vec3(1.,.397,.076)*281./(96.+square(sizeAndDist.z));
        float alpha=info.x*soft*ss(.987,.0,r2)*breakup;
        outColor=vec4(light*alpha,alpha);return;
    }
    float z=sqrt(max(.0,1.-r2));
    vec3 n=vec3(local,z);
    float a=info.y;
    vec4 v=n4(n*.136+vec3(.135*a,-.07*a,.081*a));
    float puff=ss(.0,.477,.905-r2+dot(v.xyz-.5,vec3(.957,.553,.25)));
    float brightness=dot(n,localLight);
    float sun=.3+.7*ss(-.5,.86,brightness+.42*(v.r-.43));
    float variation=.79+.3*v.x+.1*v.y;
    float opacity=info.x*puff*soft*variation*ss(1.,.66,r2);
    vec3 color=mix(vec3(.363,.48,.64),vec3(1.69,1.76,1.84),sun)*(.19+.81*SUNVIS);
    if(info.z>.5){
        color*=vec3(.862,.806,.758);
        if(info.z>1.5){
            opacity=soft*info.x*ss(1.,.534,r2);
            color=vec3(.921,1.19,1.48)*(.75+.64*sin(a));
            if(info.z>2.5)color=vec3(9.1,3.31,.565)*puff;
        }
    }else color*=vec3(.964,.987,1.);
    color+=F1*vec3(1.,.36,.063)*(1850./(68.+square(sizeAndDist.z)))
          +(J2+J2S)*vec3(.33,.527,1.)*(76./(8.+square(sizeAndDist.z)));
    opacity*=exp(-sizeAndDist.y*.000024*exp(-HEIGHT/8500.));
    outColor=vec4(color*opacity,opacity);
}
#endif
