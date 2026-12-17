// Reconstruct only the distant, premultiplied exhaust. A fin or strut
// can cover a single full-resolution pixel between two wake samples.
in vec2 uv;
out vec4 outColor;
uniform sampler2D fxTex,depthTex;
uniform float nearestWake;
void main(){
    float z=textureLod(depthTex,uv,0.).r;
    if(z*nearestWake>NEAR){outColor=vec4(0.);return;}
    vec4 fog=textureLod(fxTex,uv,0.);
    if(z<=0.||fog.a<.001){outColor=fog;return;}
    // At intersections keep samples from the same side of a depth edge.
    vec2 size=vec2(textureSize(fxTex,0));
    vec2 corner=uv*size-.5;
    vec2 w=fract(corner);
    vec4 sum=vec4(0.);
    float weight=0.;
    for(int i=0;i<4;i++){
        vec2 side=vec2(i&1,i>>1);
        vec2 st=(floor(corner)+side+.5)/size;
        float d=textureLod(depthTex,st,0.).r;
        vec2 xy=mix(1.-w,w,side);
        float k=xy.x*xy.y*ss(.13,.02,abs(z-d)/z);
        sum+=k*textureLod(fxTex,st,0.);
        weight+=k;
    }
    outColor=weight>.0001?sum/weight:fog;
}
