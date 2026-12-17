// Check deterministic emission, world-space continuity across the
// renderer handoff, and the optical mass stored in the texture.
#include "../engine/staging_cloud.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace Flight;

using namespace Staging;
static float mass[cells];
static u8 field[cells*4],copyOfField[cells*4];
struct Stats{
    double total,light,width;
    V centre;
};
static double maxError;
static Stats sample(double t,bool verbose=false){
    Scene s;s.sample(t);
    build(s,mass,field);
    Pose v=basis(s);
    auto anchor=s.hardware(SECOND);
    double m=0,encoded=0,e=0,r=0;
    V first{};
    for(int i=0;i<cells;i++){
        // Half of the outer guard band is available for blur support.
        double q=mass[i],h=hot[i];
        assert(q>=0.&&h>=0.&&h<=q+.0001);
        double x=i%w+.5-w/2,y=(i/w)%w+.5-w/2,z=i/plane+.5;
        V p=anchor.r.inverse((v*(V{x,y,z}*cell))-anchor.p);
        first+=p*q;
        r+=(p.x*p.x+p.z*p.z)*q;
        m+=q;e+=h;
        encoded+=sq(field[4*i]/361.);
    }
    double err=mag(m-encoded)/mx(m,.001);
    maxError=mx(maxError,err);
    double scale=cell*cell*cell;
    Stats stats{m*scale,e*scale,root(r/mx(1.e-8,m)),first/mx(1.e-8,m)};
    if(verbose)std::printf("%.5f total %.1f heat %.1f rms %.2f y %.2f loss %.6f\n",
                          t,stats.total,stats.light,stats.width,stats.centre.y,err);
    return stats;
}
int main(){
    initBodies();
    assert(!Staging::active(icSep-.2)&&!Staging::active(167.));
    auto before=sample(162.232,true);
    auto flash=sample(162.517,true);
    std::memcpy(copyOfField,field,sizeof(field));
    auto late=sample(162.764,true);
    double split=icSep+.668;
    auto a=sample(split-.00001,true),b=sample(split+.00001,true);
    auto trail=sample(163.37,true);
    auto burn=sample(164.87,true);
    auto end=sample(166.9,true);
    auto reverse=sample(162.517);
    assert(reverse.total==flash.total&&!std::memcmp(field,copyOfField,sizeof(field)));
    assert(flash.light>before.light&&late.width>before.width);
    assert(before.total>0.);
    assert(trail.light<flash.light&&burn.total>0.);
    assert(end.total<trail.total*.05);
    assert((a.centre-b.centre).len()<.06);
    assert(mag(a.total-b.total)<.003*a.total);
    assert(maxError<.035);
    std::printf("Stage exhaust replay passed, %.4f m centroid handoff, %.3f%% worst optical mass error\n",
                     (a.centre-b.centre).len(),100.*maxError);
}
