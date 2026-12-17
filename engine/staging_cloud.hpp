#pragma once
// Optical grains in the short, opposed flows at S-IC release. The local
// grid travels with the vehicle, but each parcel follows its own inertial
// path. The drag and cooling distributions represent visible tracers only.
#include "auxiliary.hpp"
namespace Staging {
using namespace Flight;
constexpr int w=76,nz=102,plane=w*w,cells=plane*nz;
constexpr double cell=2.125,radius=.5*w*cell,extent=nz*cell,top=118.;
constexpr double begin=icSep-.20,finish=166.91;
constexpr int hz=256,perJet=304;
struct Grain{float dx,dy,velocity,drag,heat;};
static Grain spray[perJet];
static float hot[cells];
static bool seeded=false;
inline bool active(double t){return t>begin&&t<finish;}
inline Pose basis(const Scene& s){
    // Keep one grid on S-II through the instant when the camera and main
    // exhaust switch stages. Define its roll by the sun, which is far from
    // the vehicle axis at this point in the flight.
    V z=-s.body[SECOND].r.y;
    V x=z.cross(s.sun).unit();
    return {s.hardware(SECOND)*(Y*top),{x,z.cross(x),z}};
}
inline void seed(){
    for(int i=0;i<perJet;i++){
        Rng rnd{hash32(376451u*i+257815u)};
        double r=root((i+.5)/perJet),a=2.399963229728653*i;
        double velocity=.838+.359*rnd.get()-.253*r*r;
        spray[i]={float(r*cos(a)),float(r*sin(a)),float(velocity),
            float(.372+.659*rnd.get()),float(.721+.378*rnd.get())};
    }
    seeded=true;
}
inline void deposit(float* mass,V p,float a,float e){
    float x=p.x/cell+w*.5-.5,y=p.y/cell+w*.5-.5,z=p.z/cell-.5;
    if(x<1||y<1||z<1||x>=w-2||y>=w-2||z>=nz-2)return;
    int i=int(x)+w*int(y)+plane*int(z);
    float u=x-int(x),v=y-int(y),s=z-int(z);
    auto pair=[&](int k,float b){
        float q=b*(1-u),r=b*u;
        mass[k]+=q;mass[k+1]+=r;
        hot[k]+=q*e;hot[k+1]+=r*e;
    };
    pair(i,a*(1-v)*(1-s));pair(i+w,a*v*(1-s));
    pair(i+plane,a*(1-v)*s);pair(i+plane+w,a*v*s);
}
inline void blur(float* f,int step){
    // Separable triangular reconstruction, with an empty guard band.
    for(int j=0;j<step;j++){
        float prev=0.f;
        for(int k=j;k<cells-step;k+=step){
            float m=f[k];f[k]=.25f*(prev+2*m+f[k+step]);prev=m;
        }
    }
}
// The mobile path integrates grains in a vertex shader. Compute the
// emission poses in double precision here, in the same moving frame as
// the reference calculation. Only local displacements go to WebGL.
struct Sheet{
    F4 origin,descent,axis,radial,tangent,turn;
};
static_assert(sizeof(Sheet)==96&&sizeof(Grain)==20);
constexpr int maxSheets=12*157; // at most 12 active sources over .604 s at 256 Hz
static Sheet sheets[maxSheets];
static int count;

template<bool raster=false>
inline void build(const Scene& s,float* mass,u8* grid){
    if(!seeded)seed();
    if constexpr(raster)count=0;
    else {
        __builtin_memset(mass,0,sizeof(float)*cells);
        __builtin_memset(hot,0,sizeof(hot));
    }
    Pose volume=basis(s);
    // A fixed clock on the emission side keeps the same grains in flight
    // through a sequence of frames, independently of the playback clock.
    int k0=int(mx(0.,(s.t-begin-.604)*hz));
    int k1=int((s.t-begin)*hz);
    for(int k=k0;k<=k1;k++){
        double birth=begin+(k+.5)/hz,age=s.t-birth;
        if(age<=0.||age>.604)continue;
        Scene source;source.sample(birth);
        Auxiliary::System streams;streams.sample(source);
        if(!streams.count)continue;
        constexpr double h=.005;
        Scene early,late;
        early.sample(birth-h);late.sample(birth+h);
        double d=source.traj.p.len();
        V g=source.traj.p*(-mu/(d*d*d));
        for(int j=0;j<streams.count;j++){
            auto a=streams.jets[j];
            bool retro=source.body[FIRST].r.inverse(a.exit-source.body[FIRST].p).y<18.;
            int part=retro?FIRST:RING;
            Pose body=source.body[part];
            V tip=body.r.inverse(a.exit-body.p);
            V v=(late.body[part]*tip-early.body[part]*tip)/(2.*h);
            V wind=volume.r.inverse(sounding(d-R).wind);
            V descent=volume.r.inverse(v)-wind;
            V o=volume.r.inverse(a.exit-volume.p+g*(.5*age*age))+wind*age;
            V axis=volume.r.inverse(a.dir);
            V radial=volume.r.inverse(body.r*V{tip.x,0.,tip.z}.unit());
            V tangent=axis.cross(radial).unit();
            radial=tangent.cross(axis);
            // Perturb adjacent sheets coherently at the issuing surface.
            double phi=.635*k+tip.x*3.7+tip.z*1.38;
            double spin=k*2.39996323+j*2.115,co=cos(spin),si=sin(spin);
            double skew=.073*sin(phi)+.11*cos(phi*.257);
            double curl=.081*cos(phi*.742)+.069*sin(.43*phi);
            double speed=(retro?573.:384.)*(1.+.071*sin(phi*.717));
            double area=retro?1696.:1278.;
            double strength=area*sq(a.drive)*smooth(.603,.43,age)*smooth(.004,.025,age);
            float amount=strength/(hz*perJet*cell*cell*cell);
            double luminous=(retro?.66:.175)*exp(-age*(retro?11.5:18.));
            double billow=.16*sin(.105*k+tip.x)+.135*cos(.166*k+tip.z);
            double lateral=.17*cos(.142*k+tip.z*2.)+.061*sin(.39*k+tip.x);
            double phase=.647*sin(.091*k+tip.x*.47)+.27*cos(.197*k+tip.z*.56);
            double slip=1.+.173*sin(.203*k+1.24*tip.z);
            if constexpr(raster){
                if(count>=maxSheets){count=-1;return;}
                Sheet& f=sheets[count++];
                f.origin.set(o,age);
                f.descent.set(descent,amount*float(1.+phase*.764));
                f.axis.set(axis*speed,luminous);
                f.radial.set(radial*speed,retro?slip:0.);
                f.tangent.set(tangent*speed,.256+billow);
                f.turn.set(co,si,retro?skew-.095:.079+skew*.46,retro?curl+lateral:.317*curl);
                continue;
            }
            for(Grain p:spray){
                double x=co*p.dx+si*p.dy,y=co*p.dy-si*p.dx;
                // The inward edge of an expanding sheet is deflected
                // around the skirt. The wider streams merge downstream.
                if(retro){
                    // The opposing jets leave a rake of several distinct
                    // sheets, each with a fluctuating outward component.
                    x=mag(.505*x+.256+billow)+skew-.095;
                    y=.51*y+curl+lateral;
                }else{
                    x=.079+.081*x+.212*y*y+skew*.46;
                    y=y*.646+.317*curl;
                }
                V eject=(axis+radial*x+tangent*y)*(speed*p.velocity);
                // Closed-form integration with a distribution of slip
                // times. Grains thrown forward slow, turn and trail aft.
                double tau=retro?(.254+.54*p.drag)*slip:p.drag*1.54;
                double carry=(1.-exp(-age/tau))*tau;
                V pos=o+(descent+eject)*carry;
                deposit(mass,pos,amount*float(1.+phase*.764),float(luminous*p.heat));
            }
        }
    }
    if constexpr(raster)return;
    for(int i=0;i<3;i++){
        int stride=i==0?1:i==1?w:plane;
        blur(mass,stride);blur(hot,stride);
    }
    for(int i=0;i<cells;i++){
        float rho=mass[i],emission=hot[i];
        grid[4*i]=u8(mn(255.,root(rho)*361.+.5));
        grid[4*i+1]=u8(mn(255.,root(emission)*510.+.5));
        grid[4*i+2]=grid[4*i+3]=0;
    }
}
} // namespace Staging
