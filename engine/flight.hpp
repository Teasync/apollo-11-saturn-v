#pragma once
#include "math.hpp"
#include "sounding.hpp"

// SI units. Time is seconds from NASA's range zero, 16 July 1969, 13:32 UTC.
// Earth-fixed Earth-centred axes coincide with east, up, south at LC-39A.
// Positions and basis changes stay in doubles until the final camera subtraction.
namespace Flight {
constexpr double R=6371000., mu=3.986004418e14, omega=7.292115e-5;
constexpr double lat=28.6084*rad,lon=-80.6043*rad, deck=24.5;
constexpr double T0=.3, icOff=161.63,icSep=162.30,iiStart=164,skirt=192.3,
    escape=197.9,iiOff=548.22,iiSep=549.,ivStart=552.20,ivOff=699.33,
    orbit=709.33,restart=9856.2,tliOff=10203.03,tli=10213.03,
    approachAttitude=11103.9,hold=11360.,separate=11824.6,translate=separate,
    turnStart=separate+20.,turnEnd=separate+154.,dock=12243.1,extract=15419.1,end=15543.;
constexpr double minTime=-60.;
constexpr V pad{0,R+deck,0};
V northAxis, course, ortho,orbitUp,orbitF,orbitZ,sol;
inline V toECI(V v,double t){return v.rotate(northAxis,omega*t);}
inline V toECEF(V v,double t){return v.rotate(northAxis,-omega*t);}
inline Basis toECI(Basis b,double t){return b.turn(northAxis,omega*t);}
inline Basis toECEF(Basis b,double t){return b.turn(northAxis,-omega*t);}
inline double pressure(double h){
    return sounding(mx(0.,h)).p/101325.;
}

struct Profile{double time,h,range,vh,vr,pitch,g;};
constexpr Profile boost[]={
#include "boost.inc"
};
constexpr int boostCount=sizeof(boost)/sizeof(Profile);
inline int segment(double t){
    int low=1,high=boostCount-1;
    while(low<high){
        int mid=(low+high)/2;
        if(t<=boost[mid].time)high=mid;
        else low=mid+1;
    }
    return low;
}
struct Path{V p,up,fwd; double range,tilt;};
inline Path ascent(double t){
    int i=segment(t);
    auto a=boost[i-1],b=boost[i];
    double h=herm(t,a.time,b.time,a.h,b.h,a.vh,b.vh);
    double d=herm(t,a.time,b.time,a.range,b.range,a.vr,b.vr);
    // Monotone cubic pitch interpolation avoids angular-velocity steps.
    auto rate=[](int k){
        if(k<1||k+1>=boostCount)return 0.;
        Profile a=boost[k-1],b=boost[k],c=boost[k+1];
        double x=(b.pitch-a.pitch)/(b.time-a.time),y=(c.pitch-b.pitch)/(c.time-b.time);
        return x*y>0.?2.*x*y/(x+y):0.;
    };
    double pitch=herm(t,a.time,b.time,a.pitch,b.pitch,rate(i-1),rate(i))*rad;
    double theta=d/R, turn=.02015*pow(mx(0.,d/2705730.),.79);
    double bearing=.0031+turn;
    V tangent=course*cos(bearing)+ortho*sin(bearing);
    V up=Y*cos(theta)+tangent*sin(theta);
    V fwd=(tangent*cos(theta)-Y*sin(theta)+
        (ortho*cos(bearing)-course*sin(bearing))*(theta>1.e-10?sin(theta)*turn*.79/theta:0.)).unit();
    return {up*(R+deck+h),up,fwd,d,pitch};
}
} // namespace Flight
#include "orbit.hpp"
#include "ephemeris.hpp"
namespace Flight {
#include "slew.hpp"
static Basis holdECI;
inline Basis coastingFrame(Path q,double t){
    V x=q.fwd*cos(q.tilt)-q.up*sin(q.tilt);
    V y=q.up*cos(q.tilt)+q.fwd*sin(q.tilt);
    Basis b{x,y,x.cross(y)};
    return b.turn(y,-(17.942*rad-.0031)*smooth(31.1,13.2,t));
}
inline void init(){
    northAxis={0,sin(lat),-cos(lat)};
    course=polar((72.058-90.)*rad);
    ortho=course.cross(Y);
    sol=sunAt(0.,pad);
    initOrbits();
    holdECI=platformFrame(357.,107.,41.);
    Basis start=coastingFrame(path(approachAttitude),approachAttitude);
    Slew::init(toECI(start,approachAttitude),holdECI);
}
inline Basis attitude(Path q,double t){
    // After the maneuver the flight attitude is fixed in inertial space.
    // This also gives the CSM a non-rotating frame for the rendezvous.
    if(t>=hold)return toECEF(holdECI,t);
    if(t<=approachAttitude)return coastingFrame(q,t);
    return toECEF(Slew::sample(t),t);
}
inline Pose stack(double t){
    auto q=path(t);
    return {q.p,attitude(q,t)};
}
// First upward crossing on the powered ascent. Use the telemetry datum
// consistently for the station, HUD and the time displayed in the player.
inline double ascentCrossing(double altitude){
    double lo=T0,hi=670.;
    for(int i=0;i<42;i++){
        double t=(lo+hi)*.5;
        auto q=ascent(t);
        if(reportedHeight(q.p,q.range,t)<altitude)lo=t;
        else hi=t;
    }
    return (lo+hi)*.5;
}
inline V velocity(double t){return (path(t+.04).p-path(t-.04).p)*12.5;}

inline double airMach(double t){
    auto q=path(t);
    Air air=sounding(q.p.len()-R);
    return (velocity(t)-air.wind).len()/air.sound();
}
struct Engines{
    double f1,j2,j2s,center;
    double power()const{return f1+j2+j2s;}
};
// AS-506 flight evaluation §5.2, table 2-2 and figure 5-2. The start
// solenoids precede significant chamber pressure by about three seconds.
// Mesh order +X, +Z, -X, -Z, centre corresponds to engines 1, 4, 3, 2, 5.
constexpr double f1Start[]={-6.1,-6.,-6.1,-5.9,-6.4};
struct Buildup {double met, power;};
template<int N> inline double sampleStart(double t,const Buildup (&curve)[N]){
    if(t<=curve[0].met)return 0.;
    for(int i=1;i<N;i++){
        if(t<=curve[i].met){
            auto a=curve[i-1],b=curve[i];
            return lerp(a.power,b.power,(t-a.met)/(b.met-a.met));
        }
    }
    return 1.;
}
inline double f1Power(double t,int index){
    if(t>=0.)return index==4?smooth(135.98,135.2,t):smooth(icSep+.19,icOff,t);
    if(t<=-3.36)return 0.;
    // Approximate normalized readings from the plot, including the
    // transient shoulder at 5.2 MN. No attempt to fit instrument chatter.
    constexpr Buildup five[]={{-3.36,0},{-3.25,.009},{-3.065,.017},{-3.02,.035},
       {-2.96,.11},{-2.88,.31},{-2.77,.508},{-2.65,.639},{-2.49,.768},{-2.23,.852},
       {-2.09,.92},{-1.94,.966},{-1.74,.988},{-.66,1}};
    constexpr Buildup one[]={{-3.04,0},{-2.86,.011},{-2.76,.043},{-2.706,.108},
       {-2.625,.279},{-2.48,.483},{-2.30,.664},{-2.18,.742},{-2.14,.749},
       {-2.055,.734},{-1.91,.786},{-1.78,.883},{-1.66,.922},{-1.48,.953},{-.54,1}};
    constexpr Buildup four[]={{-2.87,0},{-2.55,.013},{-2.49,.024},{-2.44,.089},
       {-2.38,.219},{-2.32,.33},{-2.19,.46},{-2.06,.65},{-1.98,.739},{-1.854,.772},
       {-1.778,.757},{-1.71,.793},{-1.59,.875},{-1.49,.947},{-1.33,.983},{-.71,1}};
    constexpr Buildup two[]={{-2.805,0},{-2.5,.009},{-2.433,.024},{-2.398,.052},
       {-2.32,.22},{-2.19,.413},{-2.09,.557},{-1.949,.684},{-1.87,.765},
       {-1.777,.769},{-1.706,.754},{-1.59,.819},{-1.49,.893},{-1.33,.936},{-.46,1}};
    if(index==4)return sampleStart(t,five);
    if(index==1)return sampleStart(t,four);
    if(index==3)return sampleStart(t,two);
    if(index==2)return sampleStart(t+.018-.042*smooth(-2.56,-2.23,t),one);
    return sampleStart(t,one);
}
inline Engines throttle(double t){
    double center=f1Power(t,4);
    double f=t<0?(f1Power(t,0)+f1Power(t,2)+f1Power(t,1)+f1Power(t,3)+center)*.2:f1Power(t,0);
    double j=pulse(iiStart,iiStart+1.3,iiOff,iiSep+.45,t);
    double iv=pulse(ivStart,ivStart+2.,ivOff,ivOff+2.,t)+pulse(restart,restart+3.,tliOff,tliOff+2.,t);
    return {f,j,iv,center+j*smooth(461.48,460.62,t)+iv};
}
inline double propellant(double t){
    if(t<icSep){
        // Reconstructed LOX + RP-1 mass at the events in AS-506 table 5-2.
        // The remaining percentage includes unusable propellant. During
        // start, integrate the changing flow including pre-ignition chill.
        constexpr double load=1499479.+646319.;
        double fuel;
        if(t<.3){
            double through=.106*ramp(f1Start[4],-2.93,t)+.116*ramp(-3.17,-1.84,t)
                 +.778*ramp(-2.16,.3,t);
            fuel=lerp(load,1468594.+637830.,through);
        }else if(t<135.2)fuel=lerp(1468594.+637830.,216633.+99059.,ramp(.3,135.2,t));
        else if(t<icOff)fuel=lerp(216633.+99059.,18041.+13954.,ramp(135.2,icOff,t));
        else fuel=lerp(18041.+13954.,15651.+12705.,ramp(icOff,icSep,t));
        return fuel/load;
    }
    if(t<iiSep) return clamp(1-(5*clamp(t-iiStart,0.,296.62)+4*clamp(t-460.62,0.,87.6))/(5*296.62+4*87.6));
    if(t<separate)return clamp(1-.294*ramp(ivStart,ivOff,t)-.706*ramp(restart,tliOff,t));
    return 1.-.003*smooth(translate,dock,t)-.001*smooth(extract,extract+30,t);
}
inline double properG(double t){
    if(t<T0)return 1.;
    if(t<=orbit){
        int i=segment(t);
        auto a=boost[i-1],b=boost[i];
        return lerp(a.g,b.g,ramp(a.time,b.time,t));
    }
    if(t<restart||t>=burnEnd)return 0.;
    auto force=[&](double u){
        auto at=[&](double v){return burnDirection(v)*burnRadial(v);};
        constexpr double du=.00021;
        V p=at(u);
        V a=(at(u+du)+at(u-du)-p*2.)/sq(du*burnTime);
        return (a+p*(mu/(p.len2()*p.len()))).len()/9.80665;
    };
    return force((t-restart)/burnTime)*pulse(restart,restart+2.5,tliOff,burnEnd,t);
}
} // namespace Flight
