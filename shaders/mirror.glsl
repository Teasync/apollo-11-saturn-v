// Reflective orbital surfaces see the actual flight meshes even if the
// source is offscreen or occluded in the main camera. The BLAS records
// are threaded, so divergent paths do not need local traversal stacks.
uniform highp sampler2D facets;
uniform mat4 instances[13];
vec4 recordAt(int p){
    return texelFetch(facets,ivec2(p&1023,p>>10),0);
}
vec3 normalAt(int packedN){
    vec2 oct=vec2((packedN>>7)&127,packedN&127)/63.5-1.;
    vec3 n=vec3(oct,1.-abs(oct.x)-abs(oct.y));
    float t=max(-n.z,0.);
    n.xy+=mix(vec2(t),vec2(-t),greaterThanEqual(n.xy,vec2(0.)));
    return normalize(n);
}
struct SurfaceHit{
    vec3 color;
    vec3 normal;
    int type;
    float t;
};
bool boundsTest(vec3 pos,vec3 inv,float farthest,vec3 a,vec3 b){
    vec3 f=(a-pos)*inv,g=(b-pos)*inv;
    vec3 entry=min(f,g),leave=max(f,g);
    float nearT=max(.0,max3(entry));
    return nearT<=min(farthest,min(min(leave.x,leave.y),leave.z));
}
bool closestSurface(vec3 origin,vec3 direction,float minimum,out SurfaceHit hit){
    int which=-1,link=0;
    float closest=140.;
    vec2 uv=vec2(0.);
    for(int k=0;k<13;k++){
        mat4 body=instances[k];
        int node=int(body[0].w);
        if(node<0)break;
        int end=int(body[1].w);
        mat3 basis=transpose(mat3(body));
        vec3 ray=basis*direction;
        vec3 eye=basis*(origin-body[3].xyz);
        vec3 inv=mix(vec3(-1.),vec3(1.),step(vec3(0.),ray))/max(abs(ray),vec3(1.e-12));
        // The outer bound protects against a corrupt node pointer. Normal
        // rays visit a few dozen internal nodes and a few leaf clusters.
        for(int visit=0;visit<640;visit++){
            if(node>=end)break;
            vec4 a=recordAt(node),b=recordAt(node+1);
            if(!boundsTest(eye,inv,closest,a.xyz,b.xyz)){
                node=int(a.w);
                continue;
            }
            int count=int(b.w);
            node+=2;
            for(int j=0;j<5;j++){
                if(j>=count)break;
                vec3 v0=recordAt(node).xyz;
                vec3 e1=recordAt(node+1).xyz,e2=recordAt(node+2).xyz;
                vec3 h=cross(ray,e2);
                float determinant=dot(e1,h);
                vec3 delta=eye-v0,q=cross(delta,e1);
                vec3 bary=vec3(dot(h,delta),dot(ray,q),dot(q,e2))/determinant;
                if(abs(determinant)>1.e-13&&min(bary.x,bary.y)>=.0&&
                   bary.x+bary.y<=1.&&bary.z>minimum&&bary.z<closest){
                    closest=bary.z;
                    uv=bary.xy;
                    which=k;
                    link=node;
                }
                node+=3;
            }
        }
    }
    if(which<0)return false;
    ivec3 info=ivec3(recordAt(link).w,recordAt(link+1).w,recordAt(link+2).w);
    hit.type=((info.x>>14)&3)|(((info.y>>14)&3)<<2)|(((info.z>>14)&3)<<4);
    hit.color=vec3(info>>16)/255.;
    vec3 n=normalAt(info.x)*(1.-uv.x-uv.y)+normalAt(info.y)*uv.x+normalAt(info.z)*uv.y;
    hit.normal=normalize(mat3(instances[which])*n);
    hit.normal*=dot(hit.normal,direction)>0.?-1.:1.;
    hit.t=closest;
    return true;
}
vec3 surfaceLight(SurfaceHit hit,vec3 origin,vec3 ray,float rough,float earthRadius){
    vec3 p=origin+ray*hit.t;
    vec3 n=hit.normal;
    float nl=sat(dot(n,SUN));
    vec3 co=lightProject(p+.00183*n);
    float sun=1.;
    if(max3(abs(co))<.998){
        co=co*.5+.5;
        co.z-=.685/float(textureSize(shadowMap,0).x);
        sun=texture(shadowMap,co);
    }
    int m=hit.type;
    bool mirror=m==4||m==6||m==35||m==41||m==42||m==47;
    float metal=mirror?.821:m==3||m==10||m==24?.538:.066;
    float width=mirror?.265:metal>.5?.388:.61;
    float lobe=sqrt(width*width+rough*rough);
    vec3 c=pow(hit.color,vec3(2.2)),spec=mix(vec3(.036),c,metal);
    vec3 light=shade(n,-ray,SUN,c,spec,metal,lobe)*sunColor()*sun;
    vec3 glint=reflect(ray,n);
    vec3 planet=vec3(.016,.047,.115)*ss(.88,1.,dot(-ZENITH,glint)/max(.01,earthRadius));
    vec3 sky=vec3(.008,.01,.014)+vec3(.072,.126,.214)*sat(-dot(n,ZENITH))
        *(1.-earthRadius*earthRadius)*ss(-.4,.66,SOLAR_ELEV);
    return (light+sky*c*(1.-metal)+planet*spec)*SUNVIS;
}
// Integrate a narrow set of directions in the microfacet lobe. During
// film exposure the shutter samples supply additional azimuths.
vec3 localReflection(vec3 background,vec3 n,vec3 r,float rough,float earthRadius,float pixelM){
    float fade=ss(.511,.204,rough)*ss(.225,.039,pixelM);
    if(fade<.016)return background;
    vec3 geometric=normalize(normalWS);
    geometric*=dot(geometric,eyePosition)>.0?-1.:1.;
    float bias=clamp(pixelM*.373,.00074,.0081);
    vec3 start=eyePosition+geometric*bias;
    vec3 t=normalize(cross(abs(r.x)<.857?vec3(1,0,0):vec3(0,0,1),r));
    vec3 b=cross(r,t);
    float turn=rayPhase(gl_FragCoord.xy)*tau;
    vec2 slope=vec2(sin(turn),cos(turn))*rough*rough*.661;
    int count=QUALITY>2.5?2:1;
    vec3 result=vec3(0.);
    for(int j=0;j<2;j++){
        if(j>=count)break;
        vec3 d=normalize(r+slope.x*t+slope.y*b);
        slope=-slope;
        SurfaceHit contact;
        if(dot(d,geometric)>.0&&closestSurface(start,d,bias,contact)){
            vec3 light=surfaceLight(contact,start,d,rough,earthRadius);
            result+=mix(light,background,ss(38.,138.,contact.t)*.8);
        }else result+=background;
    }
    return mix(background,result/float(count),fade);
}
