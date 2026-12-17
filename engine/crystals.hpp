#pragma once
// Included inside Effects. The large sheets in atmospherics.hpp shed
// smaller grains. A packet is released by one local fracture. Each piece
// has its own area/mass ratio, departure angle, angular speed and clock.
namespace Crystals {
constexpr int platesFines=5120,packets=13312,perPacket=32;
struct Fracture{
    V origin,normal,tangent,velocity,breeze;
    double release,scale,spin;
};
static Fracture cloud[packets];
static bool ready;
inline void initialize(){
    Rng jitter{8712603};
    for(int i=0;i<packets;i++){
        // Nozzle start, release of the hold-downs and the following
        // shake of the stack each excite a fresh population.
        double h=jitter.get(24.38,38.33),a=jitter.get(0.,TAU);
        double e=jitter.get(-3.23,9.47);
        if(i%7<2)e=jitter.get(-3.09,-1.13);
        if(i%7==2)e=jitter.get(.11,1.79);
        if(i%8==0)h+=27.1;
        if(i%19==0)h=jitter.get(73.88,81.16);
        // Fine surface grains keep shedding as the accelerating tank
        // leaves the humid boundary layer of its own vent cloud.
        if(i>=platesFines){
            h=jitter.get(24.45,38.41);
            e=jitter.get(-2.43,9.54);
            if(i%4==0)e=jitter.get(.23,7.57);
        }
        Pose body=stack(e);
        V normal=body.r*polar(a),tangent=normal.cross(Y);
        double speed=jitter.get(.47,2.46);
        V p=body*polar(a,h>70.?3.341:5.105,h);
        V launch=velocity(e)+normal*speed+tangent*jitter.get(-.817,.817);
        V wind=sounding(p.y-R).wind;
        cloud[i]={p,normal,tangent,launch,wind,e,jitter.get(.63,1.27),jitter.get(9.3,33.)};
    }
    ready=true;
}
inline int draw(double t,V eye,int n){
    if(!ready)initialize();
    double m=cam.meterPixels;
    double d=cam.distance;
    if((eye-pad).len()>3400.||(d>190.&&m*.043<.17*(d-83.)))return n;
    int number=controls.quality>2.5?perPacket:controls.quality>1.5?22:7;
    for(int i=0;i<packets;i++){
        if(i>=platesFines&&controls.quality<1.5)break;
        const auto &f=cloud[i];
        double age=t-f.release;
        if(age<0.||age>=7.8)continue;
        // Bound a packet by the flight of its centre and the range of
        // terminal velocities. Decoding is independent of prior frames.
        V fall=f.breeze*.54+f.normal*.816-Y*8.61;
        V centre=f.origin+fall*age+(f.velocity-fall)*(.887*(1.-exp(-1.128*age)));
        double bound=1.38+age*(5.24+.018*f.velocity.len());
        if(!visible(centre,bound))continue;
        bool dust=i>=platesFines;
        if(dust&&m*.0213<(cam.dir.dot(centre-eye)-bound)*.204)continue;
        for(int j=0;j<number;j++){
            u32 id=i*perPacket+j;
            Rng r{hash32(172441u+id)};
            double dt=age-r.get()*.206;
            if(dt<0.||dt>7.52)continue;
            double a=r.get();
            double radius=f.scale*(.00383+.01578*a*a+.0125*sq(sq(a)));
            if(dust)radius*=.515;
            // A thin chip tumbles as it falls. Linear drag matched at
            // its terminal speed gives an analytic integral on random seek.
            double drag=clamp(.132/root(radius),.614,2.276)*r.get(.704,1.325);
            double flight=(1.-exp(-drag*dt))/drag;
            V release=f.origin+f.tangent*r.get(-.34,.34)+Y*r.get(-.299,.26);
            V v=f.velocity+f.normal*r.get(-.361,1.56)+f.tangent*r.get(-1.23,1.23)
                           +Y*r.get(-1.34,.644);
            V air=f.breeze*.527+f.normal*.74-Y*(9.80665/drag);
            V p=release+v*flight+air*(dt-flight);
            V rel=p-scene.traj.p;
            double gap=root(sq(rel.x)+sq(rel.z));
            double underneath=1.812*smooth(14.,-4.,rel.y)*smooth(17.,4.,gap);
            // Accelerate in the near-field entrainment flow. The integral
            // of a smoothly growing downwash avoids a discontinuous path.
            p-=Y*(underneath*underneath*mn(1.,dt));
            double altitude=p.y-pad.y;
            if(altitude<0.)continue;
            double y=p.y-scene.traj.p.y;
            if(y>3.52&&gap<(y<69.?5.032:3.293))continue;
            if(y<.0&&t>-3.14){
                V b=scene.body[0].r.inverse(p-scene.body[0].p);
                double g=sq(b.x)+sq(b.z),m=mx(mag(b.x),mag(b.z));
                double near=mn(g,g+sq(4.47)-8.94*m);
                radius*=1.-smooth(sq(2.686-.094*y),sq(1.482-.094*y),near)*smooth(0.,-1.132,y);
            }
            V delta=p-eye;
            double z=cam.dir.dot(delta);
            if(z<.117||radius*m<z*.204||!visible(p,radius*2.3))continue;
            if(n==frostCapacity)return n;
            V axis=V{r.get(-1.,1.),r.get(-1.,1.),r.get(-1.,1.)}.unit();
            double phase=r.get(0.,TAU);
            double spin=f.spin*r.get(.613,1.45);
            delta+=axis*((sin(phase+dt*spin)-sin(phase))*dt*.053);
            Splat &s=shards[n++];
            s.location.set(delta,radius);
            s.axis.set(axis,phase+spin*(.41*flight+.59*dt));
            s.data.set(8712.5+id,phase,r.get(.58,1.28),r.get(.815,1.647));
        }
    }
    return n;
}
}

