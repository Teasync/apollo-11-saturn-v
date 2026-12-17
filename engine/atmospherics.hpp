#pragma once
#include "deflector.hpp"
#include "vent_format.hpp"
#include "wake.hpp"
#include "staging_cloud.hpp"

namespace Effects {
using namespace Renderer;

// The water impact uses an independent spray volume.
constexpr int NX=88, NY=56, NZ=120, cells=NX*NY*NZ;
static float density[cells];
alignas(16) static u8 field[cells*4];
static int rightmost[NY*NZ],leftmost[NY*NZ];
static int cached=-10000;
static double cell;
static V origin;
inline void inject(V p,V radius,double amount){
    p=(p-origin)/cell;radius=radius/cell;
    int lx=int(mx(1.,p.x-radius.x)),hx=int(mn(NX-2,p.x+radius.x+1));
    int ly=int(mx(1.,p.y-radius.y)),hy=int(mn(NY-2,p.y+radius.y+1));
    int lz=int(mx(1.,p.z-radius.z)),hz=int(mn(NZ-2,p.z+radius.z+1));
    double ix=1./radius.x,iy=1./radius.y,iz=1./radius.z;
    for(int z=lz;z<=hz;z++){
        double zz=sq((z+.5-p.z)*iz);
        for(int y=ly;y<=hy;y++){
            double yz=1.-zz-sq((y+.5-p.y)*iy);
            if(yz<=0.)continue;
            int row=z*NY+y;
            if(hx>rightmost[row])rightmost[row]=hx;
            if(lx<leftmost[row])leftmost[row]=lx;
            for(int x=lx;x<=hx;x++){
                double d=yz-sq((x+.5-p.x)*ix);
                if(d>0)density[(z*NY+y)*NX+x]+=float(amount*d*d);
            }
        }
    }
}
// The impact cloud reuses the volume allocation after liftoff.
// x, y and z now measure east, up and north at the impact point.
inline u8* sprayVolume(){
    int sample=int(flr(frame[20].w*48.));
    int key=6000+cam.id*500+sample;
    double dt=sample/48.,size=frame[21].w;
    cell=(.419+1.611*(1.-exp(-mx(.0,dt+.191)/1.758)))*size;
    origin={-NX*cell*.5,-cell,-NZ*cell*.5};
    frame[25].set(origin,cell);
    frame[26].set(NX*cell,NY*cell,NZ*cell,2.);
    if(key==cached)return nullptr;
    cached=key;
    for(int i=0;i<cells;i++)density[i]=0.;
    Rng rng{u32(9173862+cam.id)};
    // Draw a fixed count per source, even if the source is still dry.
    // A conditional draw would change every subsequent ballistic arc
    // when a preceding arc first emerges from the water.
    V line={frame[24].z,0.,frame[24].w};
    for(int i=0;i<414;i++){
        double a=TAU*i*.618034;
        V out=polar(a),across=out.cross(Y);
        double start=rng.get(-.187,.281)*size;
        double speed=rng.get(7.,22.),lift=rng.get(12.,24.74);
        double r0=rng.get(.96,5.),width=rng.get(.61,1.21);
        double mass=rng.get(.51,1.14);
        if(i%6==0){lift*=.56;speed*=1.34;}
        if(i%7==0){lift*=1.14;speed*=.63;}
        if(i%3==1){speed*=.443;lift*=.877;start+=.418;}
        double spread=rng.get(-1.,1.);
        double u=dt-start;
        if(u<0.)continue;
        double along=clamp((start-.013)/(size*.173),-1.,1.);
        for(int j=0;j<17;j++){
            double age=u-.047*j*size;
            if(age<=.0)break;
            double energy=root(size)*(.989-.042*j);
            double v=lift*energy,r=speed*energy;
            double lapse=1.713*log(1.+age/1.713);
            double h=v*age-4.905*age*age;
            if(h<=-1.)continue;
            double fade=smooth(.0,.054,age)*exp(-age*1.08)*smooth(-.856,2.,h);
            V p=line*along+out*(r0*size+r*lapse)+Y*h+X*(age*age*.473);
            p+=across*((1.-.038*j)*age*spread*2.206);
            double w=.47*size+width*(age*.987+.041*j*size);
            inject(p,{w*1.32,w*2.16,w*1.32},mass*fade);
        }
    }
    // Air entrainment, backwash and the windblown veil of fine water.
    for(int i=0;i<254;i++){
        double age=dt-rng.get(-.093,1.041);
        double spread=rng.get(.966,3.11),initial=rng.get(2.,9.347);
        double drift=rng.get(3.66,11.04),rise=rng.get(1.38,7.871);
        if(age<0.)continue;
        double arc=TAU*i*.618034;
        V d=polar(arc);
        double radius=age*size*spread+1.79;
        double extent=size*(initial+drift*root(age));
        double height=size*rise*log(1.+age*2.143);
        V p=d*extent+Y*height+X*(age*2.36*size);
        double mass=.63*pulse(.0,.352,.77,6.12,age)*exp(-.946*age);
        inject(p,{radius*1.48,radius,radius*1.46},mass);
    }
    V east=northAxis.cross(loose[cam.id].water(loose[cam.id].impact).p.unit()).unit();
    V up=loose[cam.id].water(loose[cam.id].impact).p.unit();
    double elevation=mx(.12,up.dot(scene.sun));
    double dx=clamp(east.dot(scene.sun)/elevation,-1.,1.);
    double dz=clamp(east.cross(up).dot(scene.sun)/elevation,-1.,1.);
    // Match the viewing extinction of the spray. Store transmittance
    // through the cell for the next layer, including the oblique path.
    const double beamPath=cell*.585/elevation;
    int sx=dx<0?-1:1,sz=dz<0?-NX*NY:NX*NY;
    for(int y=NY-1;y>=0;y--)for(int z=0;z<NZ;z++)for(int x=0;x<NX;x++){
        int k=x+(y+z*NY)*NX;
        double rho=mn(2.,density[k]),light=255.,sky=255.;
        if(y<NY-1&&x>0&&z>0&&x<NX-1&&z<NZ-1){
            int q=k+NX;
            auto beam=[&](int i){return lerp(field[4*i+1],field[4*(i+sx)+1],mag(dx));};
            light=lerp(beam(q),beam(q+sz),mag(dz));
            sky=field[4*q+2];
        }
        field[4*k]=u8(rho*127.);
        field[4*k+1]=u8((rho>.0?light*exp(-beamPath*rho):light)+.5);
        field[4*k+2]=u8((rho>.0?sky*exp(-cell*.233*rho):sky)+.5);
        field[4*k+3]=0;
    }
    return field;
}
inline u8* volume(){
    if(seaTarget(cam.id)&&frame[20].w>-.214&&frame[20].w<splashDuration&&cam.distance<3100.)
        return sprayVolume();
    if(scene.t<-6.5||scene.t>76||(cam.eye-pad).len()>55000.||
       !visible(pad+Y*(90.+4.*mx(scene.t,0.)),494.+11.6*mx(scene.t,0.))){
        frame[25].set();return nullptr;
    }
    Deflector::frameBox();return nullptr;
}

// Soft, depth-intersecting volume splats handle the smaller discontinuous
// phenomena for which a terrain-sized density grid would be wasteful.
struct Splat{F4 location,data,axis;};
constexpr int maxSprites=1700;
static Splat sprites[maxSprites];
static float distances[maxSprites];
static int total;
inline void puff(V center,double radius,double density,double phase,int kind,
                 V vertical=Y,double stretch=1.){
    if(density<.002||total>=maxSprites)return;
    bool tube=kind>=4;
    V bound=tube?center+vertical*(stretch*.5):center;
    double extent=tube?root(sq(.5*stretch)+sq(radius+phase*stretch)):radius*mx(1.,stretch)*1.3;
    if(!visible(bound,extent))return;
    V eye=center-cam.eye;
    double z=cam.dir.dot(bound-cam.eye);
    if((!tube&&z<radius*.03)||(tube?extent:radius)*cam.meterPixels<z*.19)return;
    int j=total++;
    while(j>0&&distances[j-1]<z){
        distances[j]=distances[j-1];sprites[j]=sprites[j-1];--j;
    }
    distances[j]=z;
    sprites[j].location.set(eye,radius);
    sprites[j].data.set(density,phase,kind,stretch);
    sprites[j].axis.set(vertical,0.);
}
inline void vent(){
    using namespace VentVolume;
    double w=spacing*width,d=spacing*depth,h=spacing*height;
    // Ray march one continuous density volume. Its coordinates are tied
    // to the pad so the last visible vapor can be left behind at release.
    V base=pad+V{x0+w*.5,VentVolume::y0,z0+d*.5};
    puff(base,.5*root(w*w+d*d),1.+fraction(scene.t*fps),0.,8,Y,h);
}
// Keep the frost in a separate geometry pass. Pieces are thin polygons in
// three dimensions and participate in the opaque depth and MSAA resolve.
constexpr int plates=8192, frostCapacity=114688;
static Splat shards[frostCapacity];
#include "flakes.hpp"
#include "crystals.hpp"
// The release conditions are a function of the recorded trajectory,
// independent of both the camera and the time at which it is sampled.
struct IceRelease {
    V origin,v,air,axis;
    double released,radius,drag,angle,spin;
};
static IceRelease iceLaunch[plates];
struct IceBounds {double reach,radius;};
static IceBounds iceBounds[2];
constexpr int largePieces=2304;
inline void prepareReleases(){
    Rng rng{85192};
    for(int i=0;i<plates;i++){
        // Roughly equal populations of isolated specks and local fractures.
        // The latter share the time and position of one cohesive sheet.
        Rng region{hash32(1273u+u32(i/18))};
        bool plate=i%18<11;
        double base=region.get(-3.13,10.41);
        if(i/18%5==1)base=region.get(.14,2.94);
        double e=plate?base+rng.get(-.163,.177):rng.get(-3.22,11.1);
        double a=plate?region.get(.0,TAU)+rng.get(-.114,.114):rng.get(0.,TAU);
        double height=plate?region.get(25.,38.)+rng.get(-.51,.51):rng.get(24.3,38.6);
        if(i%9==0)height+=26.48;
        bool fines=i>=largePieces;
        double radius=.016+.086*sq(sq(rng.get()))+(plate&&i%18==0?.053:.0);
        if(fines){
            // Numerous tiny pieces peel away at the edges of the larger
            // fractures. Additional bands of frost surround the upper
            // ullage vents. These specks slow down much more quickly.
            radius*=.243;
            if(i%7==0)height+=16.41;
        }
        double speed=rng.get(.66,3.55),spin=rng.get(2.87,19.65);
        double angle=rng.get(.0,TAU);
        V axis{rng.get(-1.,1.),rng.get(-1.,1.),rng.get(-1.,1.)};
        Pose pose=stack(e);
        V origin=pose*polar(a,5.106,height);
        V direction=pose.r*polar(a);
        V wind=sounding(origin.y-R).wind;
        double drag=clamp(.037/radius,.286,fines?2.119:1.241);
        V v=velocity(e)+direction*speed;
        V air=wind+direction*(1.16*smooth(131.,50.,origin.y-R))-Y*(9.81/drag);
        iceLaunch[i]={origin,v,air,axis,e,radius,drag,angle,spin};
        // Both terms in the drag integral have nonnegative durations
        // adding to the age. The difference of two sines is at most two.
        double speedBound=mx(v.len(),air.len())+2.*axis.len()*radius*(fines?1.65:.081);
        auto &b=iceBounds[fines];
        b.reach=mx(b.reach,(origin-pad).len()+speedBound*(fines?7.53:6.19));
        b.radius=mx(b.radius,radius);
    }
}
inline int ice(double substep=0.){
    double t=scene.t+substep;
    if(t>=separate)return Fragments::draw(t);
    if(t<-3.34||t>17.4||(cam.eye-pad).len()>15000.)return 0;
    // During each film subsample the flakes cross the focus plane
    // much faster than the vehicle. Integrate their motion relative to
    // the following camera. Stations on the ground remain fixed.
    V observer=cam.eye;
    if(substep!=0.&&cam.mode==ORBIT)observer+=path(t).p-scene.traj.p;
    if(!iceBounds[0].radius)prepareReleases();
    double depth=cam.dir.dot(pad-observer);
    auto resolvable=[&](IceBounds b){
        return b.radius*cam.meterPixels>=.16*(depth-b.reach);
    };
    int first=resolvable(iceBounds[0])?0:largePieces;
    int last=resolvable(iceBounds[1])?plates:largePieces;
    int n=0;
    for(int i=first;i<last;i++){
        bool fines=i>=largePieces;
        auto [origin,v,air,axis,e,radius,drag,angle,spin]=iceLaunch[i];
        double dt=t-e;
        if(dt<.0||dt>(fines?7.53:6.19))continue;
        double elapsed=(1.-exp(-dt*drag))/drag;
        V p=origin+v*elapsed+air*(dt-elapsed);
        // Integrate a small tumbling lift component driven by the same
        // phase as the surface normal. The larger detached plates retain
        // their ballistic path and can cross very near the lens.
        double flutter=sin(angle+spin*elapsed)-sin(angle);
        p+=axis*(flutter*dt*radius*(fines?1.65:.081));
        V delta=p-observer;
        double dist=delta.dot(cam.dir);
        if(p.y<pad.y-.02||dist<.0||radius*cam.meterPixels<.16*dist)continue;
        if(!visible(p,radius*2.31))continue;
        V rel=scene.body[0].r.inverse(p-scene.body[0].p);
        double dist2=sq(rel.x)+sq(rel.z);
        if(rel.y>3.7&&dist2<sq(5.01))continue;
        if(rel.y<.0&&t>-3.15){
            double adjacent=4.47;
            double gap=mn(dist2,dist2+sq(adjacent)-2.*adjacent*mx(mag(rel.x),mag(rel.z)));
            double hot=clamp(1.836-.095*rel.y,1.836,4.);
            double contact=smooth(sq(hot+.58),sq(hot-.42),gap);
            radius*=1.-contact*smooth(0.,fines?-1.13:-4.11,rel.y);
            if(radius<.0015)continue;
        }
        auto& flake=shards[n++];
        flake.location.set(delta,radius);
        flake.axis.set(axis.unit(),angle+spin*elapsed);
        flake.data.set(double(i)+.5,angle,.58+.811*fraction(i*.618),
                       1.686-.829*fraction(i*.731));
    }
    return Crystals::draw(t,observer,n);
}
inline void flightTrail(){
    int n=Wake::sample(scene.t,cam.eye);
    for(int i=0;i+1<n;i++){
        if(mx(Wake::curve[1][i].w,Wake::curve[1][i+1].w)<.000002)continue;
        auto &a=Wake::node[i],&b=Wake::node[i+1];
        V delta=b.p-a.p;
        double bound=2.41*mx(a.radius,b.radius);
        puff(a.p,bound,i+1.,.0,9,delta.unit(),delta.len());
    }
}
inline void condensation(){
    if(scene.t<56.||scene.t>84.)return;
    // Bounding cylinder only. The phase change and optically active
    // regions come from the computed flow around the entire vehicle.
    auto a=scene.body[FOLLOW];
    puff(a*(Y*120.),38.4,1.,0.,6,-a.r.y,120.);
}
inline void separationFX(double when,double plane,double radius,int count){
    if(scene.t<when||scene.t>when+4.)return;
    double dt=scene.t-when;
    auto a=stack(when);
    // Free fragments inherit the local orbital velocity rather than
    // staying attached to the accelerating upper stage.
    V p=a*(Y*plane),w=northAxis*omega;
    V v=velocity(when)+w.cross(p);
    V o=p+v*dt-p.unit()*(.5*mu/p.len2()*dt*dt);
    Pose origin{toECEF(o,dt),toECEF(a.r,dt)};
    Rng rng{9124+u32(plane*100)};
    for(int i=0;i<count;i++){
        double az=i*2.39996;
        double speck=rng.get(.008,.047);
        V dust=polar(az,rng.get(1.48,11.4),rng.get(-1.83,1.22));
        double phase=i+dt*rng.get(1.,12.);
        V q=origin*(polar(az,radius)+dust*dt);
        double fade=exp(-dt*8.);
        puff(q,.158+dt*2.971,.087*fade*exp(-dt*6.),i+.823*dt,0);
        if(dt<.14)puff(q,.092+dt*.577,.628*exp(-dt*31.),phase,3);
        V fleck=origin*(polar(az,radius)+dust*(dt*1.69));
        puff(fleck,speck,.803*smooth(4.,1.,dt),phase,2,origin.r*dust.unit(),1.9);
    }
}
inline void splash(){
    if(frame[20].w<-.221)return;
    double dt=frame[20].w,scale=frame[21].w;
    int id=cam.id;
    V point=loose[id].water(loose[id].impact).p;
    V up=point.unit(),east=northAxis.cross(up).unit(),north=east.cross(up);
    Rng rng{u32(41367+id)};
    // Individual large tumbling droplets beyond the optically thick crown.
    for(int i=0;i<1161;i++){
        double a=i*2.39996;
        V d=east*cos(a)+north*sin(a);
        double start=rng.get(-.191,.753)*scale,age=dt-start;
        double speed=rng.get(8.,24.8)*root(scale),lift=rng.get(7.66,28.204)*root(scale);
        double r0=rng.get(.96,5.41),size=rng.get(.017,.116)*scale;
        if(age<=.0)continue;
        double y=lift*age-4.905*age*age;
        if(y<0.)continue;
        V strike=(east*frame[24].z+north*frame[24].w)*clamp((start-.013)/(scale*.173),-1.,1.);
        V p=point+strike+d*(r0*scale+speed*2.23*log(1.+age/2.23))+up*y+east*(age*age*.481);
        V v=(d*(speed/(1.+age/2.23))+up*(lift-9.81*age)).unit();
        puff(p,size,.736*smooth(4.04,.831,age),i*1.393+age,2,v,2.6);
    }
}
inline void entry(){
    double strength=frame[23].w;
    if(strength<.01)return;
    int i=cam.id;
    V axis=scene.speed(i).unit();
    V p=scene.focus(i),body=scene.body[i].r.y;
    double dim=scene.span(i),angle=mag(body.dot(axis));
    double r=(i==TOWER?1.:5.01)+(.549-.519*angle)*dim*.53;
    double front=(.29+.212*angle)*dim;
    V leading=p+axis*front;
    puff(leading,r*.72,strength,.252,7,-axis,dim*(3.09+strength*2.23));
}
static_assert(Staging::cells<=cells);
static bool separationVisible;
inline u8* separationVolume(){
    if(!separationVisible)return nullptr;
    // The splashdown field and staging are disjoint in mission time.
    // Reuse this storage and invalidate the impact cache on a reverse seek.
    cached=-10000;
    Staging::build(scene,density,field);
    return field;
}
inline int particles(){
    total=0;
    double t=scene.t;
    if(t<VentVolume::end&&(cam.eye-pad).len()<16000.){
        vent();
    }
    if(seaTarget(cam.id)){entry();splash();}
    if(t>9.&&t<198.)flightTrail();
    condensation();
    separationFX(icSep,42.03,5.1,72);
    separationFX(skirt,47.55,5.1,48);
    separationFX(escape,98.01,2.05,26);
    separationFX(iiSep,72.28,3.34,54);
    separationFX(separate,94.05,1.99,27);
    separationVisible=false;
    if(Staging::active(t)){
        Pose area=Staging::basis(scene);
        int before=total;
        puff(area.p,Staging::radius,1.,0.,10,area.r.z,Staging::extent);
        separationVisible=before!=total;
    }
    auto &aux=Auxiliary::engines;
    for(int i=0;i<aux.count;i++){
        auto q=aux.jets[i];
        puff(q.exit,q.r,q.drive,q.angle,q.material,q.dir,q.length);
    }
    return total;
}
} // namespace Effects
