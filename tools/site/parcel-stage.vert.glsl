// Follow every grain emitted by the separation motors. A change of
// viewpoint never changes the release clock or particle seeds.
layout(location=0) in vec4 grain;
layout(location=1) in float warmth;
layout(location=2) in vec4 emission;
layout(location=3) in vec4 descent;
layout(location=4) in vec4 along;
layout(location=5) in vec4 normalToJet;
layout(location=6) in vec4 tangentToJet;
layout(location=7) in vec4 surface;
flat out vec2 spot;
flat out vec4 flux;
void main(){
    vec2 spin=mat2(surface.x,-surface.y,surface.y,surface.x)*grain.xy;
    bool retro=normalToJet.w>0.;
    vec2 slope=retro?vec2(abs(.505*spin.x+tangentToJet.w),.51*spin.y):
        vec2(.081*spin.x+.212*spin.y*spin.y,.646*spin.y);
    slope+=surface.zw;
    vec3 eject=(along.xyz+normalToJet.xyz*slope.x+tangentToJet.xyz*slope.y)*grain.z;
    float tau=retro?(.254+.54*grain.w)*normalToJet.w:1.54*grain.w;
    float carry=(1.-exp(-emission.w/tau))*tau;
    vec3 p=(emission.xyz+(descent.xyz+eject)*carry)/2.125+vec3(37.5,37.5,-.5);
    bool outside=any(lessThan(p,vec3(1.)))||any(greaterThanEqual(p,vec3(74.,74.,100.)));
    int layer=int(p.z);
    // Both neighboring depth slices share the same footprint. Store them
    // together to avoid integrating and rasterizing each particle twice.
    vec2 energy=vec2(1.,along.w*warmth)*(1024.*descent.w);
    flux=vec4(energy*(1.-fract(p.z)),energy*fract(p.z));
    // Split adjacent grains into two independent sums. The young,
    // dense sheet can send thousands of unequal terms to one cell.
    // The smaller sums preserve weak contributions in RGBA16F.
    vec2 tile=76.*vec2(layer%17,layer/17+6*(gl_VertexID&1));
    spot=tile+p.xy+.5;
    vec2 center=tile+floor(p.xy)+1.;
    gl_Position=outside?vec4(-3.,-3.,0.,1.):vec4(center/vec2(646.,456.)-1.,0.,1.);
    gl_PointSize=2.;
}
