layout(location=0) in vec4 sphere;
layout(location=1) in vec4 attributes;
layout(location=2) in vec4 direction;
out vec2 local;
flat out vec4 info;
flat out vec4 sizeAndDist;
flat out vec4 lineOrigin;
flat out vec3 localLight;
vec2 boundsAt(vec3 p,float r,vec2 corner){
    vec2 q=vec2(dot(p,RIGHT),dot(p,UP))+corner*r;
    float d=dot(p,FORWARD);
    return q/(max(vec2(NEAR),d-sign(q*corner)*r)*TANF*vec2(ASPECT,1.));
}
void main(){
    vec2 c=vec2(float(gl_VertexID%2),float(gl_VertexID/2))*2.-1.;
    local=c;info=attributes;
    lineOrigin=sphere;
    if(attributes.z>=3.5){
        // Bound both end discs conservatively. The fragment stage trims
        // this projected rectangle against the actual 3D cone and depth.
        vec2 nearEnd=boundsAt(sphere.xyz,sphere.w,c);
        vec2 farEnd=boundsAt(sphere.xyz+direction.xyz*attributes.w,sphere.w+attributes.w*attributes.y,c);
        vec2 xy=c*max(nearEnd*c,farEnd*c);
        gl_Position=vec4(clamp(xy,vec2(-1.1),vec2(1.1)),0.,1.);
        localLight=direction.xyz;sizeAndDist=vec4(0.);
        return;
    }
    float z=dot(sphere.xyz,FORWARD);
    vec3 x=cross(FORWARD,direction.xyz);
    if(dot(x,x)<.0001)x=RIGHT;
    else x=normalize(x);
    vec3 y=cross(x,FORWARD);
    float aspect=mix(1.,attributes.w,length(cross(FORWARD,direction.xyz)));
    vec3 pos=sphere.xyz+sphere.w*(c.x*x+c.y*y*aspect);
    gl_Position=project(pos);
    sizeAndDist=vec4(sphere.w,z,length(sphere.xyz-ENGINE),length(sphere.xyz-PAD));
    localLight=vec3(dot(SUN,x),dot(SUN,y),-dot(SUN,FORWARD));
}
