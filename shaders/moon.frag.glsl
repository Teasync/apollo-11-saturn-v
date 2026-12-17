in vec3 direction;
uniform sampler2D moonMap;
out vec4 outColor;
void main(){
    vec3 rd=normalize(direction);
    float mu=dot(rd,ZENITH);
    if(mu<HORIZON)discard;
    float tangent=(rEarth+HEIGHT)*sqrt(max(.0,1.-square(min(.0,mu))))-rEarth;
    float trans=ss(3280.,32170.,tangent)*ss(3800.,22000.,HEIGHT);
    vec3 p=(rd*dot(rd,MOON)-MOON)/LUNAR_RADIUS;
    float r2=dot(p,p);
    float width=max(.0001,fwidth(r2)*.63);
    float inside=ss(1.+width,1.-width,r2);
    if(inside<.001)discard;
    vec3 n=normalize(p-rd*sqrt(max(.0,1.-r2)));
    vec2 uv=vec2(.5+atan(dot(n,LUNAR_EAST),dot(n,LUNAR_PRIME))/tau,
                 .5-asin(clamp(dot(n,LUNAR_POLE),-1.,1.))/pi);
    vec3 albedo=texture(moonMap,uv).rgb;
    albedo=albedo*albedo*.216;
    float nl=sat(dot(n,SUN)),nv=sat(-dot(n,rd));
    // The Sun is close to the Moon in the launch sky. For this thin
    // crescent, use a blend of Lommel-Seeliger and diffuse reflection.
    float solar=mix(nl,nl/max(.045,nl+nv),.705);
    float earth=sat(-dot(n,MOON));
    vec3 light=vec3(1.,.984,.953)*solar*1.243+vec3(.039,.055,.084)*earth*.149;
    outColor=vec4(albedo*light,inside*trans);
}
