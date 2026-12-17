#pragma once
#include "gas.hpp"

// A Lagrangian, entraining line plume sampled on the historical path.
// S is a cross section at a particular age of the exhaust. The near-field
// trajectory and speed use the same stream tube as the incandescent gas.
namespace Wake {
using namespace Flight;
constexpr int stationCount=62, ages=60, capacity=512;
constexpr double dt=.004, handoff=dt*(ages-1);
struct S{double distance,v,w;};
inline S blend(S a,S b,double f){
    return {lerp(a.distance,b.distance,f),lerp(a.v,b.v,f),lerp(a.w,b.w,f)};
}
static S warm[stationCount][ages];
static F4 curve[3][capacity];
static double sampledTime=-1.;
inline void init(){
    sampledTime=-1.;
    for(int i=0;i<stationCount;++i){
        double t=i*2.,p=pressure(path(t).p.len()-R-deck);
        Gas::solve(t,p,1);
        auto entry=[](int k){
            return S{Gas::abscissa(k),2515.*Gas::tube[2][k].y,Gas::tube[0][k].x};
        };
        int k=1;
        for(int j=0;j<ages;j++){
            while(k<Gas::count-1&&Gas::tube[0][k].w<dt*j)++k;
            double u=ramp(Gas::tube[0][k-1].w,Gas::tube[0][k].w,dt*j);
            warm[i][j]=blend(entry(k-1),entry(k),u);
        }
    }
}
inline S section(double birth,double age){
    double t=clamp(.5*birth,.0,stationCount-1),q=clamp(age/dt,.0,ages-1);
    int i=int(mn(t,stationCount-2)),j=int(mn(q,ages-2));
    return blend(blend(warm[i][j],warm[i][j+1],q-j),blend(warm[i+1][j],warm[i+1][j+1],q-j),t-i);
}
// Mixing ratio wrt dry air. Use different saturation curves for ice and
// liquid. Ice uptake in the dry lower stratosphere is especially uncertain.
inline double saturation(double p,double T){
    double tc=mn(T,330.)-273.15;
    double es=611.2*exp(tc<0.?22.46*tc/(272.62+tc):17.67*tc/(243.5+tc));
    return .622*es/mx(.1*p,p-es);
}
inline double condensed(Air a,double mass,double age){
    if(a.temperature>248.||mass<.00001)return .0;
    double ambient=a.humidity*saturation(a.p,a.temperature);
    double latent=0.;
    // Integrate over the range of local dilution fractions in a Gaussian
    // cross section. Entrainment cools outer filaments first. Latent heat
    // released in the update limits the local supersaturation.
    for(int j=0;j<12;j++){
        double f=mass*((j+.5)/12.);
        double q=ambient+.332*f;
        double T=a.temperature+f*3460.;
        double lo=0.,hi=mx(.0,q-saturation(a.p,T));
        if(hi<1.e-9)continue;
        for(int it=0;it<6;it++){
            double m=.5*(lo+hi);
            if(q-m>saturation(a.p,T+m*2790.))lo=m;
            else hi=m;
        }
        latent+=.5*(lo+hi)/f;
    }
    return (latent/12.)*(1.-exp(-2.245*age));
}
struct Knot{
    V p,normal;
    double born,radius,age,heat,phase,fade;
};
static Knot node[capacity];
inline Knot travel(double birth,double t){
    double age=t-birth;
    S s=section(birth,age);
    auto rocket=stack(birth);
    V v=velocity(birth);
    double h=rocket.p.len()-R;
    auto air=sounding(h);
    double scale=air.p/101325.;
    double old=mx(.0,age-handoff);
    // As the jet breaks down into a passive tracer its excess momentum
    // decays with the square of the entrained radius. The time integral
    // has a closed form and can be evaluated in any playback direction.
    double tau=.514*pow(mx(.018,scale),-.246);
    double slip=old/(1.+old/tau);
    double ballistic=mn(handoff,age)+slip;
    double distance=s.distance+s.v*slip;
    double drift=age-ballistic;
    V p=rocket.p+v*ballistic-rocket.r.y*distance;
    p+=sounding(p.len()-R).wind*drift;
    double rise=3.37*drift-5.7*(1.-exp(-drift*3.37/5.7));
    double lowPoint=rocket.p.y+v.y*(handoff+tau)-rocket.r.y.y*(s.distance+s.v*tau)-R;
    p+=Y*rise*smooth(-42.,82.,lowPoint);
    double pitch=mn(.95,v.len()/s.v);
    double width=4.23+.671*s.w;
    double expansion=(1.-.63*pitch)*.037*s.v*slip;
    // Crosswind shear, large-scale turbulent diffusion and buoyancy.
    double shear=(sounding(p.len()-R+width).wind-sounding(p.len()-R-width).wind).len();
    double sigma=root(sq(width+expansion)+24.*drift+sq(shear*drift*.37));
    double fade=smooth(111.,95.,birth)*smooth(87.,16.,age)*smooth(15.,82.,p.len()-R);
    double glow=exp(-mx(0.,distance-127.)*.012);
    double phase=-.473*birth-.000857*(rocket.p.dot(Y+X*.45)-R)+.0021*distance;
    return {p,{},birth,sigma,age,glow,phase+.053,fade*smooth(92.,233.,distance)};
}
static int count;
inline int sample(double t,V eye){
    // Camera-only motion changes the origin, not the plume's trajectory.
    // Rebase from world doubles every time to avoid accumulating drift.
    if(t==sampledTime&&t>9.){
        for(int i=0;i<count;i++)curve[0][i].set(node[i].p-eye,node[i].radius);
        return count;
    }
    sampledTime=t;
    count=0;
    if(t<=9.||t>=198.)return 0;
    double age=mx(.034,t-111.);
    // Increase spacing with age. The endpoint planes bisect the change
    // of tangent, making the bounds of successive integrals coincident.
    while(age<87.&&count<capacity&&t-age>=8.3){
        auto q=travel(t-age,t);
        node[count++]=q;
        double speed=velocity(q.born).len();
        age+=age<.301?.019:mn(.742,mn(age*.157+.018,134./mx(80.,speed)));
    }
    if(count<2)return count=0;
    for(int i=0;i<count;i++){
        auto &a=node[i?i-1:0],&b=node[i],&c=node[i+1<count?i+1:i];
        b.normal=((b.p-a.p).unit()+(c.p-b.p).unit()).unit();
        // Conserve emitted mass per segment. Compute the on-axis mass
        // density of propellant in a Gaussian, and the cooling associated
        // with its dilution. Dry soot oxidation and cross sections are
        // effective optical parameters, not a detailed chemistry model.
        double length=(b.p-a.p).len()+(c.p-b.p).len();
        double lineMass=13220.*(a.born-c.born)/mx(length,.01);
        double density=lineMass/(PI*sq(b.radius));
        Air air=sounding(b.p.len()-R);
        double f=clamp(density*287.05*air.temperature/air.p);
        double ice=condensed(air,f,b.age);
        double soot=4.55/(1.+.583*b.age)+.417;
        double crystals=66.*ice;
        double sigma=(crystals+soot)*density*b.fade*(.688+.142*b.heat);
        double wet=crystals/(soot+crystals);
        curve[0][i].set(b.p-eye,b.radius);
        curve[1][i].set(b.normal,sigma);
        curve[2][i].set(b.phase,wet,b.heat,b.age);
    }
    return count;
}
} // namespace Wake
