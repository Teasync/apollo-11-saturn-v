in vec3 position;
flat in vec3 normal;
flat in float volume;
in vec3 localIce;
out vec4 outColor;
uniform sampler2DShadow shadowMap,wideShadow;
uniform vec2 shutterBin;
void main(){
    // Stratify time within one aperture sample. Separate subpixels can
    // see separate positions of the same flake without a transparent ghost.
    if(shutterBin.y>1.&&floor(rayPhase(gl_FragCoord.xy)*shutterBin.y)!=shutterBin.x)discard;
    vec3 st=lightProject(position);
    float sun=1.;
    if(max3(abs(st))<.997){
        st=st*.5+.5;st.z-=.000312;
        sun=texture(shadowMap,st);
    }else if(frame[27].w>.5){
        st=padProject(position)*.5+.5;st.z-=.000348;
        sun=texture(wideShadow,st);
    }
    vec3 view=-normalize(position);
    if(TIME>11824.){
        // Tumbling paint and insulation. Bright, short glints in space,
        // with flux conserved when a fleck subtends less than one pixel.
        float a=abs(dot(normal,SUN));
        float spec=pow(sat(dot(reflect(-SUN,normal),view)),63.);
        float matte=.178+.94*localIce.z;
        vec3 surface=mix(vec3(.916,.392,.082),vec3(1.,.968,.928),ss(.19,.28,localIce.z));
        vec3 light=surface*(sun*(a*matte+8.7*spec)*sunColor()*.42+vec3(.009,.016,.029));
        outColor=vec4(light*volume,1.);
        return;
    }
    vec3 q=localIce*vec3(.193,.193,1.);
    vec3 bubble=n4(q).xyz-.5;
    vec3 crack=n4(q*2.91+.174*bubble).zxy-.5;
    vec3 grain=n4(q*9.74+.17*crack).xyz-.5;
    float ridge=ss(.063,.006,abs(crack.x+.167*grain.x));
    float facet=sat(.55+.976*bubble.x+.631*crack.z+.31*grain.y+.386*ridge);
    vec3 n=normalize(normal+.106*bubble+.16*crack+.087*grain);
    n*=dot(n,view)<.0?-1.:1.;
    float f=dot(n,SUN);
    float fresnel=.018+.982*pow5(1.-sat(dot(n,view)));
    float scattered=.152+.495*abs(f)+.195*max(.0,f);
    float glint=pow(sat(dot(reflect(-SUN,n),view)),159.);
    vec3 light=vec3(.154,.213,.287)+sun*(vec3(1.19,1.28,1.369)*scattered+glint*7.41);
    vec3 src=ENGINE-position-AXIS*6.73;
    // The spray sees a warm extended emitter below the five lips.
    float fire=F1*(924./(39.+dot(src,src))+
        312./(76.+dot(src-AXIS*10.,src-AXIS*10.)));
    light+=vec3(1.,.404,.095)*fire*(.31+.739*abs(dot(n,normalize(src))));
    float thin=ss(1.08,.39,length(localIce.xy));
    float mass=ss(.002,.056,volume);
    float pass=.16+.253*thin+.38*facet+.091*mass;
    float opacity=mix(pass,1.,max(fresnel,glint));
    outColor=vec4(light*(.473+.137*mass+.426*facet),opacity);
}
