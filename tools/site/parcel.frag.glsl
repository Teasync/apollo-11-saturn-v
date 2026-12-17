flat in vec2 spot;
flat in vec4 flux;
out vec4 outColor;
void main(){
    // Bilinear scatter into the four surrounding cells, independent of
    // the driver's point-coordinate origin. Additive half-float target.
    vec2 coverage=max(vec2(0.),vec2(1.)-abs(gl_FragCoord.xy-spot));
    outColor=flux*(coverage.x*coverage.y);
}
