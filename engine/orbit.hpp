#pragma once
// Two-body solver in the plane of motion. Angles are unwrapped to retain
// cumulative downrange through successive revolutions. No substeps on seek.
namespace Flight {
struct Arc{
    double r,theta,radial,rate;
};
struct Ellipse{
    double a,e,n,M0,f0;
    void set(double radius,double radial,double tangent,double period=0.){
        a=1./(2./radius-(sq(radial)+sq(tangent))/mu);
        if(period>0.){
            // Preserve the measured period and state at insertion. This
            // effective mean motion incorporates short-period perturbations.
            n=TAU/period;
            for(int i=0;i<4;i++)
                a-=(sq(n*a)*(2.*a/radius-1.)-sq(radial)-sq(tangent))/(2.*n*n*a*(3.*a/radius-1.));
        }else n=root(mu/(a*a*a));
        double c=1.-radius/a,s=radial*radius/(n*a*a);
        e=root(c*c+s*s);
        double E=atan2(s,c);
        M0=E-s;f0=trueAngle(E);
    }
    double trueAngle(double E)const{
        return atan2(root(1.-e*e)*sin(E),cos(E)-e)+TAU*flr((E+PI)/TAU);
    }
    Arc sample(double dt)const{
        double M=M0+n*dt,E=e>.9?.41:M;
        for(int i=0;i<(e>.9?9:3);i++)E-=(E-e*sin(E)-M)/(1.-e*cos(E));
        double r=a*(1.-e*cos(E));
        return {r,trueAngle(E)-f0,n*a*a*e*sin(E)/r,n*root(1.-e*e)*sq(a/r)};
    }
};

// A finite burn interpolates the radial and cross-track motion. Integrate
// the cubic angular-rate curve to maintain continuous position and velocity
// at both boundaries, including the interval from cutoff to injection.
constexpr double burnEnd=tliOff+.301, burnTime=burnEnd-restart;
constexpr double orbitPeriod=88.18*60.,meanMotion=TAU/orbitPeriod;
constexpr double gamma=7.36695*rad,coastR=6711964.,finalV=10834.31;
constexpr double bend=1.184*rad;
constexpr double nodeDrift=-.965*rad;
static Ellipse parking,transfer;
static Arc startArc,finishArc;
static double departureAngle;
static V burnUp,burnF,burnZ,coastUp,coastF;
static double launchLatitude2;

inline double quintic(double u,double from,double to,double v0,double v1,double a0,double a1){
    double d=to-from;
    double c3=d*10.-6.*v0-4.*v1-1.5*a0+.5*a1;
    double c4=-15.*d+8.*v0+7.*v1+1.5*a0-a1;
    double c5=d*6.-3.*v0-3.*v1-.5*a0+.5*a1;
    return from+u*(v0+u*(.5*a0+u*(c3+u*(c4+u*c5))));
}
inline double burnRadial(double u){
    double a0=.047,a1=sq(finishArc.rate)*finishArc.r-mu/sq(finishArc.r)+.62;
    return quintic(u,startArc.r,finishArc.r,burnTime*startArc.radial,burnTime*finishArc.radial,
                  a0*sq(burnTime),a1*sq(burnTime));
}
inline double bendAngle(double u){
    // The small change in plane is accumulated gradually over the burn.
    double rate=finishArc.rate*sin(bend)*burnTime;
    return (.338+.108*u)*rate*u*u;
}
inline double burnLongitude(double u){
    double finalRate=finishArc.rate*cos(bend)/cos(bendAngle(1.));
    double w0=startArc.rate,w1=finalRate;
    double a0=.923e-6*burnTime,a1=1.488e-6*burnTime;
    double delta=w1-w0;
    return burnTime*u*(w0+u*(.5*a0+u*((delta-(2.*a0+a1)/3.)+
                    u*(a0+a1-2.*delta)*.25)));
}
inline V burnDirection(double u){
    double d=burnLongitude(u),z=bendAngle(u);
    return (burnUp*cos(d)+burnF*sin(d))*cos(z)+burnZ*sin(z);
}
inline void initOrbits(){
    Path q=ascent(orbit);
    constexpr auto insert=boost[boostCount-1];
    double k=insert.range/R;
    double bearingRate=.02015*.79*pow(insert.range/2705730.,.79);
    double trackRate=insert.vr*(q.p.len()/R)*root(1.+sq(sin(k)*bearingRate/k));
    V tangent=q.fwd*trackRate+northAxis.cross(q.p)*omega;
    orbitUp=q.up;orbitF=tangent.unit();orbitZ=orbitF.cross(orbitUp).unit();
    launchLatitude2=sq(northAxis.dot(orbitUp));
    parking.set(q.p.len(),insert.vh,tangent.len(),orbitPeriod);
    transfer.set(coastR,finalV*sin(gamma),finalV*cos(gamma));
    startArc=parking.sample(restart-orbit);finishArc=transfer.sample(burnEnd-tli);
    double a=startArc.theta;
    burnUp=(orbitUp*cos(a)+orbitF*sin(a)).rotate(northAxis,nodeDrift);
    burnF=(orbitF*cos(a)-orbitUp*sin(a)).rotate(northAxis,nodeDrift);
    burnZ=burnF.cross(burnUp);
    departureAngle=a+burnLongitude(1.);
    coastUp=burnDirection(1.);
    V dv=burnF*cos(burnLongitude(1.))-burnUp*sin(burnLongitude(1.));
    coastF=dv*cos(bend)+dv.cross(coastUp)*sin(bend);
}
inline Path path(double t){
    if(t<orbit)return ascent(t);
    double dt=t-orbit,u=clamp((t-restart)/burnTime);
    double phase,radius;
    V up,fwd;
    if(t<restart){
        Arc a=parking.sample(dt);
        phase=a.theta;radius=a.r;
        double drift=nodeDrift*smooth(orbit,restart,t);
        up=(orbitUp*cos(phase)+orbitF*sin(phase)).rotate(northAxis,drift);
        fwd=(orbitF*cos(phase)-orbitUp*sin(phase)).rotate(northAxis,drift);
    }else if(t<burnEnd){
        phase=startArc.theta+burnLongitude(u);
        radius=burnRadial(u);up=burnDirection(u);
        fwd=(burnDirection(u+.00001)-burnDirection(u-.00001)).unit();
    }else{
        Arc a=transfer.sample(t-tli);
        double angle=a.theta-finishArc.theta;
        phase=departureAngle+angle;radius=a.r;
        up=coastUp*cos(angle)+coastF*sin(angle);
        fwd=coastF*cos(angle)-coastUp*sin(angle);
    }
    up=up.rotate(northAxis,-omega*dt);fwd=fwd.rotate(northAxis,-omega*dt);
    double drift=nodeDrift*smooth(orbit,restart,t);
    double range=boost[boostCount-1].range+R*(phase+(omega*dt-drift)*orbitZ.dot(northAxis));
    double pitch=PI/2.-.14*rad*smooth(730.,orbit,t)
        -(.007+.036*u)*smooth(restart-190.,restart,t)+.043*smooth(tli,tli+180.,t);
    return {up*radius,up,fwd,range,pitch};
}
inline double reportedHeight(V p,double range,double t){
    // The render sphere is mean-radius. The flight report uses an oblate
    // reference surface, with a different radius at each subvehicle point.
    double bias=t<orbit?928.*sq(clamp(range/2634000.)):
        928.+21421.*(launchLatitude2-sq(northAxis.dot(p.unit())));
    return mx(0.,p.len()-R-deck-bias);
}
} // namespace Flight
