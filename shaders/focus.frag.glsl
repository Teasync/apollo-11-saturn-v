// Small spot meter in the central part of the negative. Return reciprocal
// range relative to the camera aim point, retaining precision at any scale.
in vec2 uv;
out vec4 outColor;
uniform sampler2D depthTex;
void main(){
    vec2 point=.5+(uv-.5)*vec2(.448/ASPECT,.384);
    point=clamp(point,vec2(.011),vec2(.989));
    float ratio=frame[14].w*textureLod(depthTex,point,0.).r/NEAR;
    outColor=vec4(clamp(ratio,.0,16.),.0,.0,1.);
}
