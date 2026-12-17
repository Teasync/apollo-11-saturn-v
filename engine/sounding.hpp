#pragma once
#include "math.hpp"

namespace Flight {
// NOAA NCEI IGRA 2, USM00074794 Cape Kennedy, nominal 1969-07-16 14Z.
// The weather balloon and launch are separated in time and space. Missing
// humidity is interpolated below 12.4 km and faded above the last report.
// geopotential metres, Pa, Celsius, relative humidity, meteorological
// direction in degrees from north, speed in m/s.
struct Level {double z,p,c,rh,bearing,speed;};
constexpr Level radiosonde[]={
    {3,102000,29.8,.73,180,1},{177,100000,27.7,.73,205,6},
    {1600,85000,18.4,.66,197,5},{3234,70000,8.1,.535,203,6},
    {5925,50000,-8.6,.33,219,8},{7625,40000,-17.9,.55,246,5},
    {9712,30000,-33.2,.42,306,6},{10968,25000,-43.1,.31,295,7},
    {12433,20000,-55.7,.36,302,7},{14207,15000,-68.3,.14,295,6},
    {16626,10000,-67.8,.04,103,8},{18788,7000,-63.8,0,88,12},
    {20868,5000,-60.6,0,94,18},{24112,3000,-51.4,0,99,21},
    {26778,2000,-47.0,0,73,17},{31409,1000,-41.4,0,107,32},
    {33861,700,-34.4,0,95,32}
};
struct Air {
    double p,temperature,humidity;
    V wind;
    double sound()const{return root(1.4*287.05*temperature);}
};
inline Air sounding(double h){
    constexpr int n=sizeof(radiosonde)/sizeof(Level);
    double z=h/(1.+h/6356766.);
    int i=1;
    while(i<n-1&&z>radiosonde[i].z)++i;
    Level a=radiosonde[i-1],b=radiosonde[i];
    double f=ramp(a.z,b.z,z);
    auto air=[](Level l){return V{-sin(l.bearing*rad),0.,cos(l.bearing*rad)}*l.speed;};
    double p=a.p*exp(log(b.p/a.p)*f);
    if(z>b.z)p*=exp((b.z-z)/7160.);
    return {p,273.15+lerp(a.c,b.c,f),lerp(a.rh,b.rh,f),mix(air(a),air(b),f)};
}
} // namespace Flight
