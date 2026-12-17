layout(location=0) in vec3 celestial;
layout(location=1) in vec2 photometry;
out vec3 colour;
void main(){
    float c=frame[42].w,s=frame[43].w;
    vec3 dir=normalize(celestial*c-cross(NORTH,celestial)*s+NORTH*dot(NORTH,celestial)*(1.-c));
    gl_Position=project(dir);
    gl_Position.z=-gl_Position.w;
    // Discard sources occulted by the Moon or by the limb. Star images
    // have a nearly constant size on film, independent of lens focal length.
    float mu=dot(dir,ZENITH);
    float tangent=(rEarth+HEIGHT)*sqrt(max(.0,1.-square(min(.0,mu))))-rEarth;
    float through=ss(10543.,42700.,tangent)*ss(52180.,102000.,HEIGHT);
    if(mu<HORIZON||dot(dir,MOON)>1.-.5*square(LUNAR_RADIUS)||through<=0.)
        gl_Position=vec4(2.,2.,2.,1.);
    float mag=photometry.x/24.-2.;
    float bv=photometry.y/96.-.5;
    vec3 temp=mix(vec3(.57,.71,1.),vec3(1.,.955,.894),ss(-.24,.62,bv));
    temp=mix(temp,vec3(1.,.572,.28),ss(.56,1.60,bv));
    float flux=.756*exp2(-1.19*mag);
    float brightness=.0017+.9983*ss(.74,.02,max(SUNVIS,DAYLIGHT));
    colour=through*temp*flux*brightness;
    gl_PointSize=clamp(RES.y*.00382,3.42,9.)*(1.+.234*ss(2.,-.7,mag));
}
