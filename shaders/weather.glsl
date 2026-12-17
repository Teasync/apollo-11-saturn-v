// Copernicus ERA5 for 16 July 1969. The launch is 1,680 seconds
// before the first 14 UTC analysis. Transport the two bracketing
// columns to the requested time before blending optical properties.
uniform highp sampler2DArray cloudMap,stormMap;
struct Column {
    vec4 lower;  // log extinction and sky fraction, low and middle
    vec4 upper;  // log extinction and sky fraction, ice and two heights
    vec3 wind;   // km/s tangential to the sphere
};
Column airColumn(vec3 up,float alt,float lod){
    vec2 uv=planetUV(up);
    vec2 q=vec2(uv.x-.5+.5/720.,(360.*uv.y+.5)/361.);
    float date=(TIME-1680.)/7200.;
    float slot=step(1.,date),f=date-slot;
    float lag=ss(.65,1.35,date);
    vec4 wind=textureLod(stormMap,vec3(q,0.),max(.0,lod-1.));
    if(lag>.0)wind=mix(wind,textureLod(stormMap,vec3(q,1.),max(.0,lod-1.)),lag);
    wind=(wind*255.-128.)/1500.;
    vec2 velocity=mix(wind.xy,wind.zw,ss(2.85,10.6,alt));
    vec3 east=cross(NORTH,up);
    float r=max(.0031,length(east));
    east/=r;
    vec3 flow=velocity.x*east+velocity.y*cross(up,east);
    vec2 drift=velocity*vec2(1./(tau*r),-1./pi)*(7200./6371.);
    vec2 da=uv-drift*f,db=da+drift;
    vec2 a=vec2(da.x-.5+.5/1440.,(da.y*720.+.5)/721.);
    vec2 b=vec2(db.x-.5+.5/1440.,(db.y*720.+.5)/721.);
    vec4 low=textureLod(cloudMap,vec3(a,slot*2.),lod);
    vec4 high=textureLod(cloudMap,vec3(a,slot*2.+1.),lod);
    if(f>.0){
        low=mix(low,textureLod(cloudMap,vec3(b,slot*2.+2.),lod),f);
        high=mix(high,textureLod(cloudMap,vec3(b,slot*2.+3.),lod),f);
    }
    return Column(low,high,flow);
}
vec3 columnDepth(Column c){
    return exp(vec3(c.lower.xz,c.upper.x)*(1./.1845))-1.;
}

// Vertical escape plus diffuse in-scattering from the steam solve.
// A receiver under the cloud loses part of the sky hemisphere in
// addition to the direct solar shadow on the leeward side.
float steamSky(vec3 p,sampler3D a,sampler3D b){
    if(frame[25].w<=0.||frame[26].w>1.5)return 1.;
    vec3 q=(p-frame[25].xyz)/frame[26].xyz;
    if(min3(q)<0.||max3(q)>1.)return 1.;
    float sky=mix(textureLod(a,q,0.).b,textureLod(b,q,0.).b,frame[20].x);
    float overcast=ss(.799,.16,sky)*exp(-.074*frame[20].z);
    return 1.-.687*overcast;
}
