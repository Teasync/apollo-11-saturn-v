out vec3 direction;
void main(){
    vec2 q=vec2(float(gl_VertexID&1),float(gl_VertexID>>1))*2.-1.;
    vec3 x=normalize(cross(MOON,abs(dot(MOON,ZENITH))>.96?NORTH:ZENITH));
    if(abs(dot(MOON,NORTH))>.999)x=normalize(cross(MOON,RIGHT));
    vec3 y=cross(x,MOON);
    direction=MOON+(q.x*x+q.y*y)*LUNAR_RADIUS*1.36;
    gl_Position=project(direction);
    gl_Position.z=-gl_Position.w;
}
