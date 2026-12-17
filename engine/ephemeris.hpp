#pragma once
// Included by flight.hpp after definition of the launch reference frame.
// DE441 apparent positions from the launch site, transformed to geocentric
// inertial coordinates in tools/ephemeris.py. Distances in kilometres.
namespace Flight {
struct Celestial {
    V solar,moon,pole,meridian;
};
constexpr Celestial ephemeris[]={
#include "ephemeris.inc"
};
inline Celestial skyAt(double t){
    double x=(t+60.)/600.;
    int i=int(clamp(flr(x),0.,25.));
    double f=x-i;
    const auto &a=ephemeris[i],&b=ephemeris[i+1];
    return {mix(a.solar,b.solar,f).unit(),mix(a.moon,b.moon,f),
            mix(a.pole,b.pole,f).unit(),mix(a.meridian,b.meridian,f).unit()};
}
inline V sunAt(double t,V eye){
    return (toECEF(skyAt(t).solar,t)-eye/1.52046e11).unit();
}

// The vehicle can be in light while the camera is in darkness. Integrate
// transmission at the subject over a finite solar disc. Each strip passes
// through a different column of air with Rayleigh, aerosol and ozone losses.
// The straight-ray solution neglects refraction at very low grazing altitudes.
inline V grazingSun(V p,V sun){
    double r=p.len()*.001;
    if(r<6390.)return white;
    double m=p.dot(sun)*.001/r;
    if(m>=0.)return white;
    double tangent=r*root(mx(0.,1.-m*m))-6371.;
    double d=-m*r,alpha=.004575;
    if(tangent>d*alpha+98.)return white;
    if(tangent<-d*alpha-.25)return {};
    constexpr int strips=31;
    V total{};
    double area=0.;
    for(int i=0;i<strips;i++){
        double x=2.*(i+.5)/strips-1.;
        double chord=root(1.-x*x);
        // Linear limb darkening integrated along the chord.
        double w=chord*(.411+.589*PI*.25*chord);
        area+=w;
        double a=x*alpha;
        double b=(tangent+6371.)*cos(a)+d*sin(a);
        if(b<=6371.)continue;
        constexpr int slices=58;
        double near=mn(1200.,root(mx(0.,r*r-b*b)));
        double beyond=root(mx(0.,sq(6471.)-b*b));
        double dt=(near+beyond)/slices;
        V mass{};
        for(int k=0;k<slices;k++){
            double h=root(sq(b)+sq(dt*(k+.5)-near))-6371.;
            mass+=V{exp(-h/8.),exp(-h/1.18),mx(0.,1.-mag(h-25.)/15.)};
        }
        V tau=(V{.005802,.013558,.03310}*mass.x+white*(.0040544*mass.y)+
               // Broad-band effective cross sections at the film layers.
               V{.000433,.000718,.000283}*mass.z)*dt;
        total+=V{exp(-tau.x),exp(-tau.y),exp(-tau.z)}*w;
    }
    return total/area;
}
} // namespace Flight
