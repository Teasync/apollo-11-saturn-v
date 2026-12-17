#pragma once
#include "flight.hpp"

namespace Acoustics {
// Rays received at a fixed microphone during a supersonic pass. Across
// this small neighbourhood approximate the motion and wind by tangents at
// the station. For a source at x now, velocity v relative to the air and
// delay d, |x - v*d| = c*d. Behind the envelope there are two emission
// times. The earlier one runs backwards as the microphone enters the cone.
struct Ray {
    V offset;
    double delay,rate;
};
inline bool passRays(V x,V speed,V wind,double c,Ray (&rays)[2]){
    const V v=speed-wind;
    const double a=v.len2()-sq(c),b=x.dot(v),d=sq(b)-a*x.len2();
    if(a<=0.||b<=0.||d<=0.)return false;
    const double sum=b+root(d);
    for(int j=0;j<2;j++){
        const double delay=j?sum/a:x.len2()/sum;
        const V offset=x-v*delay;
        const V n=offset.unit();
        const double jac=c+n.dot(v);
        // The point-source limit is singular at cone contact. Resolve a
        // finite bandwidth on either side of the fold.
        double rate=(c-n.dot(wind))/mx(.01*c,mag(jac));
        rays[j]={offset,delay,j?-rate:rate};
    }
    return true;
}

// Header: blend with the ordinary listener, N-wave speed, wake amplitude,
// spare. Followed by four [emission, distance, pressure, pan, rate] records.
inline void flypast(float* p,V eye,V right,double t,double pass,double shockAge){
    using namespace Flight;
    if(shockAge< -1.||shockAge>10.)return;
    const auto q=path(pass);
    const Air air=sounding(q.p.len()-R);
    const double c=air.sound();
    const V speed=velocity(pass);
    const double mach=(speed-air.wind).len()/c;
    const double weight=smooth(1.,1.214,mach)*pulse(-1.,-.1,4.,10.,shockAge);
    if(weight<=0.)return;
    p[0]=float(weight);
    // The bow-to-tail passage time scales with 110.7 m divided by speed.
    p[1]=float(lerp(1.,clamp(.126*speed.len()/110.7,.44,1.54),weight));
    if(shockAge<0.)return;
    const V axis=q.up*cos(q.tilt)+q.fwd*sin(q.tilt);
    const V base=q.p-eye+speed*(t-pass);
    const double density=root(air.p/101325.*288.15/air.temperature);
    const double miss=base.cross(speed.unit()).len();
    const double trail=shockAge-110.7/speed.len();
    p[2]=float(density*weight*exp(-miss/296.)*pulse(.03,.391,.808,3.76,trail));
    for(int stream=0;stream<2;stream++){
        const double gap=stream?142.:0.;
        Ray ray[2];
        if(!passRays(base-axis*gap,speed,air.wind,c,ray))continue;
        const double spread=ray[1].delay-ray[0].delay;
        const double focus=smooth(.0,.137,spread)*(1.+.72*exp(-spread*2.1));
        for(int j=0;j<2;j++){
            const auto &r=ray[j];
            const double at=t-r.delay-gap/1550.;
            const double dist=mx(.1,r.offset.len());
            const double beam=.511+.83*exp(-sq((axis.dot(r.offset)/dist-.39)/.548));
            const double strength=throttle(at).f1*density*(stream?1.34:1.12);
            const double pressure=strength*weight*beam*focus/(1.+pow(dist/838.,.914));
            float* row=p+4+5*(2*stream+j);
            row[0]=float(at);row[1]=float(dist);row[2]=float(pressure);
            row[3]=float(r.offset.dot(right)/dist);row[4]=float(r.rate);
        }
    }
}
}
