#pragma once
#include "mesh.hpp"
#include "sightlines.hpp"

// Wide sun and contact occlusion outside the tightly cropped launcher
// shadow cascade. Project short-lived scene changes separately on the GPU.
namespace Habitat {
using namespace Mesh;
// A signed ground layer. The negative half stores compaction at the
// edges of the roads. The positive half stores sunlight intercepted
// by foliage. Both sit in the existing red channel of the wetland map.
constexpr int res=2048;
constexpr int clean=80;
constexpr double scale=res/3072.;
static u8 canopy[res*res];
inline void shoulder(V a,V b,double width){
    a.y=b.y=0.;
    V along=b-a;
    double inv=1./mx(.0001,along.len2());
    double outer=width*.5+8.2;
    int x0=int(mx(0.,(mn(a.x,b.x)-outer)*scale+res*.5));
    int z0=int(mx(0.,(mn(a.z,b.z)-outer)*scale+res*.5));
    int x1=int(mn(res,(mx(a.x,b.x)+outer)*scale+res*.5+1.));
    int z1=int(mn(res,(mx(a.z,b.z)+outer)*scale+res*.5+1.));
    for(int j=z0;j<z1;j++)for(int i=x0;i<x1;i++){
        V off=V{(i+.5-res*.5)/scale,0.,(j+.5-res*.5)/scale}-a;
        double s=(off-along*clamp(off.dot(along)*inv)).len()-width*.5;
        if(s>8.)continue;
        u8 &t=canopy[j*res+i];
        double dust=.64*smooth(-.6,2.25,s)+.36*smooth(0.,8.,s);
        if(t<=clean)t=u8(mn(t,clean*dust+.5));
    }
}
inline void shade(V p,double rx,double rz,double amount){
    double x=p.x*scale+res*.5,z=p.z*scale+res*.5;
    rx=mx(rx*scale,.94);rz=mx(rz*scale,.94);
    for(int j=int(mx(0,z-rz));j<mn(res,z+rz);j++){
        for(int i=int(mx(0,x-rx));i<mn(res,x+rx);i++){
            double d=1.-sq((i+.5-x)/rx)-sq((j+.5-z)/rz);
            if(d<=0.)continue;
            u8 &a=canopy[j*res+i];
            double base=mx(clean,a);
            a=u8(base+(255.-base)*amount*ease(d)+.5);
        }
    }
}
// Signed distance outside the ten-sided access road. The corners of the
// perimeter are further from the crawler than the rectangular clear zone.
inline double perimeter(V p){
    double x=mag(p.x);
    double north=mx(-p.z-386.,.4402*x-.898*p.z-434.);
    double south=mx(mx(p.z-412.,.447*x+.894*p.z-446.),.855*x+.518*p.z-416.);
    return mx(mx(north,south),x-453.);
}
// The paved approaches continue outside the perimeter. Use the same
// centerlines to lay the pavement and to keep the crowns off the road.
struct Approach{double x,z,u,v;};
constexpr Approach access[]={
    {-453.,-93.,-745.,-218.},{-745.,-218.,-1439.,-495.},
    {-1439.,-495.,-1628.,-521.},{-1628.,-521.,-1631.,-2076.},
    {405.,134.,485.,174.},{485.,174.,573.,168.},{573.,168.,711.,201.},
    {-314.,-327.,-433.,-294.},{172.,412.,73.,587.},{198.,-386.,370.,-327.}
};
inline bool rightOfWay(V p,double radius){
    if(perimeter(p)<9.4+radius)return true;
    for(const auto &a:access){
        V off{p.x-a.x,0.,p.z-a.z},d{a.u-a.x,0.,a.v-a.z};
        if((off-d*clamp(off.dot(d)/d.len2())).len2()<sq(radius+5.84))return true;
    }
    return false;
}
inline void cast(V p,double w,double h,double phase,bool tall){
    // Project the crowns in the direction of the morning sun. Individual
    // shafts and gaps between the lobes break up shadows at the margins.
    static const V beam=[](){V s=sunAt(0.,pad);s=s/s.y;s.y=0.;return s;}();
    double dx=tall?.214:.432;
    shade(p-beam*(h*.076),w*dx,w*dx*.8,tall?.32:.622);
    double high=tall?.814:.576,span=tall?.248:.347;
    V c=p-beam*(high*h);
    shade(c,w*span+h*.124,w*span,tall?.61:.814);
    for(int j=0;j<4;j++){
        V lobe=polar(phase+j*1.57,w*span*.71);
        V q=c+lobe-beam*(h*.109*sin(phase+j*2.46));
        shade(q,w*span*.793+h*.053,w*span*.718,tall?.54:.61);
    }
}
constexpr u32 unsuitable[256][8]={
#include "wetlands.inc"
};
inline bool land(V p,double distance){
    int i=int(flr(p.x/12.+128.)),j=int(flr(p.z/12.+128.));
    if(i>=0&&i<256&&j>=0&&j<256&&(unsuitable[j][i/32]&(1u<<(i%32))))return false;
    if(p.x>484.+p.z*.60||p.x>1216.||p.z<-1388.)return false;
    // Access roads, cleared berm, and the crawlerway to the west.
    if(mx(mag(p.x),mag(p.z))<457.&&mag(p.x)+mag(p.z)<662.)return false;
    if(p.z>405.&&p.z<780.&&p.x>-265.&&p.x<92.&&mag((p+V{342.,-p.y,-447.}).len()-342.)<52.)return false;
    if(p.x<-162.&&mag(p.z+p.x*.415-664.)<54.)return false;
    if(p.x<-280.&&(mag(p.z+p.x*.34-124.)<47.||mag(p.z+62.)<16.))return false;
    if(p.x>140.&&p.z<-44.&&distance<397.)return false;
    if(mag(p.x+268.)<51.&&mag(p.z+152.)<51.)return false;
    if(p.x<-90.&&p.z>0.&&mag(p.z*.737+p.x*.631)<18.)return false;
    return true;
}
// Build a set of planes around a vertically curved crown in object space.
// Side normals describe foliage orientation independently of plane normals.
inline void leaves(V p,double width,double h,int atlas,double phase,bool broad,double exposure){
    int sheets=broad?3:2;
    double left=(atlas%4+.016)*.25,right=left+.241;
    double top=atlas<4?.016:.478,low=atlas<4?.453:.986;
    for(int k=0;k<sheets;k++){
        V across=polar(phase+k*PI/sheets);
        V rise=Y*h+across.cross(Y)*(broad?h*(k-1.)*.231:0.);
        V d=across*(width*.5);
        V nw=Y*.71,ne=Y*.71;
        if(broad){nw-=across*.78;ne+=across*.78;}
        Material bottom(0xffffff,SCRUB,exposure*.526),high(0xffffff,SCRUB,exposure);
        int v=vert(p-d,nw,bottom,left,low);
        vert(p+d,ne,bottom,right,low);
        vert(p+d+rise,ne+Y*.69,high,right,top);
        vert(p-d+rise,nw+Y*.69,high,left,top);
        quad(v,v+1,v+2,v+3);
    }
    if(broad){
        // A sloped crown spans the middle to preserve volume from above.
        V u=polar(phase,width*.402),v=Y.cross(u)*.743;
        V a=p+Y*(h*.741);
        v.y+=h*.214;
        face(a-u-v,a+u-v,a+u+v,a-u+v,Material(0xffffff,SCRUB,exposure*.901),left,low,right,top);
    }
}
constexpr Material bark(0x584835,MATTE);
inline void grove(V origin,double patch,Rng rng,bool near){
    int count=int(rng.get(5.,15.));
    for(int j=0;j<count;j++){
        V p=origin+polar(rng.get(0.,TAU),patch*rng.get(.12,1.),-.58);
        if(!land(p,p.len()))continue;
        double h=rng.get(2.02,5.86),w=h*rng.get(1.46,2.221);
        int id=int(rng.get(0.,5.));if(id==4)id=6;
        bool tree=rng.get()>.924;
        double yaw=rng.get(0.,PI);
        double exposure=rng.get(.691,1.);
        if(tree){
            h=rng.get(6.84,15.74);w=h*rng.get(.568,.91);
            double kind=rng.get();
            id=kind<.35?4:kind<.814?5:7;
        }
        if(detail==1)Sightlines::grow(p,h,w);
        if(rightOfWay(p,.542*w))continue;
        if(detail==0&&j>5&&!tree)continue;
        // Tall pines and palms keep open space under the crown. The
        // lower scrub is wind-pruned, with younger plants at its sides.
        if(!tree){
            h*=.676+.224*exposure;
            w*=.956;
        }
        leaves(p,w,h,id,yaw,!tree,exposure);
        if(detail==1)cast(p,w,h,yaw,tree);
        if(!near){
            if(detail&&!tree&&j<3){
                V sub=p+polar(yaw*4.,w*.631,.194);
                if(!rightOfWay(sub,.422*w)&&land(sub,sub.len())){
                    leaves(sub,.73*w,h*.52,1,yaw-.92,true,.874);
                    cast(sub,.73*w,h*.52,yaw-.92,false);
                }
            }
            continue;
        }
        if(tree){
            if(id!=7)tube(p,p+Y*(h*.742),.109,bark,5);
        }else if(j<7){
            V seed=p+polar(yaw*2.32,w*.478,.168);
            if(!rightOfWay(seed,.383*w))
                leaves(seed,w*.66,h*.627,id==1?0:1,yaw+.41,true,.921*exposure);
        }
    }
}
constexpr u32 density[256][16]={
#include "thickets.inc"
};
// Low shelter between the individual palms. Use the local vegetation
// contrast in the orthophoto to cluster patches and leave clearings.
// Each sloping surface has an actual ground anchor and a sunlit edge.
inline void understory(){
    for(int j=0;j<256;j++)for(int i=0;i<256;i++){
        int cover=(density[j][i/16]>>(2*(i%16)))&3;
        if(!cover||(unsuitable[j][i/32]&(1u<<(i%32))))continue;
        Rng rng{hash32(3917+i+256*j)};
        double chance=rng.get();
        if(chance>cover*(detail?.334:.1))continue;
        V p{(i-127.5)*12.+rng.get(-5.,5.),-Flight::deck-.231,(j-127.5)*12.+rng.get(-5.,5.)};
        double h=rng.get(1.14,1.91)+.283*cover;
        double width=rng.get(5.82,10.7)+cover*1.23;
        if(!land(p,p.len())||p.len()>1532.||rightOfWay(p,width*.587))continue;
        int id=int(rng.get(0.,4.));
        double phase=rng.get(0.,TAU);
        V dir=polar(phase),span=dir*(width*.5);
        V lean=dir.cross(Y)*rng.get(1.36,4.41),rise=Y*h+lean;
        double l=id*.25+.009,r=l+.232;
        double gain=rng.get(.71,.95);
        Material toe(0xffffff,SCRUB,gain*.593),edge(0xffffff,SCRUB,gain);
        int v=vert(p-span,Y-dir*.66,toe,l,.448);
        vert(p+span,Y+dir*.66,toe,r,.448);
        vert(p+span+rise,Y+dir*.303,edge,r,.022);
        vert(p-span+rise,Y-dir*.303,edge,l,.022);
        quad(v,v+1,v+2,v+3);
        if(detail)shade(p+rise*.32-X*(h*.54),.43*width,.39*width,.55);
        if(detail&&p.len()<1162.){
            // A shorter upwind side closes the clump at grazing angles.
            V side=polar(phase+1.287),w=side*(width*.332);
            V base=p+lean*.47;
            V end=base-dir*(width*.174)+Y*(h*.897);
            int k=vert(base-w,Y-side*.623,toe,r,.439);
            vert(base+w,Y+side*.623,toe,l,.439);
            vert(end+w,Y+side*.357,edge,l,.019);
            vert(end-w,Y-side*.357,edge,r,.019);
            quad(k,k+1,k+2,k+3);
        }
    }
}
inline void vegetation(){
    if(detail==1)__builtin_memset(canopy,clean,sizeof(canopy));
    Rng rng{17904};
    for(int i=0;i<962;i++){
        double angle=rng.get(-PI,PI),r=rng.get(362.,1568.);
        V p=polar(angle,r,-Flight::deck);
        double width=rng.get(11.,49.);
        if(!land(p,r))continue;
        grove(p,width,{u32(i)*1367+376},r<670.&&detail);
    }
    // A lower, wind-pruned belt beyond the service buildings.
    for(int i=0;i<43;i++){
        V p{-361.+rng.get(-49.,20.),-Flight::deck,-384.+i*17.4};
        grove(p,12.,{u32(i)*7294+246},detail!=0);
    }
    understory();
}
} // namespace Habitat
