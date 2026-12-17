out vec2 uv;
void main(){
    uv=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    // The sky is drawn against the reverse-Z clear value after opaque geometry.
    gl_Position=vec4(uv*2.-1.,-1.,1.);
}
