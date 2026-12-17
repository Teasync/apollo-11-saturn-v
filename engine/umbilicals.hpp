#pragma once
#include "math.hpp"

// Planes from the S-IC nozzle exits. The tower and vehicle share a local
// frame until first motion. Service numbering and the release sequence
// follow Apollo Flight Journal, Saturn V Step-by-Step, appendix D.
// Hinge speeds, stop damping and the positions of individual fittings
// are reconstructed for the animation.
namespace Flight {
// Earth-fixed local axes are east, up, south. The launch platform is
// built in west/up/north axes with the tower in its positive Z half.
constexpr Basis padBasis{-X,Y,-Z};
constexpr double towerZ=24.384;
constexpr double armsY[]={20.67,40.07,44.97,50.04,65.34,73.09,84.17,96.16,99.61};
constexpr double armRelease[]={-30.,-16.2,-43200.,.52,.52,.52,.52,.52,-300.};
constexpr double skinRadius[]={5.047,5.047,5.047,5.047,5.047,3.338,3.338,1.956,1.723};
constexpr double swingSpeed[]={5.05,4.64,5.1,2.92,3.02,3.09,3.14,3.19,5.2};
inline V armMount(int i){return {i%2==0?-1.47:1.42,armsY[i],towerZ-7.28};}
inline double armSpan(int i){return armMount(i).z-skinRadius[i]-.669;}
inline double swing(int i,double t){
    double dt=t-armRelease[i];
    double u=ramp(.0,swingSpeed[i],dt);
    double s=1.-u;
    // Strong initial acceleration and a long, cushioned slowdown.
    double push=1.-s*s*s*(1.+3.*u);
    return push*(i%2?-.5:.5)*PI;
}
inline Pose armPose(int i,double t){
    return {armMount(i),Basis::around(Y,swing(i,t))};
}
inline V carrierSlip(int i,double t){
    return Z*(.724*smooth(.0,.294,t-armRelease[i]+.114));
}
inline Pose tailMount(int i){
    double a=i==0?PI-.431:i==1?.431:-.431;
    return {polar(a,7.971),Basis::around(Y,-a)};
}
constexpr V tailJoint{.0,4.184,.0};
inline Pose mastEnd(int i,double t){
    return tailMount(i).about(tailJoint,Z,-PI*.5*smooth(.357,.974,t));
}
constexpr V hoodPivot{.0,6.797,.0};
inline Pose visorPose(int i,double t){
    return tailMount(i).about(hoodPivot,Z,1.19*smooth(.926,1.434,t));
}
inline Pose shoeMount(int i){
    double a=PI-PI*.5*i;
    return {polar(a,7.982),Basis::around(Y,-a)};
}
constexpr V linkPin{-3.304,1.494,.0},shoePivot{-1.361,2.871,.0};
inline Pose linkPose(int i,double t){
    return shoeMount(i).about(linkPin,Z,-1.162*smooth(.30,.685,t));
}
inline Pose capPose(int i,double t){
    // AS-506 Flight Evaluation Report section 3.6.1 recorded the
    // protective hood of support number 1 remaining open after release.
    return shoeMount(i).about(shoePivot,Z,i==0?.0:1.481*smooth(.699,1.137,t));
}
struct DelugePort {
    V point,direction;
    int arm; // -1 on the stationary deck
};
inline DelugePort delugePort(int i){
    if(i<20){
        int arm=i/4+3,number=i%4;
        double side=number%2?-1.:1.;
        double forward=number<2?.32:.87;
        V p{1.193*side,.929,-armSpan(arm)*forward};
        return {p,V{side*.64,-.31,-.61}.unit(),arm};
    }
    int k=i-20;
    if(k<20){
        double side=k%2?-1.:1.;
        V p{18.16*side,.481,-11.43+(k/2)*4.82};
        return {p,V{-side,.504,.127*(k%3-1)}.unit(),-1};
    }
    if(k<25){
        return {{(k-22)*2.847,.493,-11.44},V{.0,.46,1.}.unit(),-1};
    }
    return {{(k-26.5)*3.84,.495,13.224},V{.0,.618,-1.}.unit(),-1};
}
} // namespace Flight
