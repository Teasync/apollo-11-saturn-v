#pragma once
#include "umbilicals.hpp"

// The two foam shells visible on the nose before the ignition sequence.
// Saturn V Step-by-Step, pp. 26 and 44. The split is documented. Inertia,
// opening spring, cable travel and wind loading are visual reconstructions.
namespace Flight::Cover {
constexpr double releaseTime=-8.9;
constexpr int hz=240,steps=10*hz;
constexpr double shellY=110.541,shift=.081;
constexpr V eye{.119,.074,.0};
inline V sheave(int k){return {k?.912:-.917,117.475,towerZ-8.35};}
inline Pose seat(int k){
    return {{(k?shift:-shift),shellY,0},k?Basis{}:Basis::around(Y,PI)};
}
inline double payout(int k,double t){
    double line=(seat(k)*eye-sheave(k)).len();
    double u=clamp((t-releaseTime-.067)/(k?2.366:2.383));
    return lerp(line+.0017,k?1.052:1.247,.5-.5*cos(PI*u));
}
static Pose cache[2][steps+1];
static bool ready=false;
inline void init(){
    constexpr double h=1./hz,inertia=.0192;
    for(int k=0;k<2;k++){
        double side=k?1.:-1.;
        V anchor=sheave(k),wind{-.766,.0,.473};
        V v{side*2.38,1.126,.39},omega{.031,side*.532,-side*1.984};
        Pose s=cache[k][0]=seat(k);
        for(int n=1;n<=steps;n++){
            double t=releaseTime+n*h,limit=payout(k,t);
            double brake=smooth(10.4,3.14,limit);
            Pose old=s;
            V relative=v-wind;
            v-=Y*(9.80665*h)+relative*(h*(.102*relative.len()+5.15*brake));
            omega*=exp(-h*(1.19+2.57*brake+.053*omega.len()));
            s.p+=v*h;s.r=s.r.turn(omega.unit(),h*omega.len());
            // A taut lanyard pulls at an eccentric point on the shell.
            // Project both position and orientation. A slack line cannot
            // push. Repeat after rotation to remove the residual stretch.
            for(int j=0;j<5;j++){
                V arm=s.r*eye,direction=anchor-(s.p+arm);
                double span=direction.len();
                if(span<=limit+1.e-9)break;
                V axis=direction/span,torque=arm.cross(axis);
                double impulse=(span-limit)/(1.+torque.len2()/inertia);
                s.p+=axis*impulse;
                s.r=s.r.turn(torque.unit(),torque.len()*impulse/inertia);
            }
            v=(s.p-old.p)/h;
            omega=(old.r.x.cross(s.r.x)+old.r.y.cross(s.r.y)+old.r.z.cross(s.r.z))*(.5/h);
            cache[k][n]=s;
        }
    }
    ready=true;
}
inline Pose position(int k,double t){
    if(t<=releaseTime)return seat(k);
    if(!ready)init();
    double j=clamp((t-releaseTime)*hz,0.,double(steps));
    int i=j>=steps?steps-1:int(j);
    const Pose &a=cache[k][i],&b=cache[k][i+1];
    double u=j-i;
    V x=mix(a.r.x,b.r.x,u).unit(),z=x.cross(mix(a.r.y,b.r.y,u)).unit();
    return {mix(a.p,b.p,u),{x,z.cross(x),z}};
}
inline V cordPoint(int k,Pose s,double t,double u){
    V a=s*eye,b=sheave(k),d=b-a;
    V g={-.122,-1.,.017},bend=g-d*(g.dot(d)/d.len2());
    double length=d.len(),slack=mx(0.,payout(k,t)-length);
    double fall=root(.375*slack*length);
    return mix(a,b,u)+bend.unit()*(4.*fall*u*(1.-u));
}
} // namespace Flight::Cover
