#pragma once
#include "flight.hpp"

// Reduced-order jet dynamics for the visual simulation. Integrate a
// representative stream tube through the ambient air, then sample each
// chamber at the retarded time of each section. No persistent framebuffer
// or previous-frame clock enters the solve.
namespace Gas {
using namespace Flight;
constexpr int count=384,rows=5;
static F4 tube[rows][count];
static double spread,plumeLength,drive,backflow;
inline double abscissa(int i){
    // Downstream distance in metres. Concentrate samples near the exits.
    double a=double(i)/(count-1);
    return 26.*a+614.*a*a;
}
struct Flow {
    double jet=1.,slope=0.,air=0.,heat=0.,oxidized=0.,mix=0.,age=0.;
    double speed=1.,entrained=0.,shroud=1.,shift=0.,out=0.;
};
inline void solve(double t,double pressureRatio,int stage){
    // A camera turn can change visibility without changing the nozzle
    // state. Require an exact match, including the ambient pressure.
    static double lastTime,lastPressure;
    static int lastStage;
    if(plumeLength>0.&&t==lastTime&&stage==lastStage&&pressureRatio==lastPressure)return;
    lastTime=t;lastStage=stage;lastPressure=pressureRatio;
    const bool first=stage==1,one=stage==5;
    const double atmosphere=clamp(pressureRatio),alt=1.-pow(atmosphere,.309);
    const double r0=first?1.858:1.016;
    const double v0=first?2515.:3891.;
    const double base=first?.673:.286,ambient=atmosphere/base;
    const double exponent=first?1.222:1.209;
    const double separation=one?.0:first?4.47:2.64;
    const double entrain=pow(atmosphere,.388)*.0053;
    const double entrainMix=pow(atmosphere,.29);
    const double relax=.163*entrainMix+.011;
    const double shear=first?.068:.104;
    double previous=0.;
    Flow s;
    s.jet=r0;
    s.slope=first?.048:.088;
    s.heat=first?2080.:1370.;
    spread=0.;plumeLength=0.;drive=0.;
    backflow=first?smooth(.128,.0027,atmosphere):0.;
    for(int i=0;i<count;i++){
        double x=abscissa(i);
        int n=1+int((x-previous)*2.);
        double dx=(x-previous)/n;
        for(int j=0;j<n;j++){
            double y=previous+(j+.5)*dx;
            // Pressure work on the expanding stream. At low altitude
            // ambient compression reverses the radial motion. Radial
            // mixing progressively damps the train of compressions.
            double area=sq(s.jet/r0);
            double p=pow(area,-exponent);
            double radial=(p-ambient)*area*.119/(s.jet*sq(mx(.456,s.speed)));
            double dilution=1./(1.+s.air);
            double damping=relax+shear/(r0+s.mix)+.042*mag(s.slope);
            s.slope+=dx*(radial-damping*s.slope);
            s.jet=mx(.484*r0,s.jet+s.slope*dx);
            // Normalized axial momentum and enthalpy balance. Entrained
            // air is initially stationary in this local approximation.
            double wid=mn(8.,s.jet+s.mix);
            double dm=entrain*dx*wid/r0*s.speed*(.45+.55*smooth(1.,28.,y));
            double shortfall=1.-s.oxidized;
            double oxygen=dm*6.571;
            double burn=mn(oxygen,shortfall)*(1.-exp(-.2*y));
            double wallLoss=(s.heat-284.)*(.00032+.00059*entrainMix);
            double expansion=(s.heat-273.)*(exponent-1.)*2.*s.slope/s.jet;
            double convection=(292.-s.heat)*dm+.782*burn*1140.;
            s.heat+=dilution*(convection-wallLoss*dx)-expansion*dx*.67;
            s.oxidized+=burn;
            s.air+=dm;
            s.speed=(1.+.183*(1.-pow(mx(.01,p),.191)))/(1.+.704*s.air);
            s.age+=dx/(v0*s.speed);
            // Shear transport into the colder outer film and free stream.
            double intensity=(.33+.67*entrainMix)*(.708+.292*smooth(.0,8.,y));
            s.mix+=dx*shear*intensity*(1.+.181*s.air);
            s.shroud*=exp(-dx*(.239+.224*entrainMix+.046*s.air));
            // Neighbouring shear layers exchange lateral momentum. The
            // outboards are displaced as their inward lobes overlap.
            double overlap=one?0.:clamp((2.*s.jet-separation-s.shift)/r0);
            s.out+=dx*(.124*overlap*mx(0.,s.slope)-(.019+.42*entrainMix)*s.out);
            s.shift+=dx*s.out;
        }
        double gas=1./(1.+s.air);
        double w=s.jet+s.mix*.78;
        // The oblique collisions between expanding streams randomise part
        // of their lateral momentum. Transfer variance from the centroid
        // motion to the individual clouds. Preserve <r^2> and the mass
        // flux through every section, including after inboard cutoff.
        double dispersion=first?.119*smooth(.15,.002,atmosphere):.0;
        double freeAxis=separation+s.shift;
        double axis=separation+s.shift*(1.-dispersion);
        double extra=mx(.0,sq(freeAxis)-sq(axis));
        w=root(sq(w)+extra);
        double mix=clamp(1.-s.jet/root(sq(s.jet+s.mix)+extra));
        double rho=gas*sq(r0/w)/s.speed;
        double emission=t-s.age;
        auto engines=throttle(emission);
        // Retard each source independently. The S-IVB has only the centre
        // chamber. Keep all four off-axis slots at zero even when its
        // radial separation collapses to zero.
        double out=first?engines.f1:one?0.:engines.j2;
        double center=first?f1Power(emission,4):one?engines.j2s:
                      engines.j2*smooth(461.48,460.62,emission);
        if(out>.0001||center>.0001){
            plumeLength=x;drive=mx(drive,mx(out,center));
        }
        spread=mx(spread,(w*1.701+axis-separation-3.12)/mx(x,1.));
        tube[0][i].set(w,axis,mix,s.age);
        tube[1][i].set(s.heat,rho,s.oxidized,s.shroud);
        tube[2][i].set(s.slope,s.speed,gas,center);
        if(first)tube[3][i].set(f1Power(emission,0),f1Power(emission,1),f1Power(emission,2),f1Power(emission,3));
        else tube[3][i].set(out,out,out,out);
        tube[4][i].set(s.jet+s.mix*.78,freeAxis,alt,s.air);
        previous=x;
    }
}
} // namespace Gas
