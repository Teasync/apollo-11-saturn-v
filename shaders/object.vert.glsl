invariant gl_Position;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 paint;
layout(location=3) in vec3 tex;
uniform mat4 model;
#ifdef DEPTH
uniform bool wide,lightSpace;
void main(){
    vec3 p=(model*vec4(position,1.)).xyz;
    vec3 q=lightSpace?shadowLocal(p,wide):(wide?padProject(p):lightProject(p));
    gl_Position=tex.z==22.?vec4(2.,2.,2.,1.):vec4(q,1.);
}
#else
out vec3 eyePosition;
out vec3 normalWS;
out vec4 albedo;
out vec3 localPosition;
out vec2 st;
flat out int style;
void main(){
    vec3 pos=position;
    // The sky draws the relief under the palmettos at sea level.
    if(tex.z==29.){
        // Wind moves north from the lagoon. Bend the lighter crowns,
        // pin the roots, and keep every branch on the same mission clock.
        float h=max(0.,pos.y+24.5);
        vec2 air=pos.xz+vec2(-.196,1.24)*TIME;
        float roll=sin(.51*air.y-.143*air.x+.196*sin(.94*TIME));
        float ripple=sin(1.744*air.y+.322*air.x);
        pos.xz+=min(h,6.1)*vec2(.0043*roll+.0022*ripple,-.012-.0098*roll-.0037*ripple);
        pos.y=max(pos.y,-24.5);
    }
    eyePosition=(model*vec4(pos,1.)).xyz;
    normalWS=mat3(model)*normal;
    albedo=paint;
    st=tex.xy;
    style=int(tex.z+.5);
    localPosition=position;
    gl_Position=project(eyePosition);
}
#endif
