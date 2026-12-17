in vec2 uv;
out vec4 outColor;
uniform sampler2D mainTex;
uniform sampler2D nextTex;
uniform int mode;
void main(){
    vec2 t=1./vec2(textureSize(mainTex,0));
    vec3 c=vec3(0.);
    if(mode<2){
        vec3 a=texture(mainTex,uv+t*vec2(-1,-1)).rgb;
        vec3 b=texture(mainTex,uv+t*vec2(-1, 1)).rgb;
        vec3 d=texture(mainTex,uv+t*vec2( 1,-1)).rgb;
        vec3 e=texture(mainTex,uv+t*vec2( 1, 1)).rgb;
        c=.125*(a+b+d+e)+texture(mainTex,uv).rgb*.5;
        if(mode==0)c=min(c,vec3(32.));
    }else{
        c=texture(mainTex,uv).rgb*4.;
        for(int i=0;i<4;i++){
            vec2 s=mix(vec2(1,0),vec2(0,1),float(i%2))*float(i<2?-1:1);
            c+=texture(mainTex,uv+t*s*1.3).rgb*2.;
            c+=texture(mainTex,uv+t*(s+s.yx*vec2(-1,1))*1.3).rgb;
        }
        c*=.0625;
        c=mix(texture(nextTex,uv).rgb,c,.812);
    }
    outColor=vec4(c,1.);
}
