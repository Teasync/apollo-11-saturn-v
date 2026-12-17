#pragma once
#include "flight.hpp"

// Ground geometry registers its footprints while building the static mesh.
// Free orbit clears a roof progressively as the sightline approaches it.
// No memory of the previous camera, so the same pose is safe after a seek.
namespace Flight::Sightlines {
struct Roof{V center;double radius,top;};
static Roof roofs[80];
static int count=0;
constexpr int size=432;
constexpr double pitch=8.;
static u8 leaf[size][size];
inline void grow(V p,double h,double width){
    // A plateau covers the crown even on cell boundaries. The halo
    // blends neighbouring stands as the orbit turns or the zoom changes.
    double x=p.x/pitch+size*.5,z=p.z/pitch+size*.5;
    double r=(.6*width+10.4)/pitch,r1=r+4.32;
    for(int j=int(mx(0.,z-r1));j<=mn(size-1,z+r1);j++){
        for(int i=int(mx(0.,x-r1));i<=mn(size-1,x+r1);i++){
            double w=smooth(sq(r1),sq(r),sq(i-x)+sq(j-z));
            leaf[j][i]=u8(mx(leaf[j][i],mn(255.,(h+2.62)*w*12.)));
        }
    }
}
inline double crown(V p){
    double x=p.x/pitch+size*.5,z=p.z/pitch+size*.5;
    if(x<.0||z<.0||x>=size-1||z>=size-1)return .0;
    int i=int(x),j=int(z);
    return lerp(lerp(leaf[j][i],leaf[j][i+1],x-i),
                lerp(leaf[j+1][i],leaf[j+1][i+1],x-i),z-j)/12.;
}
inline void add(V base,double width,double length,double height){
    if(base.len()>2050.)return;
    if(count>=80)__builtin_trap();
    roofs[count++]={{base.x,0.,base.z},.5*root(width*width+length*length),base.y+height};
}
inline double floor(V observer,V target){
    V f=target;f.y=0.;
    V d=observer-f;d.y=0.;
    double span=d.len();
    if(span<=17.||observer.y>26.||f.len2()>sq(240.))return observer.y;
    d=d/span;
    double low=observer.y;
    if(observer.y<-3.&&span>230.){
        for(int j=0;j<32;j++){
            double a=j*6.;
            double h=crown(observer-d*a)-deck;
            double safe=target.y>h?target.y+(h-target.y)*span/(span-a):h;
            low=mx(low,lerp(observer.y,safe,smooth(190.,121.,a)));
        }
    }
    for(int i=0;i<count;i++){
        const Roof &roof=roofs[i];
        V o=roof.center-f;
        double m=clamp(o.dot(d),0.,span);
        if(m<2.)continue;
        double gap=(o-d*m).len()-roof.radius;
        double space=mx(14.,roof.radius*1.6);
        if(gap>=space)continue;
        double weight=smooth(space,1.31,gap);
        double x=mn(span,m+roof.radius);
        double h=roof.top+2.62;
        double safe=target.y>h?target.y+(h-target.y)*span/x:h;
        low=mx(low,lerp(observer.y,safe,weight));
    }
    return lerp(observer.y,low,smooth(240.,141.,f.len())*smooth(17.,47.,span));
}
}

