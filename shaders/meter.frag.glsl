in vec2 uv;
out vec4 outColor;
uniform sampler2D mainTex,nextTex;
vec3 sourceDisc(out float response){
    response=0.;
    // Estimate energy entering the lens from the resolved solar image after
    // the atmosphere, clouds, steam, and the solid silhouette have attenuated it.
    if(dot(SUN,FORWARD)<.14||SOLAR_ELEV<HORIZON-.009)return vec3(0.);
    vec4 clip=project(SUN);
    vec2 center=.5+.5*clip.xy/clip.w;
    vec2 axisWeight=abs(center-.5);
    if(any(greaterThan(axisWeight,vec2(.534))))return vec3(0.);
    // Centre-weighted spot metering. A disc first grazing the film gate
    // already produces glare, but it is outside the photometer's central
    // response. Track its solid angle continuously while the head tilts,
    // without advancing an adaptation clock when a paused frame is redrawn.
    vec2 falloff=vec2(ss(.5,.214,axisWeight.x),ss(.5,.214,axisWeight.y));
    response=falloff.x*falloff.y;
    vec3 x=normalize(cross(SUN,UP)),y=cross(x,SUN);
    vec3 flux=vec3(0.);
    vec2 axis=vec2(1.,0.);
    for(int i=0;i<144;i++){
        float t=sqrt((float(i)+.5)/144.);
        vec3 ray=SUN+(axis.x*x+axis.y*y)*(.004575*t);
        axis=mat2(-.737369,.675490,-.675490,-.737369)*axis;
        vec4 q=project(ray);
        vec2 st=.5+.5*q.xy/q.w;
        if(all(lessThan(abs(st-.5),vec2(.5)))){
            vec3 y=textureLod(nextTex,st,0.).rgb;
            flux+=clamp(y-vec3(1.39),vec3(.0),vec3(136.));
        }
    }
    return min(vec3(1.),flux/(144.*99.));
}
// Centre-weighted integrating meter. The input was filtered in linear
// light. Compress the influence of reflectors, sun and engine cores.
// Stateless so the transfer function follows the frame on random access.
void main(){
    vec2 integral=vec2(0.);
    for(int j=0;j<18;j++)for(int i=0;i<32;i++){
        vec2 st=(vec2(float(i),float(j))+.5)/vec2(32.,18.);
        vec2 r=st-.5;
        float w=.382+exp(-8.74*dot(r,r));
        float y=dot(textureLod(mainTex,st,.0).rgb,lum);
        integral+=vec2(sqrt(.084+min(4.,max(.0,y))),1.)*w;
    }
    float mean=max(0.,square(integral.x/integral.y)-.084);
    float direct=clamp(pow(.317/(.078+mean),.484),.334,1.051);
    float dark=clamp(pow(.177/(.004+mean),.633),1.19,9.65);
    float exposure=mix(direct,dark,ss(.86,.018,SUNVIS)*ss(130.,95e3,HEIGHT));
    float response;
    vec3 image=sourceDisc(response);
    exposure/=1.+.531*response*sqrt(dot(image,lum));
    outColor=vec4(exposure*.10,image);
}
