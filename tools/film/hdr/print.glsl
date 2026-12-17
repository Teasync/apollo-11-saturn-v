// A second print from the floating-point image arriving at the lens.
// Keep the black, chromatic response and grain of the reference print.
// The shoulder has an independent response to excess *scene* exposure.
// The SDR result by itself contains too little information to recover it.
vec3 luminancePrint(vec3 light,vec3 base){
    light=clamp(light,vec3(0.),vec3(65504.));
    vec3 x=vec3(dot(light,vec3(.974,.038,.013)),
                dot(light,vec3(.021,.947,.060)),
                dot(light,vec3(.030,.046,.928)))/vec3(1.025,1.028,1.004);
    // Dye crossover above diffuse white. Keep the core color through the
    // early shoulder and allow hot highlights to converge gradually.
    x=mix(x,vec3(dot(x,lum)),.018+.058*ss(2.7,19.,max3(x)));
    vec3 paper=203.*pow(clamp(base,vec3(0.),vec3(1.)),vec3(2.4));
    vec3 high=pow(max(vec3(0.),x-.42),vec3(1.8));
    return mix(paper,vec3(1000.),high/(6.99+high));
}
vec3 pqCode(vec3 printLight){
    // Linear BT.709 primaries, D65, to BT.2020 primaries at the same white.
    vec3 target=vec3(dot(printLight,vec3(.627403896,.329283038,.043313066)),
                     dot(printLight,vec3(.069097289,.919540395,.011362316)),
                     dot(printLight,vec3(.016391439,.088013308,.895595253)));
    // Inverse ST 2084 EOTF. Use all the transport bits up to our
    // 1,000 cd/m² ceiling. plates.cpp restores the standard code range.
    vec3 l=pow(max(target,vec3(0.))*.0001,vec3(2610./16384.));
    vec3 pq=pow((3424./4096.+(2413./128.)*l)/(1.+(2392./128.)*l),vec3(2523./32.));
    return clamp(pq/.751827096247041,vec3(0.),vec3(1.));
}
vec4 packNeutral(vec3 linear709){
    vec3 rgb=pqCode(linear709);
    uvec3 c=uvec3(floor(rgb*vec3(2047.,2047.,1023.)+.5));
    uint tail=(c.r&7u)|((c.g&7u)<<3u)|((c.b&3u)<<6u);
    // Offscreen RGBA8 data target. No blending, conversion or dithering.
    // No HTML canvas conversion. The fourth byte carries residual bits.
    return vec4(uvec4(c.r>>3u,c.g>>3u,c.b>>2u,tail))*(1./255.);
}
vec4 packPrint(vec3 sceneExposure,vec3 base){
    return packNeutral(luminancePrint(sceneExposure,base));
}
