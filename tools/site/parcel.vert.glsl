// Each stratum is a real parcel from the same C++ sequence used at rest.
// One instance per population, engine and station. Adjacent points share
// the same slice parameters and the same 32 eddies.
layout(location=0) in vec4 particle;
layout(location=1) in vec3 drift;
layout(location=2) in int sector;
uniform sampler2D mainTex;
flat out vec2 spot;
flat out vec4 flux;
void main(){
    int j=gl_InstanceID/3,k=gl_InstanceID-j*3;
    vec4 axes=texelFetch(mainTex,ivec2(0,j),0);
    vec4 sizes=texelFetch(mainTex,ivec2(1,j),0);
    vec3 turn=texelFetch(mainTex,ivec2(2,j),0).xyz;
    vec4 wave=texelFetch(mainTex,ivec2(3+2*sector,j),0);
    float heat=texelFetch(mainTex,ivec2(4+2*sector,j),0).r;
    vec2 shear=particle.xy*(1.+particle.z*wave.x)+vec2(-particle.y,particle.x)*wave.y;
    vec2 randomPair=vec2(particle.w,drift.x);
    float arc=turn.z*drift.z;
    vec2 p;
    if(k==0){
        p=vec2(axes.x,axes.w)+sizes.x*(shear+randomPair*wave.z);
        flux=vec4(sizes.w,0.,0.,0.);
    }else if(k==1){
        p=vec2(axes.y,axes.w)+sizes.y*(shear+randomPair*wave.w);
        arc*=.627;
        float hot=sizes.w*drift.y*1.4516;
        flux=vec4(0.,hot,0.,hot*heat);
    }else{
        p=vec2(axes.z,.65*axes.w)+sizes.z*(.27*shear+.73*particle.xy);
        arc*=.222;
        flux=vec4(0.,0.,sizes.w,0.);
    }
    float t=.5*arc*(1.+.085*arc*arc);
    float s=2.*t/(1.+t*t),c=1.-t*s;
    p=mat2(c,s,-s,c)*p;
    p=mat2(turn.x,turn.y,-turn.y,turn.x)*p+28.;
    bool outside=any(lessThan(p,vec2(.5)))||any(greaterThanEqual(p,vec2(55.5)));
    int layer=j/5;
    spot=p+56.*vec2(layer%8,layer/8);
    gl_Position=outside||sizes.w<=0.?vec4(-3.,-3.,0.,1.)
        :vec4(spot/vec2(224.,168.)-1.,0.,1.);
    gl_PointSize=2.;
}
