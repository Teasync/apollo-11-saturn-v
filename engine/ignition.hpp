#pragma once
// Decode the brief, high-resolution layer over the launch platform.
// The upper rows of each XY slice form a second lattice at half
// resolution for backward and forward advection in the shader.
namespace Ignition {
using namespace Renderer;
constexpr int W=128,H=80,D=128,P=H+H/2;
constexpr int plane=W*P;
alignas(16) static u8 volume[plane*D*4];
static int shape[]={W,H,D,P};
static float reservoir[W*H];
static F4 sources[4];
// First spatial moments of the emitting mixture, in the same coordinates
// as the nozzle assembly. Group the luminous cells by nearest outer bell.
// The shader convolves these moments with the hardware BRDF.
inline void moments(){
    float x0[4]={},y0[4]={},z0[4]={},light[4]={};
    for(int z=0;z<D;z++)for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        auto *q=volume+(x+W*y+plane*z)*4;
        if(q[0]<11||q[1]<68)continue;
        int a=2*x+1-W,b=2*z+1-D;
        int k=__builtin_abs(a)>__builtin_abs(b)?(a>=0?0:2):(b>=0?1:3);
        float m=q[0]*(1.f/255.f);
        float emit=SteamLight::step(73.f,188.f,q[1]);
        float power=m*m*emit*emit*emit;
        light[k]+=power;
        x0[k]+=a*power;y0[k]+=(2*y+1-28)*power;z0[k]+=b*power;
    }
    for(int k=0;k<4;k++){
        float s=.109375f/(light[k]+.0001f);
        sources[k].set(x0[k]*s,y0[k]*s,z0[k]*s,light[k]*.235f);
    }
}
inline void lightPass(int sign){
    for(int i=0;i<W*H;i++)reservoir[i]=0.f;
    for(int j=0;j<D;j++){
        int z=sign==1?j:D-1-j;
        float line[W]={};
        for(int y=0;y<H;y++){
            u8 *src=volume+4*(z*plane+(sign==1?y:H-1-y)*W);
            float carry=0;
            for(int x=0;x<W;x++){
                u8* a=src+4*(sign==1?x:W-1-x);
                float& last=reservoir[x+W*y];
                float along=(carry+line[x]+last)*(1.f/3.f);
                float density=a[0]*(1.f/255.f);
                float emit=SteamLight::step(.284f,.871f,a[1]*(1.f/255.f));
                float diffuse=along*.941f*(1.f-.734f*density);
                float sum=diffuse+emit*emit*density;
                float fill=SteamLight::limit(.5f*(along+sum));
                a[3]+=u8(127.f*fill+.5f);
                last=line[x]=carry=sum;
            }
        }
    }
}
inline u8 *unpack(int n){
    if(n<=0||n>Deflector::capacity)__builtin_trap();
    u8 *p=Deflector::packed,*end=p+n;
    // A normal recording starts with a row index in [0,W]. The web
    // package also carries the precomputed, camera-independent light
    // pass. The volume and flow channels are identical in both layouts.
    u8 *limit=end;
    bool lit=*p==255;
    if(lit){
        if(n<72||p[1]!='L'||p[2]!='T'||p[3]!=1)__builtin_trap();
        u32 bytes;
        __builtin_memcpy(&bytes,p+4,4);
        if(bytes>u32(n-72))__builtin_trap();
        p+=8;
        end=p+bytes;
    }
    __builtin_memset(volume,0,sizeof(volume));
    for(int field=0;field<2;field++){
        const int w=W>>field,h=H>>field,d=D>>field;
        for(int z=0;z<d;z++)for(int y=0;y<h;y++){
            u8 *row=volume+4*(z*plane+(y+field*H)*W);
            if(field)__builtin_memset(row,128,4*w);
            if(p>=end)__builtin_trap();
            int a=*p++;if(a==w)continue;
            if(p>=end)__builtin_trap();
            int b=*p++;
            if(b<a||b>=w||3*(b-a+1)>end-p)__builtin_trap();
            for(int c=0;c<3;c++){
                int maximum=field?62:c==0?63:c==1?127:31;
                float factor=255.f/maximum;
                u8 delta=0;
                for(int x=a;x<=b;x++){
                    delta+=*p++;
                    if(delta>maximum)__builtin_trap();
                    row[4*x+c]=u8(delta*factor+.5f);
                }
            }
        }
    }
    if(p!=end)__builtin_trap();
    if(lit){
        static_assert(sizeof(sources)==64);
        __builtin_memcpy(sources,p,sizeof(sources));
        p+=sizeof(sources);
        for(int z=0;z<D;z++)for(int y=0;y<H;y++){
            if(p>=limit)__builtin_trap();
            int a=*p++;
            if(a==W)continue;
            if(p>=limit)__builtin_trap();
            int b=*p++;
            if(b<a||b>=W||b-a+1>limit-p)__builtin_trap();
            u8 *row=volume+4*(z*plane+y*W);
            u8 last=0;
            for(int x=a;x<=b;x++){
                last+=*p++;
                row[4*x+3]=last;
            }
        }
        if(p!=limit)__builtin_trap();
    }else{
        lightPass(1);lightPass(-1);moments();
    }
    return volume;
}
}

