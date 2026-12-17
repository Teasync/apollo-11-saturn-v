uniform sampler2D mainTex;
uniform int vertical;
out vec4 outColor;
void main(){
    ivec2 p=ivec2(gl_FragCoord.xy),stepDir=vertical==0?ivec2(1,0):ivec2(0,1);
    // Two successive [1 2 1] diffusion steps. Constrain the stencil to
    // the selected slice, even where the plume reaches a tile edge.
    int local=vertical==0?p.x%56:p.y%56;
    vec4 v=texelFetch(mainTex,p,0)*6.;
    if(local>0)v+=texelFetch(mainTex,p-stepDir,0)*4.;
    if(local>1)v+=texelFetch(mainTex,p-2*stepDir,0);
    if(local<55)v+=texelFetch(mainTex,p+stepDir,0)*4.;
    if(local<54)v+=texelFetch(mainTex,p+2*stepDir,0);
    v*=.0625;
    if(vertical==1){
        v.a=clamp(v.a/(v.g+.00001),0.,1.);
        v.rgb=.25*sqrt(max(vec3(0.),v.rgb*vec3(1.,.5,.25)));
    }
    outColor=v;
}
