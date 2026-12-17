#pragma once
#include "renderer.hpp"
#include "smoke_format.hpp"
#include "steam_light.hpp"

// Decoder for the time slices of the 3D fluid solve in tools/flow. Hot gas
// and velocities are sampled at half resolution. Lighting is reconstructed
// once at each crossing of a stored slice. No frame history is required.
namespace Deflector {
using namespace Renderer;
constexpr int W=PadVolume::width,H=PadVolume::height,D=PadVolume::depth,N=W*H*D;
constexpr int capacity=PadVolume::capacity;
constexpr float pitch=PadVolume::pitch;
static int shape[]={W,H,D,capacity};
alignas(16) static u8 packed[capacity];
alignas(16) static u8 scatter[N*4];
alignas(16) static u8 flow[N/8*4];
static u8 products[N/8];
static F4 bounds[2];
// Include the travel to a bracketing key, the largest eddy offset and
// trilinear interpolation in the support for empty-space skips. Early
// expansion puts substantially more cells between the same two points.
constexpr int B=PadVolume::group,BX=16,BY=8,BZ=21;
static_assert((BX-1)*B>=W&&BY*B>=H&&BZ*B>=D);
static u8 support[BX*BY*BZ];
// Suppress grid-scale filaments in the optically active tracer. A compact,
// separable reconstruction in physical units precedes both light solves.
// Use the not-yet-populated light channels for the two intermediate
// images. Do not diffuse transport velocities, heat or fuel.
inline void mixAerosol(int& left,int& right,int& top,int& back,int& front){
    if(left>right)return;
    constexpr int r=2*PadVolume::scale;
    int l=SteamLight::hi(r,left-r),h=SteamLight::lo(W-r-1,right+r);
    int z0=SteamLight::hi(r,back-r),z1=SteamLight::lo(D-r-1,front+r);
    int y1=SteamLight::lo(H-r-2,top+r);
    auto filter=[](const u8 *source,int stride){
        int a=source[-stride]+source[stride],b=source[-2*stride]+source[2*stride];
        if constexpr(PadVolume::scale==1)return (6*source[0]+4*a+b+8)/16;
        int c=source[-3*stride]+source[3*stride],d=source[-4*stride]+source[4*stride];
        return (20*source[0]+16*a+10*b+4*c+d+41)/82;
    };
    for(int z=z0;z<=z1;z++)for(int y=0;y<=y1;y++){
        auto line=scatter+4*W*(y+H*z);
        for(int x=l;x<=h;x++)line[x*4+2]=u8(filter(line+x*4,4));
    }
    for(int z=z0;z<=z1;z++)for(int y=0;y<=y1;y++){
        auto line=scatter+4*W*(y+H*z);
        for(int x=l;x<=h;x++){
            auto p=line+x*4;
            p[3]=y>=r&&y<=y1-r?u8(filter(p+2,4*W)):p[2];
        }
    }
    // Alpha is zero in the surrounding vacuum. Keep all lines intact
    // until the final (depth) pass has used its entire stencil.
    for(int z=z0;z<=z1;z++)for(int y=0;y<=y1;y++){
        auto line=scatter+4*W*(y+H*z);
        for(int x=l;x<=h;x++){
            auto p=line+x*4;
            int avg=filter(p+3,4*W*H);
            p[0]=u8((10*int(p[0])+6*avg+8)/16);
            p[2]=255;
            if(z>=z0+r)p[3-4*W*H*r]=0;
        }
    }
    for(int z=SteamLight::hi(z0,z1-r+1);z<=z1;z++)for(int y=0;y<=y1;y++)
        for(int x=l;x<=h;x++)scatter[4*(x+W*(y+H*z))+3]=0;
    left=SteamLight::lo(left,l);right=SteamLight::hi(right,h);
    back=SteamLight::lo(back,z0);front=SteamLight::hi(front,z1);
    top=SteamLight::hi(top,y1);
}
inline void setBounds(float cell,int padding,int left,int right,int top,int back,int front,int margin){
    bounds[0].set(mn(left,W/2)-padding,0.,mn(back,D/2)-padding,160.f/cell);
    bounds[1].set(mx(right,W/2)+padding+1,top+padding+1,mx(front,D/2)+mx(padding,margin)+1,114.f/cell);
}
// During venting several consecutive keys are completely dry. Only the
// extent of the moving grid changes. The texture data can stay resident.
inline void dryBox(double time){
    const float cell=pitch*float(PadVolume::size(time));
    V sun=sunAt(time,pad);
    float slope=float(sun.y/sun.x),side=float(-sun.z/sun.x);
    setBounds(cell,int(32.f/cell)+2,W,0,0,D,0,6+int(side/slope));
}
inline u8* unpack(int length,double time){
    if(length<1||length>capacity)__builtin_trap();
    auto* p=packed;
    const auto *end=p+length;
    int left=W,right=0,back=D,front=0,top=0;
    const float cell=pitch*float(PadVolume::size(time));
    const int padding=int(32.f/cell)+2;
    const int dilation=(padding+B-1)/B;
    // Each run stores a start index, inclusive end and the first
    // differences of the square root of density.
    __builtin_memset(support,0,sizeof(support));
    constexpr u32 vacuum=0x00ffff00u;
    for(int i=0;i<N;i++)__builtin_memcpy(&scatter[i*4],&vacuum,4);
    auto coordinate=[&](){
        if(p>=end)__builtin_trap();
        int x=*p++;
        if constexpr(W>255){
            if(p>=end)__builtin_trap();
            x+=int(*p++)<<8;
        }
        return x;
    };
    for(int z=0;z<D;z++)for(int y=0;y<H;y++){
        int a=coordinate();if(a==W)continue;
        int b=coordinate();u8 d=0;
        if(b<a||b>=W||end-p<b+1-a)__builtin_trap();
        if(a<left)left=a;if(b>right)right=b;
        if(z<back)back=z;if(z>front)front=z;
        if(y>top)top=y;
        int lo=SteamLight::hi(0,a/B-dilation),hi=SteamLight::lo(BX-1,b/B+dilation);
        for(int j=z/B-dilation;j<=z/B+dilation;j++)if(j>=0&&j<BZ){
            for(int h=y/B-dilation;h<=y/B+dilation;h++)if(h>=0&&h<BY){
                int base=(j*BY+h)*BX;
                for(int l=lo;l<=hi;l++)support[base+l]=255;
            }
        }
        int k=4*W*(z*H+y);
        for(int x=a;x<=b;x++){
            d+=*p++;
            scatter[k+4*x]=u8(d*d*(255.f/(63.f*63.f))+.5f);
        }
    }
    constexpr u32 calm=0x00808080u;
    for(int i=0;i<N/8;i++)__builtin_memcpy(&flow[i*4],&calm,4);
    __builtin_memset(products,0,N/8);
    for(int i=0;i<H*D/4;i++){
        if(p>=end)__builtin_trap();
        int a=*p++;if(a==W/2)continue;
        if(p>=end)__builtin_trap();
        int b=*p++;
        if(b<a||b>=W/2||end-p<5*(b+1-a))__builtin_trap();
        for(int c=0;c<4;c++){
            u8 d=0;int k=2*W*i+c;
            for(int x=a;x<=b;x++){
                d+=*p++;
                flow[k+4*x]=u8(d*(255.f/63.f)+.5f);
            }
        }
        u8 add=0;
        for(int x=a;x<=b;x++){
            add+=*p++;
            products[x+i*W/2]=u8(add*(255.f/31.f)+.5f);
        }
    }
    if(p!=end)__builtin_trap();
    mixAerosol(left,right,top,back,front);
    // Directional optical depth to the sun and vertical escape to sky.
    // Diffuse sunlight and the thermal band follow the velocity grid below.
    V sun=sunAt(time,pad);
    float slope=float(sun.y/sun.x);
    float side=float(-sun.z/sun.x);
    // The long beam sees the mean attenuation of the sub-cell folds.
    // Tabulate the camera's extinction response at three log loadings.
    // Use the slanted path length through a voxel, then Beer-Lambert.
    float solar[256],zenith[256];
    for(int i=0;i<256;i++){
        float d=i*(2.f/255.f);
        auto scatterAt=[&](float m){
            return SteamLight::step(.018f,.132f,m)*(1.f-float(exp(-5.31f*m)));
        };
        float water=.225f*scatterAt(.46f*d)+.583f*scatterAt(d)+.192f*scatterAt(2.18f*d);
        float sigma=.061f*d+.304f*water;
        solar[i]=float(exp(-sigma*cell/sun.x));
        zenith[i]=float(exp(-(.029f*d+.082f*water)*cell));
    }
    // Preserve the transverse offset of the solar beam. The receivers
    // on the plain can lie several hundred metres behind the steam.
    if(back<=front&&(back<1||right>=W-1||top>=H-1))__builtin_trap();
    int margin=6+int(side*(top+1)/slope);
    for(int z=back;z<=front+margin&&z<D;z++){
        for(int y=top;y>=0;y--){
            int row=4*W*(y+z*H);
            float incoming=255.f;
            for(int x=right;x>=0;x--){
                int j=row+x*4;
                int d=scatter[j];
                float sky=scatter[j+4*W+2];
                incoming+=(scatter[j+4*W+5]-incoming)*slope;
                float outer=scatter[j-4*W*H+5];
                outer+=slope*(scatter[j-4*W*(H-1)+5]-outer);
                incoming+=side*(outer-incoming);
                incoming*=solar[d];sky*=zenith[d];
                scatter[j+1]=u8(.5f+incoming);
                scatter[j+2]=u8(.5f+sky);
            }
        }
    }
    SteamLight::solve(time,cell,scatter,flow,products,left,right,top,back,front);
    // In addition to the ray box, send the light-transport margins in
    // voxels. These grow on the finer launch grid, independently of smoke.
    setBounds(cell,padding,left,right,top,back,front,margin);
    return scatter;
}
inline void frameBox(){
    double after=mx(.0,scene.t-19.);
    double cell=pitch*PadVolume::size(scene.t);
    frame[20].w=after>0.?0.f:float(PadVolume::rate(scene.t));
    V shift=(sounding(125.).wind+Y*2.36)*after;
    V origin=V{-W*.5*cell,-24.5,-D*.5*cell}+shift;
    frame[25].set(origin,cell);
    frame[26].set(W*cell,H*cell,D*cell,1.);
}
} // namespace Deflector
