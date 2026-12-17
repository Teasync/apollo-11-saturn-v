#pragma once
// The three angles on Houston's 001:44:30 TLI PAD are gimbal readings
// relative to the launch platform. Convert the inner, middle and outer
// gimbals in that order. Local geometry uses Y along the nose, X
// toward the ground in parking orbit, and Z to complete the triad.
inline Basis platformFrame(double roll,double pitch,double yaw){
    Basis platform{course,ortho,-Y};
    Basis csm=platform*Basis::around(Y,pitch*rad)*Basis::around(Z,yaw*rad)*Basis::around(X,roll*rad);
    return {-csm.z,csm.x,-csm.y};
}
namespace Slew {
constexpr int intervals=1024;
constexpr double dt=(hold-approachAttitude)/intervals;
static Basis trajectory[intervals+1];
static double residual;
// Approximate, not engineering telemetry. Rate envelopes read from
// AS-506 flight evaluation, fig. 11-17. Rates are relative to the
// estimated rest level of each pen (zero levels fitted to the two
// attitude constraints), in degrees/s. RCS jitter is omitted.
struct Reading{double t,pitch,yaw,roll;};
constexpr Reading history[]={
    {11103.9, -0.033,  0.000,  0.000},
    {11106,  0.160,  0.400, -0.530},
    {11113,  0.560,  0.730, -0.680},
    {11124,  0.568,  0.794, -0.618},
    {11137,  0.414,  0.844, -0.491},
    {11148,  0.157,  0.852, -0.406},
    {11153,  0.002,  0.850, -0.327},
    {11157, -0.060,  0.842, -0.318},
    {11160,  0.180,  0.864, -0.315},
    {11165,  0.329,  0.836, -0.312},
    {11169,  0.383,  0.873, -0.308},
    {11175,  0.350,  0.870, -0.300},
    {11184,  0.334,  0.515, -0.296},
    {11214,  0.207,  0.553, -0.280},
    {11217,  0.100,  0.518, -0.283},
    {11231, -0.154,  0.542, -0.272},
    {11253, -0.308,  0.531, -0.270},
    {11257, -0.340,  0.523, -0.734},
    {11261, -0.346,  0.495, -0.763},
    {11267, -0.174,  0.084, -0.779},
    {11271, -0.038, -0.018, -0.756},
    {11280,  0.000,  0.000, -0.775},
    {11321,  0.000,  0.000, -0.825},
    {11325,  0.000,  0.000, -0.869},
    {11327,  0.000,  0.000, -0.834},
    {11331,  0.000,  0.000, -0.282},
    {11340,  0.000,  0.000, -0.003},
    {11349,  0.000,  0.000,  0.051},
    {11360,  0.000,  0.000,  0.000},
};
inline void init(Basis start,Basis target){
    trajectory[0]=start;
    int next=1;
    for(int i=1;i<=intervals;i++){
        double t=approachAttitude+(i-.5)*dt;
        while(t>history[next].t)next++;
        auto first=history[next-1],last=history[next];
        double f=ramp(first.t,last.t,t);
        V rate=mix({first.yaw,first.roll,first.pitch},{last.yaw,last.roll,last.pitch},f);
        trajectory[i]=trajectory[i-1]*Basis::around(rate.unit(),rad*dt*rate.len());
    }
    // The integrated chart is only degree-accurate. Spread its small
    // rotation error over the manoeuvre with zero endpoint derivatives.
    auto q=trajectory[intervals];
    V axis=q.x.cross(target.x)+q.y.cross(target.y)+q.z.cross(target.z);
    residual=atan2(axis.len(),q.x.dot(target.x)+q.y.dot(target.y)+q.z.dot(target.z)-1.);
    for(int i=1;i<intervals;i++){
        double u=smooth(0.,double(intervals),double(i));
        trajectory[i]=trajectory[i].turn(axis.unit(),u*residual);
    }
    trajectory[intervals]=target;
}
inline Basis sample(double t){
    double pos=(t-approachAttitude)/dt;
    int i=int(clamp(pos,0.,double(intervals-1)));
    auto a=trajectory[i],b=trajectory[i+1];
    V y=mix(a.y,b.y,pos-i).unit(),z=mix(a.x,b.x,pos-i).cross(y).unit();
    return {y.cross(z),y,z};
}
} // namespace Slew
