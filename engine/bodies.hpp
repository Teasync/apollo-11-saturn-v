#pragma once
#include "flight.hpp"

namespace Flight {
// Origins of all authored parts coincide with the plane of the F-1 exits.
// The order of the first entries also specifies the user-selectable targets.
enum Body : int {
    FOLLOW, FIRST, SECOND, RING, TOWER, THIRD, COLUMBIA, EAGLE,
    PETAL0, PETAL1, PETAL2, PETAL3, ULLAGE0, ULLAGE1, COUNT
};
constexpr double pivot[]={0,21.,57.,44.78,104.3,79.5,96.4,88.6,90.85,90.85,90.85,90.85,73.,73.};
constexpr double release[]={0,icSep,iiSep,skirt,escape,extract,separate,extract,
    separate,separate,separate,separate,561,561};
constexpr double CMport=101.62, LMport=91.28;
// Interfaces shared by the motion model, the probe telescope and
// the lunar module's capture cone. Distances in stack coordinates.
constexpr double probeBase=101.478, probeReach=.748;
constexpr double socketY=90.842, socketRadius=.074, funnelLip=91.24;
constexpr double step=.25;
constexpr double splashDuration=7.2;
inline bool seaTarget(int i){return i>=FIRST&&i<=TOWER;}
struct State{V p,v;};
struct Drag{
    double slow,fast;
    constexpr Drag(double sub=1.,double high=0.):slow(sub),fast(high?high:sub){}
    double ballistic(double speed)const{return lerp(slow,fast,smooth(210.,1020.,speed));}
};
inline V accel(State s,Drag drag){
    double r=s.p.len();
    V a=s.p*(-mu/(r*r*r));
    if(r<R+135000){
        V air=s.v-northAxis.cross(s.p)*omega;
        double h=mx(0.,r-R);
        double rho=1.225*exp(-h/(h<11000?8970.:mn(8970.,7100.+1870.*exp((11000-h)/6500.))));
        double speed=air.len();
        a-=air*(rho*speed*.5/drag.ballistic(speed));
    }
    return a;
}
inline State advance(State a,double dt,Drag ballistic){
    // Explicit midpoint. Both the atmosphere and the body move in the inertial frame.
    State m{a.p+a.v*(dt*.5),a.v+accel(a,ballistic)*(dt*.5)};
    return {a.p+m.v*dt,a.v+accel(m,ballistic)*dt};
}

// Reserve the finest steps for the brief interval when separation
// motors are firing. Use a longer interval during the hours of vacuum drift.
constexpr int fineSteps=50;
constexpr double fineDt=.04;
struct FreeBody {
    static constexpr int capacity=5400;
    State samples[capacity];
    int last;
    Drag bc;
    double time,impact,coastStep,motorTime;
    Basis r;
    V localCenter,spinAxis,totalImpulse;
    double w,precession;
    double elapsed(int i)const{
        return mn(fineSteps,i)*fineDt+mx(0.,i-fineSteps)*coastStep;
    }
    double impulse(double dt)const{
        return motorTime>0.?smooth(0.,motorTime,dt):1.;
    }
    void integrate(Body id,Drag ballistic,V kick,V angular,V offset={},double delay=0,
                   Basis extra={},double secondarySpin=0,double motor=0.){
        time=release[id]+delay;bc=ballistic;
        coastStep=time>=separate?1.:step;
        motorTime=motor;
        Pose a=stack(time);
        V rel=Y*pivot[id]+offset;
        V initialP=a*rel;
        localCenter=extra.inverse(rel);
        V v=((stack(time+.025)*rel)-(stack(time-.025)*rel))*20.;
        r=toECI(a.r*extra,time);
        totalImpulse=toECI(a.r*kick,time);
        spinAxis=angular.unit();w=angular.len();precession=secondarySpin;
        samples[0]={toECI(initialP,time),toECI(v+northAxis.cross(initialP)*omega,time)+totalImpulse*impulse(0.)};
        last=0;
        while(time+elapsed(last)<end && samples[last].p.len()>R){
            if(last+1>=capacity)__builtin_trap();
            double begin=elapsed(last),finish=elapsed(last+1),dt=finish-begin;
            State s=samples[last];
            V dv=totalImpulse*(impulse(finish)-impulse(begin));
            s.v+=dv*.5;
            s=advance(s,dt,bc);
            s.v+=dv*.5;
            samples[++last]=s;
        }
        impact=end+1.;
        if(samples[last].p.len()<=R){
            double f=(samples[last-1].p.len()-R)/(samples[last-1].p.len()-samples[last].p.len());
            impact=time+lerp(elapsed(last-1),elapsed(last),f);
        }
    }
    State sample(double t)const{
        double u=mx(0.,t-time);
        double i=u<fineSteps*fineDt?u/fineDt:fineSteps+(u-fineSteps*fineDt)/coastStep;
        int k=int(i);if(k>=last)return samples[last];
        double dt=elapsed(k+1)-elapsed(k),f=i-k;
        auto &a=samples[k];auto &b=samples[k+1];
        V dx=b.p-a.p,dv=b.v-a.v;
        // Hermite inside the integration cell. Differentiate the SAME
        // interpolant for the speed readout, including motor transients.
        V c=dx*3.-(a.v*3.+dv)*dt,d=dx*(-2.)+(a.v*2.+dv)*dt;
        return {a.p+(a.v*dt+(c+d*f)*f)*f,a.v+(c*2.+d*(3.*f))*(f/dt)};
    }
    // The report gives predicted point impacts. Extend the visualization
    // briefly in the water, with exponentially damped entry velocity.
    State water(double t)const{
        State impactState=sample(impact);
        V origin=toECEF(impactState.p,impact);
        V initial=toECEF(impactState.v,impact)-northAxis.cross(origin)*omega;
        double age=mx(0.,t-impact),tau=.336,decay=exp(-age/tau);
        V drift=-origin.unit()*2.86;
        return {origin+(initial-drift)*(tau*(1.-decay))+drift*age,
                (initial-drift)*decay+drift};
    }
    Pose pose(double t)const{
        double dt=mx(0,t-time);
        V p=t<impact?toECEF(sample(t).p,t):water(t).p;
        if(t>impact)dt=impact-time+.413*(1.-exp(-(t-impact)/.413));
        if(motorTime>0.){
            double u=clamp(dt/motorTime);
            dt=mx(0.,dt-motorTime)+motorTime*u*u*u*(1.-.5*u);
        }
        // Torque-free symmetric-top motion in the release frame.
        Basis b=r*Basis::around(spinAxis,dt*w)*Basis::around(Y,dt*precession);
        b=toECEF(b,mn(t,impact));
        return {p-b*localCenter,b};
    }
};
} // namespace Flight
#include "rendezvous.hpp"
namespace Flight {
static FreeBody loose[COUNT];
inline V panelRad(int i){return polar((i-PETAL0)*PI/2.);}
inline V hinge(int i){return Y*87.76+panelRad(i)*2.99;}
inline V panelAxis(int i){return Y.cross(panelRad(i));}
constexpr double openDuration=2.75;
inline void initBodies(){
    init();
    Rendezvous::init();
    // Effective coefficients for tumbling bodies in the slow and fast
    // regimes. Fit to both flight time and range in AS-506, table 4-4.
    loose[FIRST].integrate(FIRST,{422.03673,881.21510},{.34,-12.4,.05},{.013,.017,.011},{},0,{},.012,.541);
    loose[SECOND].integrate(SECOND,{301.36344,125.47796},{-.25,-8.2,.14},{-.021,.006,.019},{},0,{},.011,1.52);
    loose[RING].integrate(RING,104.,{.16,-2.2,.11},{.046,-.013,.007},{},0,{},.015);
    loose[TOWER].integrate(TOWER,370.,{45.,108.,-12.5},{.062,.15,-.21},{},0,{},.045,.96);
    loose[THIRD].integrate(THIRD,282.,{.048,-.365,-.027},{-.0014,.00365,.00072});
    for(int i=PETAL0;i<=PETAL3;++i){
        V out=panelRad(i),axis=panelAxis(i);
        // Keep the hinge fixed through the first 45 degrees. Release with the
        // tangent velocity at the panel centre plus the spring impulse.
        V c=Y*pivot[i]+out*2.41;
        double angle=PI/4;
        Basis b=Basis::around(axis,angle);
        V arm=b*(c-hinge(i));
        loose[i].integrate(Body(i),28.,axis.cross(arm)*(.43+.011*(i-PETAL0))+out*1.52,
            axis*(.43+.011*(i-PETAL0))+Y*.011,hinge(i)+arm-Y*pivot[i],openDuration,b);
        loose[i].localCenter=c;
    }
    for(int i=ULLAGE0;i<=ULLAGE1;++i){
        V out=polar((i-ULLAGE0)*PI+.96+PI*.5);
        loose[i].integrate(Body(i),130.,out*3.43-Y*1.3,out.cross(Y)*.397+Y*.19,out*3.47);
    }
}
inline bool movesIndependently(int i){
    return (i>=FIRST&&i<=THIRD)||i>=PETAL0;
}
inline bool exists(int i,double t){
    return !movesIndependently(i)||t<loose[i].impact+(seaTarget(i)?splashDuration:0.);
}
inline int subject(int wanted,double t){
    if(wanted<0||wanted>EAGLE||!exists(wanted,t))return FOLLOW;
    return wanted;
}
inline int active(double t){
    return t<icSep?FIRST:t<iiSep?SECOND:t<separate?THIRD:COLUMBIA;
}

struct Scene{
    Pose body[COUNT];
    Path traj;
    Engines engines;
    double t;
    V sun;
    void sample(double time){
        t=time;traj=path(t);engines=throttle(t);
        sun=sunAt(t,traj.p);
        Pose joined{traj.p,attitude(traj,t)};
        for(int i=0;i<COUNT;i++)body[i]=joined;
        body[COLUMBIA]=Rendezvous::ship(joined,t);
        for(int i=1;i<COUNT;i++){
            if(!movesIndependently(i)||t<release[i]) continue;
            if(i>=PETAL0&&i<=PETAL3&&t<loose[i].time){
                double u=(t-separate)/openDuration;
                body[i]=joined.about(hinge(i),panelAxis(i),PI*.25*(.5*u+.5*u*u));
            }else body[i]=loose[i].pose(t);
        }
    }
    // Camera framing references the mass of visible hardware. A smooth
    // change of focus avoids camera jumps while the physical poses separate.
    // The axial truss and fin mesh uses its X axis through fin A.
    // At the pad that radius points NE. NASA LC-39 plan, figures 3-1
    // and 6. Apply the same alignment to plume and separation effects.
    Pose hardware(int i)const{
        return i==FIRST||i==SECOND||i==RING?body[i].then({},Basis::around(Y,PI*.25)):body[i];
    }
    double center(int i)const{
        if(i!=FOLLOW)return pivot[i];
        return 54.95+20.15*smooth(icSep,icSep+12.,t)
             -3.55*smooth(escape,escape+6.,t)
             +14.25*smooth(iiSep,iiSep+10.,t)+10.6*smooth(separate,separate+18.,t);
    }
    double span(int i)const{
        constexpr double size[]={111,42.1,28.5,14.2,13.1,19.4,10.2,6.3};
        if(i!=FOLLOW)return size[i];
        return 111.-40.*smooth(icSep+1.,icSep+16.,t)-12.3*smooth(escape+1.,escape+8.,t)
            -26.6*smooth(iiSep+1.,iiSep+13.,t)-9.1*smooth(separate,separate+40.,t)
            +(t<separate?0.:.932*(Rendezvous::sample(t).p.y-pivot[COLUMBIA]))
            -4.8*smooth(extract,extract+35.,t);
    }
    V focus(int i)const{
        if(i==FOLLOW&&t>=separate){
            V csm=body[COLUMBIA]*(Y*pivot[COLUMBIA]);
            V lm=body[EAGLE]*(Y*pivot[EAGLE]);
            V target=mix(csm,lm,.5);
            return mix(body[0]*(Y*85.8),target,smooth(separate,separate+28.,t));
        }
        if(seaTarget(i)&&t>loose[i].impact-.5){
            V surface=loose[i].water(loose[i].impact).p;
            double u=t-loose[i].impact;
            double lift=(i==FIRST?10.7:i==SECOND?8.61:3.14)*pulse(-.31,.764,2.59,6.41,u);
            V point=surface.unit()*(R+lift);
            return mix(body[i]*(Y*pivot[i]),point,smooth(-.5,.0,u));
        }
        return body[i]*(Y*center(i));
    }
    V speed(int i)const{
        if(movesIndependently(i)&&t>=loose[i].time){
            if(t>=loose[i].impact)return loose[i].water(t).v;
            State v=loose[i].sample(t);
            return toECEF(v.v-northAxis.cross(v.p)*omega,t);
        }
        if((i==FOLLOW||i==COLUMBIA)&&t>=separate)return velocity(t)+Rendezvous::velocityDelta(t);
        return velocity(t);
    }
};
} // namespace Flight
