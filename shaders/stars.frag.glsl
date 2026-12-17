in vec3 colour;
out vec4 outColor;
void main(){
    vec2 p=2.*gl_PointCoord-1.;
    float r2=dot(p,p);
    float psf=exp(-5.91*r2)+.047*exp(-2.68*r2);
    outColor=vec4(psf*colour,0.);
}
