vec4 pondBand(vec2 p,float pixel,float periodM,float layer,float amplitude){
    float mip=max(.0,log2(128.*pixel/periodM)-.37);
    vec4 s=textureLod(dynamics,vec3(p/periodM+.5/128.,layer),mip);
    return (s*255.-128.)/127.*vec4(1./7.6,1./7.6,amplitude,1.);
}
vec4 pondAt(vec2 p,float pixel,vec3 resolved){
    vec4 a=pondBand(p,pixel,31.35,23.,.041)*resolved.x;
    if(resolved.y>.001){
        vec4 b=pondBand(p-.39*a.xy,pixel,5.76,24.,.011)*resolved.y;
        a+=b;
        if(resolved.z>.001)a+=pondBand(p-.146*a.xy,pixel,.936,25.,.00162)*resolved.z;
    }
    return a;
}
float pondGust(vec2 pos,out vec3 gust,out vec3 packet,out vec2 warp){
    // Wind patches move north across the sheltered part of the lagoon.
    vec2 air=pos+vec2(-.196,1.24)*TIME;
    gust=n4(vec3(air*vec2(.0023,.00182),.413)).xyz-.5;
    packet=n4(vec3(air*vec2(.0137,.0095),.219)+.057*gust).xyz-.5;
    float energy=clamp(1.138+1.42*gust.x+.917*packet.x,.42,1.68);
    warp=gust.xy*1.48+packet.xy*.377;
    return energy;
}

// Four filtered spectral bands, each containing two slope components,
// displacement and the negative surface Laplacian. A much larger current
// refracts the wave crests, eliminating coherence between adjacent tiles.
vec4 seaBand(vec2 p,float pixel,float extent,float layer,float height){
    float lod=max(0.,log2(max(.0001,pixel)*128./extent)-.33);
    vec4 b=(textureLod(dynamics,vec3(p/extent+.5/128.,layer),lod)*255.-128.)/127.;
    return b*vec4(.373134,.373134,height,1.);
}
vec4 swell(vec2 p,float pixel){
    vec3 large=vec3(dot(p,vec2(.000116,-.000223)),dot(p,vec2(.000217,.000084)),dot(p,vec2(-.000085,.000255)));
    vec3 current=n4(large+vec3(.001,-.002,.000221)*TIME).rgb-.5;
    vec3 refraction=n4(large*4.7+current*.192+.000724*TIME).rgb-.5;
    p+=current.xy*89.193;
    vec4 a=seaBand(p,pixel,927.41,0.,1.77);
    if(pixel<61.){
        p+=refraction.xz*13.6-4.31*a.xy;
        vec4 b=seaBand(p,pixel,113.27,1.,.571);
        a+=b*ss(61.,17.,pixel);
        if(pixel<8.61){
            p+=a.xy*6.23;
            vec4 c=seaBand(p,pixel,15.73,2.,.078);
            a+=c*ss(8.61,2.57,pixel);
            if(pixel<1.61){
                vec4 d=seaBand(p+c.xy*.591,pixel,2.114,3.,.012);
                a+=d*ss(1.61,.224,pixel);
            }
        }
    }
    return a;
}
// Unpolarized Fresnel for air and water. The two rays refract into the
// same medium for the sunlight down to the bed and the return to camera.
float seaFresnel(float c){
    c=sat(c);
    const float eta=1.333;
    float g=sqrt(eta*eta+c*c-1.);
    return .5*(square((g-c)/(g+c))+square((eta*eta*c-g)/(eta*eta*c+g)));
}
// The tracked spent stage uses an east/north chart centred on its
// computed impact. Surface waves, fluid volume and ejecta share this
// chart, even as the scene rotates through ECI coordinates.
vec4 seaIntersection(vec2 start,vec2 d,float mu,float pixel,float dist,out vec2 p){
    p=start;
    vec4 w=swell(p,pixel);
    if(dist>3100.||mu<.018)return w;
    float weight=ss(.018,.054,mu)*ss(3100.,1260.,dist);
    float t=clamp(-w.z/max(.115,mu),-dist+.07,18.);
    if(QUALITY<1.5||dist>1200.||mu>.55){
        p=start+d*(t*weight);
        return swell(p,pixel);
    }
    // Find the first up-facing crossing. The eye can see several crests
    // on the same ray near the horizon. Bracket in metres, then refine.
    float reach=min(19.,1.126/max(.046,mu));
    float left=max(.07-dist,-reach),hi=reach;
    int steps=QUALITY>2.5?15:9;
    float stride=(hi-left)/float(steps);
    float low=-left*mu-swell(start+left*d,pixel).z;
    for(int i=0;i<15;i++){
        if(i>=steps)break;
        float right=left+stride;
        float high=-right*mu-swell(start+right*d,pixel).z;
        if(high<=.0&&low>.0){
            for(int j=0;j<3;j++){
                float x=mix(left,right,.5);
                float y=-x*mu-swell(start+x*d,pixel).z;
                if(y>.0){left=x;low=y;}
                else{right=x;high=y;}
            }
            t=mix(left,right,low/max(.00001,low-high));
            break;
        }
        left=right;
        low=high;
    }
    p=start+d*(t*weight);
    return swell(p,pixel);
}
vec2 waveSlope(vec2 p,vec4 w,float area){
    vec3 broad=n4(vec3(p*.000436,TIME*.00011)).rgb-.5;
    vec3 narrow=n4(vec3((p+.16*TIME)*vec2(.019,.024),TIME*.0483)+broad*.593).rgb-.5;
    vec3 ripples=n4(vec3(p*.243,TIME*.173)+.113*narrow).rgb-.5;
    float resolved=ss(.92,.038,area);
    vec2 perturb=w.xy*(1.+.34*clamp(w.w,-.5,.87));
    perturb+=.092*narrow.xy*ss(8.,.23,area)+ripples.xy*.108*resolved+.023*broad.xy;
    return perturb;
}
