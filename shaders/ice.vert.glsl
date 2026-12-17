layout(location=0) in vec4 sphere;
layout(location=1) in vec4 data;
layout(location=2) in vec4 spin;
out vec3 position;
flat out vec3 normal;
flat out float volume;
out vec3 localIce;
vec3 tumble(vec3 p){
    float c=cos(spin.w),s=sin(spin.w);
    vec3 axis=TIME>11824.?normalize(spin.xyz):spin.xyz;
    return p*c+cross(axis,p)*s+axis*(dot(axis,p)*(1.-c));
}
vec3 rim(int k){
    float idx=float(k%11);
    float offset=hash12(vec2(idx,data.x));
    float a=(idx+offset*.438)*tau/11.+data.y;
    float edge=.374+.574*hash12(vec2(data.y,idx));
    float u=cos(a)*data.z*edge;
    float v=sin(a)*data.w*edge;
    // Curled edges and the irregular fracture plane of a thin sheet.
    return vec3(u,v,.099*(offset-.5)+.192*v*v-.073*u*v);
}
void main(){
    int face=gl_VertexID/3;
    float s=face<11?1.:-1.;
    vec3 a=vec3(0.,0.,.073*s),b=rim(face),c=rim(face+1);
    vec3 p=gl_VertexID%3==0?a:gl_VertexID%3==1?b:c;
    normal=tumble(normalize(cross(b-a,c-a))*s);
    position=sphere.xyz+tumble(p)*sphere.w;
    volume=TIME>11824.?length(spin.xyz):sphere.w;
    localIce=vec3(p.xy,fract(.381966*data.x));
    gl_Position=project(position);
}
