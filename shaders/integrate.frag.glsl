// Linear-light exposure integral. The renderer drives a set of subframes
// with separate geometry, lighting, velocities and shutter positions.
in vec2 uv;
out vec4 outColor;
uniform sampler2D mainTex;
uniform float flux;
void main(){
    outColor=texelFetch(mainTex,ivec2(gl_FragCoord.xy),0)*flux;
}

