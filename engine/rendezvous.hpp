#pragma once
// Relative motion of Columbia. Positions and velocities are resolved in
// the inertial basis held by the S-IVB, with the origin on the reference
// conic. The small differential gravitational acceleration is retained.
namespace Flight::Rendezvous {
constexpr double dt=.1;
constexpr int count=int((dock-separate)/dt+.5);
constexpr double seating=.148;
constexpr double contact=LMport+(CMport-pivot[COLUMBIA])+seating;
constexpr V closing{0.,-.03048,0.};    // estimated 0.10 ft/s at contact
constexpr double retreat=7.1,reverse0=151.,reverse1=166.,brake0=316.,brake1=322.7;
// MSC-00171 pp. 4-2 and 8-1/2 give 0.1 ft/s, 4 inches of
// eccentricity, no transverse velocity and six to eight seconds for
// the gas stroke. The azimuth and compliance are reconstructions.
constexpr V approachAxis{.6,0.,-.8};
constexpr double miss=.1016;
constexpr double slope=(.46-socketRadius)/(funnelLip-socketY);
constexpr double sink=socketY-(LMport+seating+CMport-probeBase-probeReach);
constexpr double clearance=socketRadius-.033-.0035-slope*sink;
constexpr double stroke=7.,settle=3.;
static_assert(sink>.0199&&sink<.0201&&clearance>.017&&clearance<.02);
// Radial constraint of the guide cone. A compliant contact band rounds
// the change in velocity as the tip begins to ride on the drogue.
inline State guide(State s){
    double limit=clearance+slope*(s.p.y-contact);
    double r=approachAxis.dot(s.p),v=approachAxis.dot(s.v);
    double compression=r-limit;
    constexpr double band=.006;
    if(compression<=-band)return s;
    double f=clamp((compression+band)/(2.*band));
    double dx=compression>band?compression:band*f*f;
    return {s.p-approachAxis*dx,s.v-approachAxis*(f*(v-slope*s.v.y))};
}
// From latch engagement, a critically damped axial and transverse
// coupling absorbs closing speed. The capture head stays fixed. After
// settling the retract cylinder draws the hard-dock faces together.
inline State captured(double t){
    double a=t-dock;
    if(a>=settle+stroke)return {Y*(contact-seating),{}};
    constexpr double decay=2.68;
    double e=exp(-decay*a);
    double x=clearance;
    double v=closing.y*slope+decay*x;
    V q=approachAxis*(x+v*a)+closing*a;
    V dq=approachAxis*v+closing;
    double u=ramp(0.,settle,a);
    double w=1.-ease(u),dw=-6.*u*(1.-u)/settle;
    double p=ramp(settle,settle+stroke,a);
    return {Y*(contact-seating*ease(p))+q*(w*e),
        Y*(-6.*seating*p*(1.-p)/stroke)+(dq*w+q*(dw-decay*w))*e};
}
static State relative[count+1];
static V gravityCenter[count];
static V reversal,braking;
inline V force(double u){
    if(u>=0&&u<retreat)return V{.00323,.21336,-.0021}/retreat;
    if(u>=reverse0&&u<reverse1)return reversal;
    if(u>=brake0&&u<brake1)return braking;
    return {};
}
inline V gravity(V p){return p*(-mu/(p.len2()*p.len()));}
inline void integrate(){
    relative[0]={Y*pivot[COLUMBIA],{}};
    for(int i=0;i<count;i++){
        State s=relative[i];
        V p=gravityCenter[i];
        V a=gravity(p+s.p+s.v*(dt*.5))-gravity(p)+force((i+.5)*dt);
        relative[i+1]={s.p+(s.v+a*(dt*.5))*dt,s.v+a*dt};
    }
}
inline void init(){
    for(int i=0;i<count;i++){
        double t=separate+dt*(i+.5);
        gravityCenter[i]=holdECI.inverse(toECI(path(t).p,t));
    }
    // Differential correction of two finite thrust intervals. Solve the
    // position AND the contact rate at the capture plane. Reintegrating
    // corrects the impulse estimate for the gravity gradient.
    reversal=braking={};
    double a=dock-separate-.5*(reverse0+reverse1);
    double b=dock-separate-.5*(brake0+brake1);
    for(int pass=0;pass<4;pass++){
        integrate();
        V dv=closing-relative[count].v;
        V dp=Y*contact+approachAxis*miss-relative[count].p;
        V first=(dp-dv*b)/(a-b);
        reversal+=first/(reverse1-reverse0);
        braking+=(dv-first)/(brake1-brake0);
    }
}
inline State sample(double t){
    if(t<=separate)return relative[0];
    if(t>=dock)return captured(t);
    double x=(t-separate)/dt;
    int i=int(mn(x,count-1));
    auto a=relative[i],b=relative[i+1];
    V v=mix(a.v,b.v,x-i);
    State state{a.p+(a.v+v)*(.5*dt*(x-i)),v};
    return t<dock-5.?state:guide(state);
}
inline double turnFraction(double t,double begin,double finish,double rampTime){
    // Constant angular acceleration to a rate plateau, then brake.
    double span=finish-begin,u=clamp(t-begin,0.,span),k=span-rampTime;
    if(u<rampTime)return .5*sq(u)/(k*rampTime);
    if(u>k)return 1.-.5*sq(span-u)/(k*rampTime);
    return (u-.5*rampTime)/k;
}
inline Basis rotation(double time){
    if(time<=separate)return {};
    // The mission report describes brief manual pitch starts and holds
    // before the sustained pitch/roll. Pulse timing here is reconstructed.
    double u=time-separate;
    double pitch=rad*(4.2*turnFraction(u,20.,26.,1.8)+6.3*turnFraction(u,36.,44.,1.7)
                +5.5*turnFraction(u,52.,59.,1.9)+164.*turnFraction(u,66.,154.,6.));
    double roll=rad*(-60.*turnFraction(u,54.,145.,9.)-2.*smooth(dock-34.,dock,time));
    return Basis::around(Z,pitch)*Basis::around(Y,roll);
}
inline Pose ship(Pose reference,double time){
    if(time<separate)return reference;
    Basis r=rotation(time);
    return reference.then(sample(time).p-r*(Y*pivot[COLUMBIA]),r);
}
inline V velocityDelta(double t){
    return toECEF(holdECI*sample(t).v,t);
}
} // namespace Flight::Rendezvous
