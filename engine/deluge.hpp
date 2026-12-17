#pragma once
#include "atmospherics.hpp"

// Liquid leaving the swing arms and the 29 outlets on the mobile launcher.
// The large steam cloud and the flow in the trench are separate grid solves.
// Between the moving hardware and the steam, use ballistic parcels. A
// closed-form drag step with gravity keeps their paths identical on seeks.
namespace Deluge {
using namespace Renderer;
constexpr int limit=24576;
static Effects::Splat parcels[limit];
static int count;
inline V stem(DelugePort a,double time){
    V p=a.arm<0?a.point:armPose(a.arm,time)*a.point;
    return padBasis*p;
}
struct Outlet {
    DelugePort port;
    V ambient,drive;
    double start;
};
static Outlet outlets[49];
inline void init(){
    for(int i=0;i<49;i++){
        DelugePort a=delugePort(i);
        bool arm=a.arm>=0;
        double start=(arm?.0:2.)+(hash32(i+136)>>8)*(.177/16777216.);
        V ambient=sounding(arm?armsY[a.arm]+deck:deck).wind;
        outlets[i]={a,ambient,padBasis*a.direction,start};
    }
}
// Adjacent frames share almost all their emission history. Keep only
// one lifetime of releases per port, including the inherited arm motion.
// The exact index and rate make a seek or a quality switch safe.
struct Release {
    V p,v,wind;
    double time,head,drag;
    u32 seed,key;
};
constexpr int window=512;
static_assert(window>151*3.263+2);
static Release history[49][window];
inline const Release& emission(int i,int k,int rate){
    Release &slot=history[i][k%window];
    u32 key=u32(rate)*4096u+u32(k);
    if(slot.key==key)return slot;
    const auto &source=outlets[i];
    auto a=source.port;
    bool arm=a.arm>=0;
    Rng rng{hash32(u32(k)+38503u*(i+7u))};
    double start=source.start,release=start+(k+rng.get())/rate;
    double head=smooth(start,start+.228,release)*smooth(21.6,16.28,release);
    V d=source.drive,p=padBasis*a.point,inherit{};
    if(arm){
        Pose armFrame=armPose(a.arm,release);
        p=padBasis*(armFrame*a.point);
        d=padBasis*(armFrame.r*a.direction);
        if(release>.47&&release<4.1)
            inherit=(stem(a,release+.01)-stem(a,release-.01))*50.;
    }
    V tangent=d.cross(Y).unit(),up=tangent.cross(d);
    V direction=(d+tangent*rng.get(-.471,.471)+up*rng.get(-.191,.213)).unit();
    double speed=arm?9.83:16.6;
    V v=inherit+direction*(speed*rng.get(.798,1.15)*root(head));
    double drag=arm?rng.get(.477,1.45):rng.get(.229,1.02);
    V wind=source.ambient+V{rng.get(-.47,.47),0.,rng.get(-.57,.57)};
    slot={p,v,wind,release,head,drag,rng.n,key};
    return slot;
}
inline int emit(){
    count=0;
    double t=scene.t;
    if(t<0.||t>=25.||(cam.eye-pad).len()>9400.||!visible(pad+Y*46.,98.))return 0;
    // Even the widest parcel fades by age 3.21. A 500 m envelope
    // covers the arms, their tip velocity, wind and the full fall.
    constexpr double largest=(.039+.081+.111*3.21)*1.179;
    if(cam.meterPixels*largest<.121*(cam.dir.dot(pad-cam.eye)-500.))return 0;
    const int rate=controls.quality>2.?151:controls.quality>1.?114:63;
    double until=mx(.0,t-3.263);
    double under=(scene.body[0].p-pad).y;
    for(int i=0;i<49;i++){
        DelugePort a=outlets[i].port;bool arm=a.arm>=0;
        double start=outlets[i].start;
        if(t<=start)continue;
        V fixed=stem(a,t);
        if(!visible(pad+fixed,arm?49.:32.))continue;
        int first=int(flr((mx(start,until)-start)*rate));
        int last=int(flr((mn(21.7,t)-start)*rate));
        for(int k=first;k<=last;k++){
            const auto &[p,v,wind,release,head,drag,seed,key]=emission(i,k,rate);
            double age=t-release;
            if(age<=.0||age>3.253||head<.001)continue;
            Rng rng{seed};
            V plumb=V{p.x,.0,p.z}.unit();
            V air=wind+plumb*(6.8*smooth(184.,12.,under)*smooth(26.,8.,p.y));
            V terminal=air-Y*(9.81/drag);
            double decay=exp(-age*drag),dt=(1.-decay)/drag;
            V pos=p+terminal*age+(v-terminal)*dt;
            if(pos.y<.017||pos.x*pos.x+pos.z*pos.z<sq(5.103))continue;
            V velocity=terminal+(v-terminal)*decay;
            double opacity=arm?.075:.132;
            double breakup=1.-exp(-1.68*age);
            double radius=(.039+breakup*(.081+.111*age))*rng.get(.348,1.179);
            double density=opacity*head*sq(.128/radius)*(120./rate)*smooth(3.21,1.146,age);
            V delta=pad-cam.eye+pos;
            double forward=cam.dir.dot(delta);
            if(forward<=.0||density<.001||cam.meterPixels*radius<forward*.121)continue;
            if(count>=limit)return count;
            auto& q=parcels[count++];
            double smear=mn(9.1,1.+(.024*velocity.len()+.096)/radius);
            q.location.set(delta,radius);
            q.data.set(mn(.694,density),rng.get(),-1.,smear);
            q.axis.set(velocity.unit());
        }
    }
    return count;
}
} // namespace Deluge
