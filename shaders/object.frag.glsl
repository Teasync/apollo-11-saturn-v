in vec3 eyePosition,normalWS,localPosition;
in vec4 albedo;
in vec2 st;
flat in int style;
out vec4 outColor;
uniform sampler2DShadow shadowMap,wideShadow;
uniform sampler3D smokeField,smokeNext;
uniform sampler2D foilMap,surfaceMap,stencils,scrubMap,earthMap;
#include "weather.glsl"
uniform sampler3D indirect;
uniform mat4 model;
uniform int objectId;

vec3 tile(vec2 uv,vec2 origin){
    vec2 f=abs(fract(uv*.5)*2.-1.);
    return textureGrad(surfaceMap,(origin+f*.971+.0145)*.5,dFdx(uv)*.467,dFdy(uv)*.467).rgb;
}
// The preintegrated normal length is the first moment of the folded
// surface. As a crease falls below one pixel its variance widens the
// reflection lobe instead of flashing on and off.
vec4 foldMoment(vec2 p,vec2 dx,vec2 dy){
    vec4 v=textureGrad(foilMap,p,dx,dy);
    return vec4((v.xy-.5)/.62,v.zw);
}
vec3 foilSlope(vec3 q,vec3 dx,vec3 dy,vec3 n,out float occlusion,out float variance){
    vec3 wt=abs(n);
    wt=wt*wt*wt;wt*=wt;
    wt/=max(.001,dot(wt,vec3(1.)));
    vec4 x=foldMoment(q.yz+vec2(.73,.41),dx.yz,dy.yz);
    vec4 y=foldMoment(q.zx,dx.zx,dy.zx);
    vec4 z=foldMoment(q.xy+vec2(.33,.16),dx.xy,dy.xy);
    vec3 slopes=wt.x*vec3(0.,x.xy)+wt.y*vec3(y.y,0.,y.x)+wt.z*vec3(z.xy,0.);
    occlusion=dot(wt,vec3(x.w,y.w,z.w));
    variance=max(.0,1.-dot(wt,vec3(length(x.xyz),length(y.xyz),length(z.xyz))));
    return slopes-n*dot(n,slopes);
}
float farVisibility(vec3 normal,float nl){
    if(frame[27].w<.5)return 1.;
    float texel=962./float(textureSize(wideShadow,0).x);
    vec3 q=padProject(eyePosition+normal*.586*texel);
    if(max3(abs(q))>.999)return 1.;
    q=q*.5+.5;
    q.z-=texel*.000801*(1.32-.71*nl);
    vec2 delta=vec2(.46,-.46)/vec2(textureSize(wideShadow,0));
    float x=texture(wideShadow,q+vec3(delta,0.))+texture(wideShadow,q-vec3(delta,0.))
        +texture(wideShadow,q+vec3(delta.xx,0.))+texture(wideShadow,q-vec3(delta.xx,0.));
    return .25*x;
}
float visibility(vec3 n,float nl){
    vec2 inv=1./vec2(textureSize(shadowMap,0));
    vec3 coord=lightProject(eyePosition+n*SH_R*inv.x*1.07);
    if(max3(abs(coord))>=.999)return farVisibility(n,nl);
    coord=(coord+1.)*.5;
    coord.z-=inv.x*(.188+.668*SH_R/SH_D)*(1.46-.68*nl);
    float f=0.;
    float a=fract(hash12(floor(gl_FragCoord.xy))+SAMPLE_PHASE)*(2.*pi);
    vec2 r=vec2(cos(a),sin(a));
    int taps=QUALITY>2.5?17:9;
    for(int j=0;j<17;++j){
        if(j>=taps)break;
        vec2 uv=coord.xy+inv*r*sqrt(float(j)*.388);
        f+=texture(shadowMap,vec3(uv,coord.z));
        r=mat2(-.737,.676,-.676,-.737)*r;
    }
    float blend=ss(.825,.998,max3(abs(coord*2.-1.)));
    f/=float(taps);
    return blend<.001?f:mix(f,farVisibility(n,nl),blend);
}
vec3 gi(vec3 p,vec3 n){
    vec3 t=(p+vec3(42.,12.,54.))/vec3(84.,144.,84.);
    float weight=1.-ss(.72,1.,max3(abs(t*2.-1.)));
    if(weight<=0.)return vec3(0.);
    t=clamp(t,.039,.961);
    t.z*=.25;
    vec3 f=texture(indirect,t).rgb
        +texture(indirect,t+vec3(0,0,.25)).rgb*n.x
        +texture(indirect,t+vec3(0,0,.50)).rgb*n.y
        +texture(indirect,t+vec3(0,0,.75)).rgb*n.z;
    return max(f,vec3(0.))*weight;
}
vec3 shade(vec3 n,vec3 v,vec3 l,vec3 color,vec3 spec,float metal,float rough){
    vec3 h=normalize(l+v);
    float vl=max(dot(n,v),.001),nl=max(.0,dot(n,l)),nh=sat(dot(n,h)),lh=sat(dot(l,h));
    float alpha=rough*rough,a2=alpha*alpha;
    float d=a2/(pi*square(max(.000001,nh*nh*(a2-1.)+1.)));
    float vis=.5/max(.001,nl*sqrt(vl*vl*(1.-a2)+a2)+vl*sqrt(nl*nl*(1.-a2)+a2));
    vec3 fres=spec+(1.-spec)*pow5(1.-lh);
    // In a conductor/dielectric mixture only the dielectric fraction
    // contributes diffuse light. Using the conductor's coloured Fresnel
    // for this term can turn shaded aluminium-coated amber film green.
    vec3 pass=1.-fres;
    if(style==6||style==24||style==35||style>=40)
        pass=vec3(.963*(1.-pow5(1.-lh)));
    return nl*(pass*(1.-metal)*color/pi+d*vis*fres);
}
vec3 reflection(vec3 dir,float rough,float air,float earthRadius,vec3 p){
    float mu=dot(dir,ZENITH);
    float skyFactor=ss(-.11,.09,mu);
    float spot=sat(dot(dir,SUN));
    vec3 sky=mix(vec3(.74,.849,.963),vec3(.072,.248,.573),sqrt(max(0.,mu)));
    vec3 ground=vec3(.13,.141,.094)*(.8+.3*noise2(dir.xz*3.66));
    vec3 env=mix(ground,sky,skyFactor);
    vec3 space=vec3(.0011,.002,.005);
    float width=.005+rough*rough*.366;
    if(air<.921&&mu<width-earthRadius){
        // Intersect the reflected ray with the same planet rendered in
        // the sky pass. Mip footprint grows with surface roughness and range.
        float q=rEarth/(rEarth+max(0.,HEIGHT));
        float path=-mu-sqrt(max(0.,mu*mu-(1.-q*q)));
        vec3 up=normalize(ZENITH+dir*path);
        vec2 uv=planetUV(up);
        float lod=max(0.,log2(max(.01,rough*rough*1620.*path/q)));
        vec3 soil=textureLod(earthMap,uv,lod).rgb;
        float sea=ss(.109,.034,max(soil.r,soil.g));
        Column field=airColumn(up,3.5,max(.0,lod-2.508));
        vec3 cov=vec3(field.lower.yw,field.upper.y);
        vec3 depth=columnDepth(field);
        vec3 pass=1.-cov*depth/(depth+5.32*cov+.002);
        float water=1.-pass.x*pass.y*pass.z;
        vec3 planet=mix(soil*soil,vec3(.007,.033,.117),sea);
        planet=mix(planet,vec3(.744,.786,.851),water);
        float horizon=pow5(1.-sat(dot(-dir,up)));
        planet=mix(planet+vec3(.016,.059,.128),vec3(.231,.433,.812),.774*horizon);
        planet*=ss(-.14,.24,dot(up,SUN))*(.24+.93*sat(dot(up,SUN)));
        planet+=vec3(.037,.113,.296)*ss(-.118,.0,mu+earthRadius);
        space=mix(planet,space,ss(-width,width,mu+earthRadius));
    }
    env=mix(space,env,air);
    if(length(p)<130.&&rough<.55){
        // Parallax-correct approximate reflection of the red gantry.
        vec3 t=(vec3(0.,.0,-24.4)-p)/dir;
        vec3 b=p+dir*t.z;
        float tower=ss(11.,5.,abs(b.x))*step(0.,t.z)*step(0.,b.y)*step(b.y,114.);
        env=mix(env,vec3(.286,.071,.031),tower*(1.-rough)*.8);
    }
    return env+vec3(1.,.835,.637)*pow(spot,64.)*(.52*SUNVIS)*SOLAR_FILTER;
}
#ifdef TRACE
#include "mirror.glsl"
#endif
float periodic(float x,float width){
    float dx=max(fwidth(x),.000001);
    return (1.-ss(width-dx*.4,width+dx*.4,abs(fract(x+.5)-.5)))*ss(.83,.17,dx);
}
void main(){
    vec3 p=localPosition;
    vec3 relPad=eyePosition-PAD;
    bool returning=FALLING>.5&&objectId==int(FALLING+.5);
#ifdef CUTOUT
    if(returning&&WATER_TIME>-.63&&dot(eyePosition-SITE,cross(WATER_N,WATER_E))<.0)discard;
#endif
    vec3 n=normalize(normalWS);
    vec3 v=-normalize(eyePosition);
    float dist=length(eyePosition);
    float pixelM=dist/PIXELS;
    float detail=ss(.26,.022,pixelM);
    float metal=.0,rough=.69,occ=albedo.a;
    float emit=0.;
    vec3 c=albedo.rgb;
    vec2 grad0=dFdx(st),grad1=dFdy(st);
    vec3 gradX=dFdx(p),gradY=dFdy(p);
    vec3 variation=n4(p*.125).xyz-.5;
    vec3 micro=n4(p*.864).yzw-.5;
#ifdef CUTOUT
    if(style==22){
        vec4 tex=textureGrad(stencils,st,grad0,grad1);
        if(tex.a<.079)discard;
        vec3 paint=tex.rgb/tex.a;
        c=mix(c,paint,ss(.061,.964,tex.a));
        c*=.951+.103*variation.x;
        rough=.47;
    }else
#endif
    if(style==1||style==2||style==23){
        // Painted tank sections, lap seams, vertical stringers and frost.
        float a=atan(p.z,p.x);
        float circumference=length(p.xz);
        vec2 surface=vec2(a*circumference,p.y);
        vec3 scan=tile(surface/vec2(3.3,5.3),vec2(0.,0.));
        c*=mix(vec3(1.),scan*1.164,.57);
        float joint=periodic(p.y*.84,.005);
        float seam=periodic(a*24./tau,.003);
        c*=1.-.129*joint-.126*seam-.28*periodic(p.y*8.4,.09)*seam;
        rough=.52+.11*variation.y;
        n=normalize(n+variation*.014+micro*.026*detail);
        if(style==2||style==23){
            float arg=a*(circumference>3.8?224.:144.);
            float d=fwidth(arg)/tau,fade=ss(.7,.139,d);
            vec3 tangent=mat3(model)*normalize(vec3(-p.z,0.,p.x));
            n=normalize(n+tangent*(sin(arg)+.29*sin(arg*2.))*.501*fade);
            c*=.94+.055*cos(arg)*fade;
            if(style==23)metal=.61;
        }
        if(objectId==1||objectId==2||objectId==5){
            float frostMask=objectId==1?ss(24.,24.6,p.y)*ss(39.,38.6,p.y):
                         objectId==2?ss(51.,52.,p.y)*ss(64.5,64.,p.y):ss(73.,74.,p.y)*ss(82.,81.,p.y);
            float frost=frostMask*ss(123.,7.,TIME)*ss(.334,.69,.5+variation.x+.4*micro.y);
            c=mix(c,vec3(.951,.977,.992),frost*.47);
            rough+=frost*.252;
        }
    }else if(style==3||style==4||style==10||style==17||style==18||style==24){
        metal=style==10?.293:style==3?.715:.86;
        rough=style==4?.142:style==10?.481:style==17?.468:.304;
        c*=1.+variation.y*.123;
        rough+=.101*variation.x;
        n=normalize(n+micro*.037*detail+variation*.038);
        if(style==10&&objectId>14){
            vec3 vertical=n4((p*vec3(.77,.026,.77)+.438)).xyz;
            float drips=ss(.47,.81,vertical.g+.26*variation.z);
            float red=ss(.1,.43,c.r-c.g);
            float wash=fb(p*vec3(.056,.016,.052));
            c*=.941+.112*wash-.091*drips;
            c=mix(c,vec3(.352,.208,.137),red*.24*ss(.627,.789,wash+variation.z*.32));
            rough+=.194*drips;
            c*=.84+.16*ss(.44,7.76,p.y+14.);
            occ*=.972-.198*periodic(p.y*.784,.026);
        }
        if(style==4) {
            float a=atan(p.z,p.x);
            float x=periodic(a*76./tau,.066);
            n=normalize(n+variation*.041+micro*.071*detail);
            rough+=x*.073;
        }
        if(style==17){
            // The hot gas is visible through the throat. The outside of
            // the wall is illuminated by neighbouring jets and the sky.
            c*=1.-.246*periodic(st.y*19.,.114);
            rough=.447;metal=.746;
        }
        if(style==18){
            metal=.139;rough=.45;
            c*=1.-.28*periodic(p.y*13.,.095);
        }
        if(style==24){
            n=normalize(n+micro*.19+variation*.27);
            if(objectId==7){
                vec3 f=tile((p.xy+p.z*vec2(.82,.41))*.529,vec2(1.));
                float folds=dot(f,vec3(.47,.48,.05));
                rough+=.114*(.65-folds);
                c*=.685+.61*folds;
            }
        }
    }else if(style==5){
        rough=.75;metal=.137;
    }else if(style==6||style==42||style==36||style==47){
        vec3 local=normalize(transpose(mat3(model))*n);
        float skyA,skyB,varA,varB;
        vec3 broad=foilSlope(p*.421,gradX*.421,gradY*.421,local,skyA,varA);
        mat3 spin=mat3(.36,.8,.48,-.48,.6,-.64,-.8,.0,.6);
        vec3 fine=transpose(spin)*foilSlope(spin*p*1.923,spin*gradX*1.923,spin*gradY*1.923,spin*local,skyB,varB);
        vec3 folds=.787*broad+.446*fine+.131*variation+.139*micro;
        float spread=clamp(.735*varA+.269*varB,0.,.201);
        float shade=pow(max(.27,skyA*skyB),1.48);
        float wrinkle=ss(.51,.12,pixelM);
        if(style==36){
            metal=.079;rough=.552+variation.y*.128;
            folds*=.277;
            c*=.809+.366*micro.x+.274*variation.z+.169*shade;
        }else{
            if(style==6||style==47){
                vec3 tex=tile((p.xy+p.z*vec2(.91,.46))*.682,vec2(1.));
                float type=ss(.671,.37,c.g);
                vec3 tint=vec3(1.08,.892,.676)*mix(vec3(1.),vec3(.871,.774,.815),type);
                c*=mix(vec3(1.),tex*vec3(1.19,1.348,1.707),.226)*tint;
                metal=.872;
            }else{
                metal=.88;
                folds*=.896;
            }
            // LM-5's comparatively smooth outer skin has long, taut
            // facets. Preserve the broad directional reflections between
            // the sharp ridges. The folded silver at the joints is rougher.
            float w=.131+.072*(1.-shade);
            if(objectId==7){
                float taut=style==47?1.:0.;
                float blend=mix(.884,.392,taut);
                folds*=blend;
                spread*=blend*blend;
                w=mix(.153,.115,taut)+.092*(1.-shade);
                c=mix(c,min(vec3(.974),albedo.rgb*vec3(1.062,.978,.839))*(.90+.112*shade),taut*.81);
                metal=mix(.89,.951,taut);
            }
            rough=sqrt(w*w+.875*spread);
            c=min(c*(.577+.453*shade),vec3(.983));
        }
        n=normalize(n+mat3(model)*folds*wrinkle);
        occ*=.327+.756*shade;
    }else if(style==7||style==25){
        metal=.47;rough=.087;
        if(style==7&&objectId<=7){
            c*=.48;
            metal=.171;
        }
    }else if(style==37){
        // Oxidised metal-faced insulation, pinned in sectors. The
        // monochrome relief map is sampled in engine-local coordinates.
        vec2 uv=vec2(st.x*6.,p.y*.74)+vec2(.17,.26)*p.xz;
        float seam=periodic(st.x*12.,.018);
        float joints=periodic((p.y+.132)*2.14,.035);
        float relief=dot(tile(uv,vec2(1.)),vec3(.47,.48,.05));
        float ridges=(relief-.628)*detail;
        vec3 dent=n4(p*vec3(.219,.16,.219)+.056*variation).xyz-.5;
        float soot=ss(.58,-.031,p.y+.41*dent.z);
        float row=hash12(floor(vec2(st.x*12.,p.y*.591)));
        c*=clamp(.946+.18*(row-.45)+.194*variation.z+.83*ridges-.163*seam-.061*joints-.447*soot,.264,1.28);
        c*=mix(vec3(1.),vec3(1.,.849,.766),soot+.141*variation.y);
        n=normalize(n+mat3(model)*(dent*.396+micro*(.086+.28*detail)+vec3(.22,.577,-.31)*ridges));
        rough=clamp(.356+.156*soot+.144*dent.y-.184*ridges+.1*seam,.217,.672);
        metal=.839;
    }else if(style==48){
        // Closed cells in the two halves of the Q-ball cover. Filter
        // below pixel size, maintaining the broad reflection at distance.
        float visible=ss(.0038,.0005,pixelM);
        vec3 cells=n4(p*7.31).yzx-.5;
        float pits=visible*ss(-.05,-.32,cells.x);
        rough=.537+.111*micro.z+.08*pits;
        c*=.992+.091*micro.y-.108*pits+.082*variation.x;
        n=normalize(n+variation*.021+micro*.052+cells*(.163*visible));
    }else if(style==44){
        // Directional brushing on the exposed J-2 wall. The welded
        // channels resolve to a rough specular lobe at grazing angles.
        float run=st.x*180.;
        float edge=periodic(run,.117);
        float seam=periodic(st.x*12.,.015);
        float resolvable=ss(.7,.136,abs(fwidth(run)));
        float grain=fb(vec3(p.xz*1.41,st.y*.087))-.5;
        float stripe=fract(run)-.5;
        float thermal=ss(2.19,.412,st.y+.183*variation.z);
        float stain=ss(.48,.118,st.y-.328*grain);
        c*=mix(vec3(.837,.887,.917),vec3(.926,.849,.766),thermal);
        c*=1.+.34*grain+.125*variation.x-.354*edge-.176*seam-.184*stain;
        vec3 tangent=cross(n,mat3(model)[1]);
        n=normalize(n+tangent*(stripe*.746*resolvable+.044*grain)
                    +mat3(model)*(.073*variation+.104*micro));
        metal=.789;
        rough=.34+.083*thermal+.13*grain+.117*edge+.079*(1.-resolvable);
    }else if(style==45){
        float smear=fb(p*vec3(.107,.018,.107))-.5;
        float joint=periodic(st.x*32.,.016);
        metal=.244;rough=.532+.153*variation.z;
        c*=.931+.358*smear+.231*micro.b-.188*joint-.197*ss(.231,.026,occ);
        n=normalize(n+mat3(model)*(.053*variation+.049*micro));
    }else if(style==38||style==46){
        float axial=st.y;
        float tube=periodic(st.x*184.,.084);
        metal=.484;rough=.541+variation.y*.133;
        float drive=STAGE<1.5?outletPower(p.xz):FIRE;
        if(length(p.xz)<(STAGE<1.5?2.21:1.22)&&STAGE<2.5)drive=CENTRE;
        c*=(.576+.323*ss(.023,.863,axial))*(1.-tube*.26);
        if(objectId==int(STAGE+.5)&&objectId!=6){
            emit=drive*(.133+ss(.05,1.356,axial)*.56+square(ss(1.39,2.32,axial))*8.4);
            if(objectId==2||objectId==5){
                // Only the throat is white-hot. Grazing views reveal
                // blue-grey streaks in the reflected band near the lip.
                float heat=ss(.019,2.006,axial);
                emit=drive*(.012+.182*heat+square(heat)*.496+
                      square(ss(1.62,2.38,axial))*5.74);
            }
            emit*=.894+.269*variation.y+.152*micro.y-.267*tube;
            if(style==46){
                // Part of the sightline continues into the bright core.
                // The disk is parameterized in radial, not axial, units.
                float r=length(st)*(objectId==1?2.461:5.029);
                float scintillation=.93+.193*variation.x+.108*micro.z+
                    .073*sin(137.81*TIME+variation.x*7.61);
                emit=drive*scintillation*(objectId==1?19.6:13.77)*(1.-.44*ss(.26,.986,r));
            }
        }
    }else if(style==39){
        // Dark baffles and honeycomb heat shield below the thrust structure.
        float phi=atan(p.z,p.x);
        float joint=periodic(phi*24./tau,.012);
        float breaks=periodic(length(p.xz)*.841,.014);
        float soot=ss(3.5,2.12,p.y+.19*variation.r);
        c*=.961+.29*variation.z+.141*micro.x-.31*joint-.201*breaks-.22*soot;
        n=normalize(n+mat3(model)*(.117*variation+.093*micro));
        metal=.531;rough=.612+.208*variation.g;
    }else if(style==40||style==41){
        // Thin bolted aluminium shields, polished optical covers,
        // and silver insulation on the antenna struts. Resolve slopes
        // in object coordinates so the glints rotate with the hardware.
        float scale=ss(.017,.0021,pixelM);
        vec3 drape=n4(p*.056+.018*variation).xyz-.5;
        vec3 crease=n4(p*.618+.176*drape).zxy-.5;
        float ridge=ss(.125,.015,abs(crease.x+.41*drape.y));
        vec3 slope=.063*drape+.018*variation+.061*crease*ridge*scale+.027*micro*scale;
        if(style==40){
            metal=.246;rough=.36+.151*variation.x+.046*crease.y;
            c*=.961+.088*drape.y+.071*variation.z-.012*ridge*scale;
            slope*=1.193;
        }else{
            metal=c.r<.47?.704:.913;
            rough=.148+.071*drape.x+.041*(1.-scale);
            slope*=.433;
        }
        n=normalize(n+mat3(model)*slope);
    }else if(style==35){
        // Overlapped strips of silver thermal-control tape. The bonded
        // film only wrinkles slightly. Narrow laps tilt the normals on
        // both sides, fragmenting the reflection of a bright horizon.
        float phi=atan(p.z,p.x)/tau;
        float row=phi*232.;
        float label=hash12(vec2(floor(row),floor(p.y*.468)));
        float line=periodic(row,.038);
        float scale=ss(.034,.004,pixelM);
        float tilt=(fract(row)-.5)*scale;
        vec3 t=normalize(vec3(-p.z,0.,p.x));
        vec3 local=normalize(transpose(mat3(model))*n);
        vec3 along=cross(t,local);
        float ridge=ss(.327,.031,abs(fract(row+.5)-.5));
        vec3 wrinkle=n4(p*vec3(.284,.061,.284)).xyz-.5;
        vec3 wave=n4(p*.057+.031*wrinkle).yzx-.5;
        vec2 q=vec2(phi*6.,p.y*.247);
        vec4 f=foldMoment(q,dFdx(q),dFdy(q));
        float gap=ss(.0,.29,label);
        vec3 normalError=t*(tilt*.049+line*.064+(.011+.036*ridge)*f.x+(label-.5)*.017)
            +along*(f.y*.019+tilt*.022*wrinkle.x)+wrinkle*.055+wave*.031+micro*.027*scale;
        n=normalize(n+mat3(model)*normalError);
        rough=clamp(.066+.073*line+.062*variation.x+.063*label+.037*(1.-scale)+.04*(1.-gap),.050,.271);
        metal=.967+.011*gap-.0027*ridge+.015*wave.z+.008*wrinkle.x;
        c=min(c*(.944+(.099*label-.063*line)*scale+.048*wave.x),vec3(.984));
    }else if(style==43){
        // Deep multilayer windows, a faint blue-to-violet shift from
        // the coating at oblique incidence. The Earth and spacecraft
        // use the same reflection direction as on the surrounding lips.
        float facing=abs(dot(n,v));
        vec3 tint=mix(vec3(.453,.248,.207),vec3(.192,.322,.554),ss(.13,.856,facing));
        c=.121*c+.423*tint;
        rough=.079;metal=.597;
    }else if(style==9){
        emit=2.62;
    }else if(style==30){
        vec3 t=abs(n.x)>.613?vec3(0,0,1):vec3(1,0,0);
        float x=dot(p,t);
        float ribs=periodic(x*2.146,.086);
        float sheets=periodic(x*.278,.0063);
        float track=periodic(p.y*.344,.0081);
        float run=fb(p*vec3(.161,.005,.161));
        c*=.873+.179*run-.106*ribs-.166*sheets-.129*track;
        n=normalize(n+t*(.168*sin(x*13.48)*ss(.354,.08,pixelM)));
        c*=.68+.32*ss(-24.7,-19.36,p.y+.761*variation.x);
        rough=.602;metal=.142;
    }else if(style==31){
        c*=.795+.302*fb(p*.014)-.126*periodic(p.z*.563,.032);
        rough=.849;
    }else if(style==8||style==15){
        vec2 q=abs(n.y)>.704?p.xz:vec2(p.x+p.z,p.y);
        float pan=periodic(q.x*.444,.0134)+periodic(q.y*.584,.016);
        float strut=periodic(q.x*7.,.105)+periodic(q.y*4.,.081);
        c*=.91+.13*variation.x-.183*pan-.097*strut;
        rough=.524;metal=.357;
        n=normalize(n+.067*variation);
        occ*=.951-.085*strut;
    }else if(style==49){
        vec2 q=p.xz+.433;
        vec3 grain=tile(q*.218,vec2(1,0));
        vec3 wear=n4(vec3(p.x,p.z,p.y)*vec3(.00248,.00353,.04)).xyz;
        float mixLevel=.72*wear.x+.221*micro.y+.31*wear.z;
        float dust=ss(.309,.731,mixLevel);
        float tail=ss(2.4,.471,abs(abs(p.x-135.312)-.99));
        float tire=ss(2.1,.316,abs(abs(p.z+82.39-4.84*round((p.z+82.39)/4.84))-1.032));
        float travel=tail+ss(120.827,122.62,p.x)*ss(-29.,-36.,p.z)*tire;
        c*=.621+grain*.342+.245*dust-.163*travel*ss(.349,.732,wear.y-.032*micro.z);
        n=normalize(n+micro*.097+variation*.062);
        rough=.856;
    }else if(style==27||style==50){
        // Gravel and asphalt. Road faces carry transverse distance
        // from the centerline and half width through bends in the road.
        vec3 stone=tile(p.xz*.39,vec2(1,0));
        vec3 bed=n4(p*.016).rgb;
        vec3 wash=n4(p*.0032).rgb;
        float grit=ss(.521,.71,c.r);
        float tracks=.0,edge=.0;
        if(style==50){
            float x=abs(st.x);
            float runoff=st.y<3.18?x:abs(x-st.y*.468);
            float tire=abs(runoff-1.08);
            tracks=ss(.9,.069,tire+.138*(bed.y-.5));
            edge=ss(1.19,.113,st.y-x+.326*(bed.z-.5));
        }
        c*=.528+.709*stone+.261*wash.z+.13*bed.y;
        c*=.901-(.047+.084*wash.x)*tracks*ss(.28,.655,bed.x+.181*wash.z)+.022*edge;
        c*=.961+.092*n4(p*.00182).y+.164*(wash.x-.5);
        c=mix(c,vec3(.421,.342,.263),.274*grit*ss(.426,.743,wash.r+.17*bed.x));
        n=normalize(n+(.149*micro+.062*variation)*ss(.47,.048,pixelM));
        rough=.817+grit*.109;
    }else if(style==11||style==20){
        vec2 q=abs(n.y)>.604?p.xz:p.xz+vec2(.426,1.)*p.y;
        vec3 coarse=tile(q*.069,vec2(1,0)),grain=tile(q*.447,vec2(1,0));
        vec3 stained=n4(vec3(p.x,p.z,p.y)*vec3(.00338,.00338,.021)).rgb;
        float wash=.51*stained.x+.289*stained.y+.2*stained.z;
        float fade=ss(1.25,.134,pixelM);
        c*=.272+coarse*.761+grain*.412;
        float longJoint=periodic(q.x/6.122,.006),crossJoint=periodic(q.y/6.122,.006);
        float joint=max(longJoint,crossJoint);
        float strips=periodic(q.x/6.122,.013)+periodic(q.y/6.122,.016);
        c*=1.-.322*joint-.083*strips;
        vec3 dirt=vec3(.294,.256,.219);
        c=mix(c,dirt,.347*ss(.393,.704,wash+.06*micro.x));
        c*=.91+.14*stained.z;
        float slope=ss(.999,.93,abs(n.y));
        // Rain runs down the revetment. Use a horizontal coordinate
        // normal to the downhill direction so seams drain on both sides.
        vec2 downhill=normalize(n.xz+vec2(.00007,.00003));
        float along=dot(p.xz,vec2(-downhill.y,downhill.x));
        float water=fb(p*vec3(.079,.045,.008));
        if(slope>.001&&(style==11||style==20)){
            float seam=periodic(along/6.122,.021);
            vec3 v=n4(vec3(along*.063,p.y*.00317,.2411)).xyz;
            float wash2=fb(vec3(along*.00972,p.y*.00183,.083));
            float wet=ss(.503,.77,.32*v.x+.187*variation.y+.58*wash2+.039*v.z+.137*seam);
            float old=ss(-11.56,-22.54,p.y+3.12*v.z);
            c*=mix(vec3(1.),vec3(.896,.848,.812),slope*ss(.421,.703,v.z+.09*variation.y));
            c*=1.-.329*wet*slope-.087*old;
            rough-=.251*wet;
        }else c*=1.-slope*.218*ss(.458,.732,water);
        if(abs(n.y)>.8&&style==11){
            // Darkening at expansion joints, the mouth of the trench,
            // wheel paths and the edge of the launcher footprint.
            vec2 d=abs(p.xz-vec2(.0,-11.));
            vec2 delta=max(vec2(0.),d-vec2(20.62,24.38));
            float ao=1.-exp(-length(delta)*.14);
            float scorch=ss(30.,3.,length(p.xz*vec2(1.,.369)));
            c*=.861+.139*ao-.364*scorch;
            float track=ss(1.21,.32,abs(abs(p.x-36.457)-1.142))*ss(71.,31.,abs(p.z));
            c*=1.-.183*track*ss(.287,.653,stained.z);
            float line=1.-ss(.042,.067+pixelM,abs(abs(p.x)-32.112));
            float edge=1.-ss(.055,.087+pixelM,abs(abs(p.x)-12.551));
            c=mix(c,vec3(.903,.626,.189),.774*fade*max(line,edge)*ss(.313,.544,stained.x));
        }
        if(style==27){
            c*=.876+.111*micro.x;
            c*=1.-.279*ss(.63,.719,water);
        }
        n=normalize(n+micro*.069*fade+variation*.044);
        rough+=.151;
    }else if(style==12||style==13){
        vec3 a=tile(p.xz*.023,vec2(0,1)),b=tile(p.xz*.139,vec2(0,1));
        c=mix(a,b,.34)*vec3(1.053,1.,1.208)*(.67+.458*fb(p*.003));
        c+=vec3(.103,.067,.047)*ss(.454,.682,fb(p*.0067));
        if(style==13&&length(p.xz)<72.)c=mix(c,albedo.rgb,.78);
        n=normalize(n+(.139*micro+.191*variation)*ss(.74,.09,pixelM));
        rough=.98;
#ifdef CUTOUT
    }else if(style==29){
        vec4 leaf=textureGrad(scrubMap,st,grad0,grad1);
        // Integrate leaf coverage across subpixel shutter samples.
        // Premultiplied mips retain the color of thin stems at a distance.
        float threshold=FILM_FRAME>.5?.061+.865*rayPhase(gl_FragCoord.xy):.362;
        if(leaf.a<threshold)discard;
        vec3 dye=leaf.rgb/leaf.a;
        dye=mix(vec3(dot(dye,lum)),dye,.797);
        float crown=ss(-24.51,-20.45,p.y);
        vec3 cluster=n4(p*.00321).rgb-.5;
        vec3 facing=normalize(n+.692*cluster+.489*variation);
        float light=sat(.321+.86*dot(SUN,facing));
        float sky=sat(.645+.355*facing.y);
        float through=ss(-.18,.961,dot(-v,SUN));
        float occluded=steamLight(relPad,smokeField,smokeNext);
        vec3 reflectance=pow(clamp(dye*vec3(.897,.912,.839),vec3(.018),vec3(.835)),vec3(2.19));
        vec3 beam=vec3(1.226,1.121,.948)*light;
        vec3 scatter=vec3(.446,.554,.114)*through*(.256+.744*crown);
        vec3 diffuse=reflectance*((beam+scatter)*occluded+vec3(.237,.303,.413)*sky);
        diffuse*=.262+.919*occ+.129*cluster.g;
        outColor=vec4(atmosphericFog(diffuse*SUNVIS,dist,-v,dot(-v,ZENITH)),1.);
        return;
#endif
    }else if(style==19){
        c*=.81+.49*(variation.z+.62);
        n=normalize(n+variation*.83);
    }
    if(dot(n,v)<0.)n=-n;
    // Limit specular aliasing on subpixel metallic wrinkles.
    if(metal>.5){
        vec3 dx=dFdx(n),dy=dFdy(n);
        rough=sqrt(max(.0025,rough*rough+min(.083,.33*(dot(dx,dx)+dot(dy,dy)))));
    }
    vec3 color=pow(max(c,vec3(.002)),vec3(2.2));
    vec3 spec=mix(vec3(.037),color,metal);
    float nl=sat(dot(n,SUN));
    float sunlit=SUNVIS*(nl>0.?visibility(n,nl):1.);
    if(sunlit>.0)sunlit*=steamLight(relPad,smokeField,smokeNext);
    if(TIME>56.&&TIME<84.&&sunlit>.0&&objectId<=13){
        vec3 sunLocal=transpose(mat3(model))*SUN;
        vec3 co=p.xzy;
        float water=dropletShadow(co,sunLocal.xzy);
        sunlit*=.197+.803*exp(-water*848.);
    }
    vec3 direct=shade(n,v,SUN,color,spec,metal,rough)*sunColor()*sunlit;
    if(style==35){
        // Wider scatter from fine surface abrasions under grazing light.
        direct+=.067*shade(n,v,SUN,color,spec,.942,.389)*sunColor()*sunlit;
    }
    float air=exp(-max(0.,HEIGHT)*.000097);
    float earthRadius=sqrt(max(0.,1.-square(rEarth/(rEarth+max(0.,HEIGHT)))));
    float zen=dot(n,ZENITH);
    vec3 skyI=mix(vec3(.128,.116,.091),vec3(.169,.277,.461),ss(-.94,.76,zen))*air;
    vec3 earI=vec3(.107,.16,.247)*mix(.14,.72,sat(-zen))*(1.-air)*(1.-square(earthRadius))
              *ss(-.4,.66,SOLAR_ELEV);
    float canopy=steamSky(relPad,smokeField,smokeNext);
    vec3 diffuseI=skyI*canopy+earI+vec3(.006,.007,.011)+gi(relPad,n);
    vec3 r=reflect(-v,n);
    vec3 env=reflection(r,rough,air,earthRadius,relPad);
#ifdef TRACE
    if(objectId>1&&objectId<=11&&SUNVIS>.0&&(metal>.4||rough<.254))
        env=localReflection(env,n,r,rough,earthRadius,pixelM);
#endif
    vec3 F=spec+(max(spec,vec3(1.-rough))-spec)*pow5(1.-sat(dot(v,n)));
    vec3 indirectLight=color*diffuseI*(1.-metal)+env*F*(1.-rough*.629)*mix(1.,canopy,sat(dot(r,ZENITH)));
    vec3 result=direct+indirectLight*occ*(.142+.858*SUNVIS);
    float earthshine=ss(37e3,142e3,HEIGHT)*(1.-SUNVIS);
    vec3 nightSky=vec3(.0052,.0083,.0139)*(.391+1.42*sat(-zen)+.273*sat(nl));
    result+=earthshine*occ*nightSky*(color*(1.-.55*metal)+spec*.268+.248*F);
    vec3 pos=ENGINE-eyePosition;
    if(TIME>-4.&&TIME<-1.5&&dot(pos,pos)<23000.){
        mat3 assembly=mat3(frame[9].xyz,AXIS,frame[10].xyz);
        vec3 nearLight=vec3(0.);
        for(int i=0;i<4;i++){
            vec4 src=frame[45+i];
            if(src.w<.001)continue;
            vec3 d=pos+assembly*src.xyz;
            float dist2=dot(d,d);
            vec3 l=d*inversesqrt(dist2+.00001);
            float incident=src.w/(dist2+7.26);
            vec3 response=shade(n,v,l,color,spec,metal,max(.31,rough));
            nearLight+=incident*(response+.092*occ*color+.613*pow5(sat(dot(r,l)))*F);
        }
        result+=nearLight*vec3(1.,.256,.036);
    }
    if(FIRE>.0){
        float mixJ=step(1.5,STAGE);
        vec3 lightColor=mix(vec3(1.,.294,.052),vec3(.267,.498,1.),mixJ);
        vec3 lightPos=pos-AXIS*mix(7.,4.4,mixJ);
        float power=FIRE*mix(2873.,122.,mixJ)*(1.+.069*sin(TIME*53.54));
        float attenuation=power/(dot(lightPos,lightPos)+mix(41.,8.,mixJ));
        vec3 lightDir=normalize(lightPos);
        vec3 lobe=shade(n,v,lightDir,color,spec,metal,max(.286,rough));
        float ref=square(sat(dot(r,lightDir)));
        vec3 radiant=attenuation*(lobe+.085*color+ref*F*.91);
        // In the near field, integrate five finite light sources. The
        // nozzle lips occult a fraction of each source as seen from the
        // heat shield. Farther away their combined intensity is sufficient.
        if(STAGE<1.5&&dot(pos,pos)<529.){
            vec3 x=frame[9].xyz,z=frame[10].xyz;
            vec3 local=vec3(-dot(pos,x),-dot(pos,z),-dot(pos,AXIS));
            vec3 nearLight=vec3(0.);
            vec2 center=vec2(4.47,0.);
            for(int i=0;i<5;i++){
                bool middle=i==4;
                vec2 offset=middle?vec2(0.):center;
                center=vec2(-center.y,center.x);
                float drive=middle?CENTRE:outletPower(offset);
                if(drive<.0001)continue;
                float vary=sin(TIME*(57.318+float(i)*5.82)+float(i)*1.51);
                float h=6.91+.586*vary;
                vec3 delta=pos+x*offset.x+z*offset.y-AXIS*h;
                float r2=dot(delta,delta);
                vec3 l=normalize(delta);
                float occult=1.;
                if(local.z>.0){
                    vec2 q=mix(local.xy,offset,local.z/(local.z+h));
                    vec2 outer=abs(q);
                    float rad=min(length(q),length(vec2(max(outer.x,outer.y)-4.47,min(outer.x,outer.y))));
                    occult=ss(1.138,2.209,rad);
                }
                float incident=(.86+.126*vary)*drive*542./(r2+14.83);
                float broad=max(.324,rough);
                vec3 response=shade(n,v,l,color,spec,metal,broad);
                float specArc=pow5(sat(dot(r,l)));
                nearLight+=incident*(occult*(response+.62*specArc*F)+(.034+.069*occ)*color);
            }
            radiant=mix(radiant,nearLight,ss(23.,13.,length(pos)));
        }
        if(STAGE>1.5&&dot(pos,pos)<123.){
            // The cold part of each flare occludes its own dress, while
            // adjacent engines throw a softer band of light across it.
            vec3 x=frame[9].xyz,z=frame[10].xyz;
            vec2 centre=1.86676*vec2(1.0054,.9946);
            vec3 nearLight=vec3(0.);
            float height=-dot(pos,AXIS);
            for(int j=0;j<5;j++){
                if(STAGE>2.5&&j!=4)continue;
                float level=j==4?CENTRE:FIRE;
                vec3 radial=j==4?vec3(0.):x*centre.x+z*centre.y;
                centre=vec2(-centre.y,centre.x);
                if(level<.001)continue;
                vec3 from=pos+radial+height*AXIS;
                float offset=length(from);
                float fromBelow=ss(-.563,1.16,height);
                float own=ss(1.458,.968,offset);
                float blocked=own*fromBelow*ss(1.8,.01,height);
                float transmission=(1.-.95*blocked)*mix(1.,.196,ss(.06,2.18,height));
                if(style==38)transmission=mix(transmission,.79,own);
                vec3 delta=pos+radial-AXIS*2.26;
                float r2=dot(delta,delta);
                vec3 l=normalize(delta);
                float intensity=level*(STAGE>2.5?43.:22.)/(2.01+r2);
                float broad=sqrt(rough*rough+.412/(1.+r2*.196));
                vec3 lamp=shade(n,v,l,color,spec,metal,broad);
                float reflex=pow5(sat(dot(l,r)));
                nearLight+=intensity*transmission*(lamp+F*.489*reflex+.036*color*occ);
            }
            radiant=mix(radiant,nearLight,ss(11.,6.1,length(pos)));
            lightColor=vec3(.377,.548,.874);
        }
        if(F1>.001&&TIME<17.&&dot(relPad,relPad)<168000.){
            // Incoming light transported through hot steam, including the
            // trench outflow. Diffuse glow persists in direct shadow.
            float bounced=steamFire(relPad+n*.81,smokeField,smokeNext);
            float factor=.248+.592*sat(dot(n,normalize(pos-AXIS*23.)));
            vec3 surface=occ*(color*(1.-metal)*factor+F*(.218+.527*factor));
            result+=vec3(1.,.341,.083)*surface*bounced*.322;
        }
        if(STAGE<1.5&&TIME>95.){
            float fade=ss(27800.,40500.,ALTITUDE);
            radiant*=1.-fade*.62+1.42*residualGlow(TIME);
        }
        result+=lightColor*radiant;
        result+=lightColor*emit;
        if(F1>.001&&TIME<10.5&&relPad.y<21.&&abs(relPad.z)<139.){
            float z=clamp(abs(relPad.z),6.,108.);
            vec3 nearChannel=vec3(0.,-16.6+7.*ss(63.,120.,z),sign(relPad.z)*z);
            vec3 d=nearChannel-relPad;
            float thermal=F1*ss(10.5,4.,TIME)*ss(118.,44.,z)*(1632./(dot(d,d)+44.));
            result+=vec3(1.,.41,.105)*thermal*(.091*color+shade(n,v,normalize(d),color,spec,metal,max(.39,rough)));
        }
    }else if(style==9)result+=color*emit;
    // Approximate each annular source by its nearest emitting arc.
    // The centre point alone would leave the outside in complete shade.
    if(frame[30].w+frame[32].w+frame[34].w>0.){
        for(int j=30;j<=34;j+=2){
            if(frame[j].w<=.001)continue;
            vec3 delta=eyePosition-frame[j].xyz,axis=frame[j+1].xyz;
            vec3 arm=delta-axis*dot(delta,axis);
            vec3 d=arm*(frame[j+1].w/max(.0001,length(arm)))-delta;
            float power=frame[j].w/((j==30?.166:1.04)+dot(d,d));
            vec3 l=d*inversesqrt(.00001+dot(d,d));
            vec3 response=shade(n,v,l,color,spec,metal,max(rough,.37))+.069*color;
            result+=vec3(1.,.457,.134)*power*(response+F*square(sat(dot(l,r)))*.33);
        }
    }
    if(frame[36].w+frame[37].w+frame[38].w+frame[39].w>.001){
        for(int i=36;i<=39;i++){
            vec3 d=frame[i].xyz-eyePosition;
            result+=vec3(.71,.826,1.)*frame[i].w*.091/(.062+dot(d,d))
                *(color*.166+F*square(sat(dot(normalize(d),r))));
        }
    }
    if(returning&&SHOCK>.002){
        float head=dot(n,VELOCITY_AXIS);
        float slip=sat(dot(eyePosition-TARGET,VELOCITY_AXIS)*.062+.525);
        float rim=(.29+.71*slip)*(.273+.727*ss(-.096,.798,head));
        float heat=sat(SHOCK*rim*(1.51+.47*variation.x));
        result*=1.-.61*heat;
        result+=vec3(6.1,1.452,.296)*heat*heat;
        result+=vec3(5.29,4.82,3.12)*pow5(heat);
    }
    if(style==9)result+=color*1.6;
    result=atmosphericFog(result,dist,-v,dot(-v,ZENITH));
    outColor=vec4(result,1.);
}
