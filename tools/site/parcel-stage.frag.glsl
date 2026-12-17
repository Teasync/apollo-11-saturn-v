uniform sampler2D mainTex;
out vec4 outColor;
// Four hardware bilinear samples reproduce the C++ triangular filter
// in X and Y. Border texels are empty on both sides of every tile.
const vec2 scale=1./vec2(1292.,912.);
vec4 triangle(vec2 p){
    return .25*(textureLod(mainTex,p,0.)+textureLod(mainTex,p+vec2(scale.x,0.),0.)
        +textureLod(mainTex,p+vec2(0.,scale.y),0.)+textureLod(mainTex,p+scale,0.));
}
vec4 plane(int z,vec2 cell){
    if(z<0||z>=102)return vec4(0.);
    vec2 p=(cell+vec2(z%17,z/17)*76.)*scale;
    return triangle(p)+triangle(p+vec2(0.,.5));
}
void main(){
    ivec2 at=ivec2(gl_FragCoord.xy),tile=at/76;
    int z=tile.y*17+tile.x;
    if(z==101){outColor=vec4(0.);return;}
    vec2 cell=vec2(at-tile*76);
    // A point in layer z-1 contributes its second pair to layer z.
    // Gather that pair and apply the last [1 2 1] reconstruction.
    vec4 a=plane(z-1,cell),b=plane(z,cell);
    vec2 q=(plane(z-2,cell).ba+a.rg+2.*(a.ba+b.rg)+b.ba+plane(z+1,cell).rg)*.25;
    vec2 raw=sqrt(max(q,vec2(0.)))*(vec2(361.,510.)/32.);
    outColor=vec4(floor(raw+.5)/255.,0.,0.);
}
