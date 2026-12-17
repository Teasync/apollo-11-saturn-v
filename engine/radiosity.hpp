#pragma once
#include "flight.hpp"

// Diffuse radiosity around the launcher. Each patch is a one-sided, finite
// Lambertian emitter. A few Jacobi sweeps capture colour bleed between
// concrete, rust-coloured steelwork, the vehicle and launcher deck.
// Project incoming radiance onto a constant and three linear harmonics in
// each probe. Their convolution with a clamped cosine is evaluated per pixel.
namespace Transport {
using namespace Flight;
constexpr int N=14,H=24,K=4,count=N*N*H;
constexpr int MAXPATCH=88;
struct Patch{
    V p,n,rho,source,B;
    double area;
};
static Patch surfaces[MAXPATCH];
static double coupling[MAXPATCH][MAXPATCH];
static int n;
static F4 irradiance[count*K];
static int lastTick=-10000;
static V sun,flame,flash[4];
static double powerAtStart[4];
static double power,bodyH;
inline bool blocked(V p,V q){
    // Segment/silhouette tests for the vehicle and central elevator core.
    V d=q-p;
    for(int j=0;j<2;j++){
        V m=p-(j?V{1.43,0,-25.68}:V{});
        double u=clamp(-(m.x*d.x+m.z*d.z)/(d.x*d.x+d.z*d.z+.00001),.02,.98);
        V x=m+d*u;
        if(j?(x.y<116.&&x.y>0.&&sq(x.x)+sq(x.z)<8.):
            (x.y>bodyH+3.&&x.y<bodyH+86.&&sq(x.x)+sq(x.z)<(x.y>bodyH+67.?9.:22.)))return true;
    }
    return false;
}
inline void add(V p,V normal,double area,V rho){
    Patch &f=surfaces[n++];
    double ndl=mx(0.,normal.dot(sun));
    V d=flame-p;
    double fire=mx(normal.dot(d.unit()),0.)*power*740./(75.+d.len2());
    for(int i=0;i<4;i++)if(powerAtStart[i]>.0001){
        V delta=flash[i]-p;
        double reach=delta.len2();
        double incident=mx(0.,normal.dot(delta)/root(reach+.01));
        if(incident>.0&&!blocked(p,flash[i]))fire+=powerAtStart[i]*incident/((13.+reach)*PI);
    }
    double occlusion=blocked(p,p+sun*180.)?.1:1.;
    V sky=V{.155,.239,.364}*clamp(.57+.43*normal.y,.14,1.);
    V source=V{1.56,1.4,1.206}*(ndl*occlusion)+sky+V{1.,.322,.063}*fire;
    f={p,normal,rho,rho*source,rho*source,area};
}
inline bool solve(const Scene &s,const V &camera,const F4* startup){
    if((camera-pad).len()>128000.)return false;
    // The solver has a fixed clock. Tolerances against the last frame would
    // give the same timestamp different lighting during reverse playback.
    int tick=int(flr(clamp(s.t,-9.,34.)*16.));
    // Very fast moving sources at startup need a solve at the precise
    // sample time. Keep them out of the quantized steady-state cache.
    bool flashActive=s.t>-4.&&s.t<-1.5;
    if(!flashActive&&tick==lastTick)return false;
    lastTick=flashActive?-10000:tick;
    double time=flashActive?s.t:tick/16.;
    for(int i=0;i<4;i++){
        auto q=startup[i];
        powerAtStart[i]=flashActive?q.w:0.;
        if(powerAtStart[i]>0.)flash[i]=stack(time)*V{q.x,q.y,q.z}-pad;
    }
    double h=bodyH=(path(time).p-pad).y;
    power=throttle(time).f1*smooth(34.,5.,time);
    sun=sunAt(time,pad);flame=V{0,h-7.,0};n=0;
    for(int i=0;i<5;i++)for(int j=0;j<5;j++){
        V p{(i-2.)*16.,0,(j-2.)*16.-4.5};
        bool onDeck=mag(p.x)<20.&&p.z>-35.&&p.z<12.;
        p.y=onDeck?0.:12.8016-deck;
        add(p,Y,240.,onDeck?V{.123,.147,.168}:V{.411,.401,.35});
    }
    for(int j=0;j<6;j++)for(int i=0;i<4;i++){
        V d=polar(i*PI/2.);
        add(V{0.,10.+j*19.,-24.38}+d*7.,d,135.,{.309,.073,.032});
    }
    for(int j=0;j<7;j++)for(int i=0;i<4;i++){
        V d=polar(i*PI/2.);
        add(V{0,h+9.+j*13.4,0}+d*(j<5?5.:3.),d,82.,j==0||j==3?V{.358,.356,.352}:V{.75,.741,.71});
    }
    for(int i=0;i<n;i++){
        double sum=0;
        Patch &f=surfaces[i];
        for(int j=0;j<n;j++){
            Patch &g=surfaces[j];
            V d=g.p-f.p;
            double r2=mx(d.len2(),.01);
            double value=mx(0.,f.n.dot(d))*mx(0.,-g.n.dot(d))/r2*g.area/(PI*r2+g.area);
            if(value>.00005&&blocked(f.p,g.p))value=0;
            sum+=value;coupling[i][j]=value;
        }
        for(int j=0;j<n;j++)coupling[i][j]/=mx(1.,sum);
    }
    for(int iteration=0;iteration<3;iteration++){
        V next[MAXPATCH];
        for(int i=0;i<n;i++){
            V bounce{};
            for(int j=0;j<n;j++)bounce+=surfaces[j].B*coupling[i][j];
            next[i]=surfaces[i].source+surfaces[i].rho*bounce;
        }
        for(int i=0;i<n;i++) surfaces[i].B=next[i];
    }
    for(int z=0;z<N;z++)for(int y=0;y<H;y++)for(int x=0;x<N;x++){
        V p{(x+.5)*6.-42.,(y+.5)*6.-12.,(z+.5)*6.-54.};
        V c{},cx{},cy{},cz{};
        for(int j=0;j<n;j++){
            auto &f=surfaces[j];
            V v=f.p-p;
            double facing=-v.dot(f.n);
            if(facing<=0.)continue;
            double dist2=v.len2()+.001;
            double inv=1./root(dist2);
            V d=v*inv;
            double sa=facing*inv*f.area/(PI*dist2+f.area);
            V b=f.B*sa;
            c+=b*.25;cx+=b*(.5*d.x);cy+=b*(.5*d.y);cz+=b*(.5*d.z);
        }
        int i=(z*H+y)*N+x;
        irradiance[i].set(c);
        irradiance[i+count].set(cx);
        irradiance[i+2*count].set(cy);
        irradiance[i+3*count].set(cz);
    }
    return true;
}
} // namespace Transport
