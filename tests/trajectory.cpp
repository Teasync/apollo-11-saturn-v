#include "../engine/camera.hpp"
#include <cstdio>
#include <cstdlib>
using namespace Flight;
int main(){
    initBodies();
    auto print=[](double t){
        auto a=path(t);
        printf("%9.2f %10.2f %10.1f %9.1f %8.1f %8.2f %6.3f %6.3f\n",
            t,reportedHeight(a.p,a.range,t)/1000.,a.range/1000.,velocity(t).len(),
            (velocity(t)+northAxis.cross(a.p)*omega).len(),velocity(t).dot(a.up),properG(t),propellant(t));
    };
    printf("  time      height/km range/km    Earth v     ECI v   climb       g    fuel\n");
    for(auto &a:boost)print(a.time);
    double events[]={710,730,1500,9856.2,9920,10120,10203.03,10213.03,separate,dock,extract,end};
    for(auto t:events)print(t);
    for(int i=1;i<=TOWER;i++){
        auto &b=loose[i]; int ap=0;
        for(int k=1;k<=b.last;k++) if(b.samples[k].p.len()>b.samples[ap].p.len())ap=k;
        printf("body %d impact %.3f apogee %.2f at %.2f \n",i,b.impact,(b.samples[ap].p.len()-R)/1e3,b.time+b.elapsed(ap));
    }
    for(double t=0;t<=end;t+=.25){
        for(int i=1;i<COUNT;++i) if(movesIndependently(i)&&t>=release[i]&&exists(i,t)){
            auto a=loose[i].pose(t);
            if(!(a.p.len()>R*.98)){printf("NaN body %d at t %.2f\n",i,t);return 1;}
        }
    }
    return 0;
}
