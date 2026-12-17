#pragma once
#include "grid.hpp"
// Bulk moist-air closure for the mixed, subsonic plume at the pad.
// Mixing ratios are kg water / kg dry carrier, enthalpies kJ/kg.
// See ASHRAE Fundamentals ch. 1, humidity ratio and enthalpy, and
// MetPy saturation_mixing_ratio. The steam and heat source strengths
// are effective visual parameters, independent of the engine gas table.
namespace Steam{
using namespace Flow;
inline float vaporPressure(float c){
    return 611.2f*expf(17.67f*c/(c+243.5f));
}
inline float ratio(float p,float pw){
    return .62198f*pw/(p-pw);
}
inline float enthalpy(float c,float vapor,float liquid){
    return 1.006f*c+vapor*(2501.f+1.86f*c)+liquid*4.186f*c;
}
struct Environment{
    float p,c,background,h0;
    // Tabulate saturation by level. Linear interpolation keeps the solve
    // monotone even in the steep part of the phase boundary.
    float saturation[221];
    void set(float pressure,float kelvin,float humidity){
        p=pressure;c=kelvin-273.15f;
        background=ratio(p,humidity*vaporPressure(c));
        h0=enthalpy(c,background,0.f);
        for(int i=0;i<=220;i++){
            float ps=min(.97f*p,vaporPressure(.5f*i-15.f));
            saturation[i]=ratio(p,ps);
        }
    }
    float sat(float temperature)const{
        float index=clamp((temperature+15.f)*2.f,.0f,219.999f);
        int k=int(index);
        return saturation[k]+(saturation[k+1]-saturation[k])*(index-k);
    }
    float equilibrium(float energy,float total)const{
        // Try the all-vapour state first. Condensation releases latent heat,
        // so the saturated solution is warmer at fixed total enthalpy.
        float lo=(energy-2501.f*total)/(1.006f+1.86f*total);
        if(lo>=95.f||sat(lo)>=total)return 0.f;
        lo=max(lo,-15.f);
        float hi=95.f;
        for(int i=0;i<11;i++){
            float t=.5f*(lo+hi),w=min(total,sat(t));
            if(enthalpy(t,w,total-w)<energy)lo=t;else hi=t;
        }
        return max(0.f,total-sat((lo+hi)*.5f));
    }
    float evolve(float heat,float loading,float liquid,float dt)const{
        if(loading<.001f)return .0f;
        float extra=.188f*max(.0f,loading);
        float h=h0+4.186f*c*extra+543.f*heat;
        float target=equilibrium(h,background+extra);
        float rate=target>liquid?8.623f:18.91f;
        return clamp(liquid+(target-liquid)*min(1.f,dt*rate),.0f,extra+background);
    }
};
// Large drops precipitate out quickly, while small drops have a high
// cross section per unit mass. Retain dry, absorbing combustion products.
inline float aerosol(float carrier,float heat,float products,float liquid){
    float dry=.063f+.312f*window(.022f,.417f,products);
    float drops=liquid/(liquid+.00244f);
    float spray=window(.248f,.812f,heat)*window(.09f,.49f,products);
    return carrier*(dry+1.094f*drops+.285f*spray);
}
}

