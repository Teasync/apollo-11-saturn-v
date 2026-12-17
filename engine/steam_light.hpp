#pragma once
#include "flight.hpp"
#include "smoke_format.hpp"

// Short characteristics on the fluid velocity grid. Two independent
// radiance fields carry incandescent products and scattered sunlight.
// The pressure flow and this solve use the same moving coordinates.
namespace SteamLight {
using namespace Flight;
constexpr int W=PadVolume::width/2,H=PadVolume::height/2,D=PadVolume::depth/2;
constexpr int plane=W*H;
struct Light{
    float fire=0,sky=0;
    Light operator+(Light b)const{return {fire+b.fire,sky+b.sky};}
    Light operator-(Light b)const{return {fire-b.fire,sky-b.sky};}
    Light operator*(float s)const{return {fire*s,sky*s};}
};
struct Node{
    float interaction,albedo;
    Light injection,source;
};
static Node media[plane*D];
static Light mean[plane*D];
static Light slice[plane],row[W];
inline float limit(float x){return x<0.f?0.f:x>1.f?1.f:x;}
inline float step(float a,float b,float x){
    float t=limit((x-a)/(b-a));
    return t*t*(3-2*t);
}
inline int lo(int a,int b){return a<b?a:b;}
inline int hi(int a,int b){return a>b?a:b;}
struct Region{int x0,x1,y1,z0,z1;};
// Opposite rays have identical weights. Linear upwind interpolation on
// the three inflow faces avoids the diagonal striping of long point rays.
inline void propagate(Region r,int dx,int dy,int dz){
    int xa=dx>0?r.x0:r.x1-1,xb=dx>0?r.x1:r.x0-1;
    int ya=dy>0?0:r.y1-1,yb=dy>0?r.y1:-1;
    int za=dz>0?r.z0:r.z1-1,zb=dz>0?r.z1:r.z0-1;
    for(int i=0;i<plane;i++)slice[i]={};
    for(int z=za;z!=zb;z+=dz){
        for(int x=r.x0;x<r.x1;x++)row[x]={};
        for(int y=ya;y!=yb;y+=dy){
            Light beam{};
            int line=y*W;
            for(int x=xa;x!=xb;x+=dx){
                int j=x+line,k=j+z*plane;
                const auto &m=media[k];
                Light incident=(beam+row[x]+slice[j])*(1.f/3.f);
                beam=incident+(m.source-incident)*m.interaction;
                mean[k]=mean[k]+(incident+beam)*.0625f;
                row[x]=slice[j]=beam;
            }
        }
    }
}
inline void solve(double time,float cell,u8 *image,const u8 *velocity,const u8 *fuel,
                  int left,int right,int top,int back,int front){
    if(left>right)return;
    const float dx=cell*2.f;
    // Leave a margin beyond the plume to receive light on the apron.
    int a=int(112.f/dx),b=int(158.f/dx);
    Region r{hi(0,lo(left/2-2,W/2-a)),lo(W,hi(right/2+4,W/2+a)),
             lo(H,hi(top/2+4,b)),hi(0,lo(back/2-2,D/2-b)),lo(D,hi(front/2+4,D/2+b))};
    const float h=float(path(time).p.y-pad.y);
    float power=float(throttle(time).f1)*step(318.f,92.f,h);
    const float reach=step(214.f,6.f,h)*power;
    // Direct source terms. The incident beam has already been marched
    // on the denser extinction grid. Above the deck, integrate the optically
    // thick jet core over the cell footprint. Below it the emitting
    // mixture is located by the transported temperature and carbon tracers.
    for(int z=r.z0;z<r.z1;z++)for(int y=0;y<r.y1;y++){
        int base=y*W+z*plane;
        float pz=(z+.5f-D*.5f)*dx,py=(y+.5f)*dx-24.5f;
        float az=__builtin_fabsf(pz);
        float down=h-py;
        float jet=power*step(-2.f,5.f,down)*step(-14.f,-4.f,py);
        float radius=6.27f+.078f*clamp(down,0.,95.);
        for(int x=r.x0;x<r.x1;x++){
            int k=x+base;
            int i=2*x+4*y*W+8*z*plane;
            float px=(x+.5f-W*.5f)*dx,ax=__builtin_fabsf(px);
            int density=0,solar=0;
            for(int a=0;a<8;a++){
                int j=(i+(a&1)+(a&2)*W+(a&4)*plane)*4;
                density+=image[j];solar+=image[j+1];
            }
            float d=density*(2.f/(8*255));
            float sun=solar*(1.f/(8*255));
            float heat=velocity[k*4+3]*(1.f/255);
            float tracer=fuel[k]*(1.f/255);
            float rad=__builtin_sqrtf(px*px+pz*pz);
            float fire=jet*step(radius+dx*.59f,radius-dx*.59f,rad);
            float deck=step(21.f,18.f,ax)*step(14.f,11.f,pz)*step(-37.f,-34.f,pz)
                *step(-9.4f,-6.f,py)*step(1.6f,-1.6f,py)*step(6.64f,10.6f,rad);
            float core=step(6.2f,2.9f,rad)*step(1.f,7.f,-down)*step(87.f,66.f,-down);
            float tunnel=step(-6.f,-11.f,py)*step(11.f,7.f,ax)*step(107.f,46.f,az);
            float active=tracer*tracer*heat*heat*step(.018f,.44f,d);
            // Transport cross section of the forward-scattering droplets.
            // Carbon-rich pockets preferentially absorb incident light.
            float droplet=step(.012f,.316f,d)*(.073f+.058f*limit(d));
            float soot=limit(.163f+.746f*tracer+.202f*heat);
            float single=.989f-soot*.413f;
            float g=.675f-.239f*soot;
            float diffuse=droplet*single*(1.f-g);
            float hot=fire*.346f+tunnel*active*.238f;
            float ground=step(-10.6f,-12.8f,py)*step(7.8f,9.9f,ax)*step(107.f,68.f,az)*step(94.f,63.f,ax);
            float road=step(39.f,43.f,pz)*step(108.f,71.f,pz)*step(12.f,8.f,ax)*step(3.f,.56f,__builtin_fabsf(py+12.1f));
            float block=1.16f*limit(core+ground+road+deck);
            float total=droplet*(1.f-g*single)+hot+block+.0000001f;
            float albedo=diffuse/total;
            float exhaust=fire*.346f*79.f*step(205.f,61.f,down)
                         +active*(19.f*tunnel+.621f*step(152.f,38.f,az))*reach;
            float incoming=albedo*sun*.526f;
            Light source{exhaust/total,incoming};
            float tau=dx*total*.577350269f;
            float q=1.f/(1.f+tau*.5f);
            media[k]={1.f-q*q,albedo,source,source};
            mean[k]={};
        }
    }
    for(int order=0;order<4;order++){
        for(int ray=0;ray<8;ray++)
            propagate(r,ray&1?1:-1,ray&2?1:-1,ray&4?1:-1);
        for(int z=r.z0;z<r.z1;z++)for(int y=0;y<r.y1;y++){
            int base=y*W+z*plane;
            for(int x=r.x0;x<r.x1;x++){
                int k=base+x;
                auto &m=media[k];
                if(order<3){
                    m.source=m.injection+mean[k]*m.albedo;
                    mean[k]={};
                }else{
                    int dist=lo(lo(x-r.x0,r.x1-x-1),lo(r.y1-y-1,lo(z-r.z0,r.z1-z-1)));
                    float fade=limit(.36f*dist);
                    float fire=mean[k].fire*fade;
                    mean[k]={__builtin_sqrtf(limit(fire/(1.f+fire))),limit(mean[k].sky*2.f)*fade};
                }
            }
        }
    }
    // Interpolate continuous fields back to the extinction grid. The film
    // brightness is companded for the 8-bit 3D texture, decoded in GLSL.
    for(int z=r.z0;z<r.z1-1;z++)for(int y=0;y<r.y1-1;y++){
        for(int x=r.x0;x<r.x1-1;x++){
            int k=x+y*W+z*plane;
            int i=2*x+1+(2*y+1)*2*W+(2*z+1)*4*plane;
            for(int dz=0;dz<=1;dz++){
                float f=dz?.75f:.25f;
                auto pair=[&](int n){return mean[n]*(1.f-f)+mean[n+plane]*f;};
                Light a=pair(k),b=pair(k+1),c=pair(k+W),d=pair(k+W+1);
                for(int dy=0;dy<=1;dy++){
                    float g=dy?.75f:.25f;
                    Light l=a*(1.f-g)+c*g,r=b*(1.f-g)+d*g;
                    for(int j=0;j<=1;j++){
                        Light L=l*(j?.25f:.75f)+r*(j?.75f:.25f);
                        int at=(i+dy*2*W+dz*4*plane+j)*4;
                        image[at+3]=u8(.5f+255.f*limit(L.fire));
                        float up=image[at+2]*(1.f/255);
                        image[at+2]=u8(.5f+255.f*limit(up*.808f+L.sky*.614f));
                    }
                }
            }
        }
    }
}
} // namespace SteamLight
