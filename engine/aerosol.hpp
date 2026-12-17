#pragma once
#include "gas.hpp"
// Optical populations in the S-IC exhaust. Integrate an ensemble of
// Lagrangian tracers normal to the local stream tubes. The Euler fields
// determine expansion, dilution and the flight time to each slice. These
// effective response times describe a visual model of incandescent
// particles and entrained gas. They are not measured particle sizes.
namespace Aerosol {
using namespace Gas;
constexpr int width=112,stations=96,samples=4096;
struct Cell {float gas,interval,coarse,hot;};
struct Sample {
    float x,y,r2;
    float dx,dy;
    float active,scatter;
    int group;
};
static Cell plane[width*width],temp[width*width];
static u8 field[stations*width*width][4];
static Sample particles[samples];
static bool seeded=false;
// Separate the fixed azimuths from the changing phase of each wave.
// The addition formulas evaluate all 32 sectors with one sin/cos pair
// per mode and no interpolation of the flight clock.
struct Phase {
    double s,c;
    double sine(Phase p)const{return s*p.c+c*p.s;}
    double cosine(Phase p)const{return c*p.c-s*p.s;}
};
inline Phase phase(double a){return {sin(a),cos(a)};}
static Phase sector[32][14];
inline void seed(){
    for(int j=0;j<32;j++){
        double phi=(j+.5)*(TAU/32.);
        for(int mode=1;mode<=13;mode++)sector[j][mode]=phase(mode*phi);
    }
    // Stratified sampling of the azimuth and area of a round stream.
    for(int i=0;i<samples;i++){
        double u=(i+.5)/samples,phi=2.399963229728653*i;
        float r=root(u),x=cos(phi)*r,y=sin(phi)*r;
        u32 wave=hash32(i*4567+41u);
        u32 h=hash32(wave+45679u);
        // Unit-variance random variable, independent of the loading
        // in each sheet. The same tracer keeps it along its whole path.
        float scatter=((h&1023)+((h>>10)&1023)+((h>>20)&1023))*(2.f/1024.f)-2.9970703125f;
        particles[i]={x,y,float(u),float((wave&65535)/32768.-1.),
            float((wave>>16)/32768.-1.),float(.345+.655*smooth(.09,.86,u)),scatter,int((phi/TAU-flr(phi/TAU))*32.)};
    }
    seeded=true;
}
inline void deposit(float x,float y,int slot,float a,float luminous=.0f){
    x+=width*.5f-.5f;y+=width*.5f-.5f;
    if(x<0||y<0||x>=width-1||y>=width-1)return;
    int i=int(x),k=i+width*int(y);
    float u=x-i,v=y-int(y);
    auto put=[&](int p,float b){
        Cell& c=plane[p];
        if(slot==0)c.gas+=a*b;
        else if(slot==1){c.interval+=a*b;c.hot+=luminous*b;}
        else c.coarse+=a*b;
    };
    put(k,(1.f-u)*(1.f-v));put(k+1,u*(1.f-v));
    put(k+width,(1.f-u)*v);put(k+width+1,u*v);
}
inline void diffuse(int d,const Cell* a,Cell* b){
    for(int k=d;k<width*width-d;++k){
        auto f=[&](float Cell::*m){
            return .25f*(a[k-d].*m+a[k+d].*m)+.5f*(a[k].*m);
        };
        b[k]={f(&Cell::gas),f(&Cell::interval),f(&Cell::coarse),f(&Cell::hot)};
    }
}
inline u8 encode(float x){return u8(mn(255.,root(x)*63.75+.5));}
struct Eddy {float radial,angle,gas,particle,temperature;};
struct Slip{
    double position=0.,slope=0.;
    void move(double desired,double span,double dx){
        // Constant target velocity within a half-open section.
        double beta=1.-exp(-dx/span);
        position+=desired*dx+(slope-desired)*span*beta;
        slope+=(desired-slope)*beta;
    }
};
inline F4 interpolate(int row,double u){
    int i=mn(count-2,int(u));
    F4 a=tube[row][i],b=tube[row][i+1];
    auto blend=[&](float x,float y){return x+(y-x)*float(u-i);};
    return {blend(a.x,b.x),blend(a.y,b.y),blend(a.z,b.z),blend(a.w,b.w)};
}
// During adaptive playback the GPU splats the parcels into a tiled field.
// Reuse the full time-of-flight and eddy calculation. Only the grid and
// the stratified parcel count change. The full solver remains available
// on the same device for every paused exposure.
constexpr int rasterWidth=56,rasterLayers=48,parcelStride=4,rasterSamples=samples/parcelStride;
struct Slice {
    F4 axes,radii,rotation;
    F4 wave[32][2];
};
static_assert(sizeof(Slice)==67*sizeof(F4)&&sizeof(Sample)==32);
static Slice sheets[rasterLayers][5];

template<bool raster>
inline u8* evaluate(double time,double pressure){
    if(time<89.||time>162.87||pressure>.084||plumeLength<=0.)return nullptr;
    if(!seeded)seed();
    double rare=smooth(.028,.0012,pressure);
    double cooling=smooth(.0034,.00016,pressure);
    Slip fineR={1.858,.045},heavyR={1.858,.045},fineAxis={4.47},heavyAxis={4.47};
    double previous=0.,radius=1.858,axis=4.47,gasAge=.0;
    double cTemp=2080.,angularVariance=0.;
    constexpr int depth=raster?rasterLayers:stations;
    constexpr int side=raster?rasterWidth:width;
    constexpr int parcelCount=raster?rasterSamples:samples;
    if constexpr(raster)__builtin_memset(sheets,0,sizeof(sheets));
    for(int z=0;z<depth;z++){
        double s=z/double(depth-1),d=26.*s+614.*sq(s),u=s*(count-1);
        F4 sec=interpolate(0,u),mean=interpolate(1,u),beam=interpolate(4,u);
        double age=sec.w,dt=age-gasAge,dx=d-previous;
        double radiusNow=beam.x,axisNow=beam.y;
        if(z){
            // Small particles respond to the gas rapidly, aggregates
            // retain more of their incident transverse momentum. Late
            // recompression bends the outer streams back towards the axis.
            double slope=(radiusNow-radius)/dx,lateral=(axisNow-axis)/dx;
            double slip=1.+3.81*rare/(.414+mean.y*41.);
            fineR.move(.648*slope,.866*slip,dx);
            heavyR.move(.318*slope,2.161*slip,dx);
            fineAxis.move(lateral,.385*slip,dx);
            heavyAxis.move(.823*lateral,.931*slip,dx);
            // Exchange transverse momentum where neighbouring shear
            // layers collide. A quarter-turn separates the outboards.
            // Each crossing of a turbulent eddy adds angular variance.
            // Limit the accumulated diffusion as gas density drops.
            double collision=smooth(.49,.996,radiusNow/axisNow);
            double exposure=collision*dx/(radiusNow+1.8);
            angularVariance+=(.62-angularVariance)*(1.-exp(-.139*exposure));
            double cool=mean.x-(54.+122.*cooling)*smooth(7.,69.,d);
            cTemp+=(cool-cTemp)*(1.-exp(-dt/(.0022+.0041*rare)));
        }
        axis=axisNow;radius=radiusNow;previous=d;gasAge=age;
        // Define a curvilinear grid whose edge follows the expanding gas.
        double span=1.095*(axis+1.92*radius);
        double scale=side/(2.*span);
        double deflection=root(angularVariance)*(.237+.763*rare);
        double breakup=smooth(4.,72.,d)*(.51+.49*rare);
        if constexpr(!raster)__builtin_memset(plane,0,sizeof(plane));
        for(int n=0;n<5;n++){
            double power=Flight::f1Power(time-age,n);
            if(power<.0001)continue;
            bool center=n==4;
            float ex=n==2?-1.f:(n==1||n==3?0.f:1.f);
            float ey=n==1?1.f:(n==3?-1.f:0.f);
            double met=time-age;
            double wobble=smooth(4.,48.,d);
            double pulse=sin(met*17.72+3.14*n)*.041+cos(met*28.9-1.813*n)*.024;
            // Large coherent modes in the expanding shear layer. Carry
            // them with the issuing gases, letting each particle band lag
            // the motions of the carrier by its own relaxation time.
            double delay=age*.734;
            double cell=sin(met*11.73+n*1.443)+.46*cos(met*29.1+n*2.363);
            double spread=1.+(pulse+.032*cell)*wobble;
            float a=(center?0.f:1.f)*scale*spread;
            float carrier=a*axis;
            float carbon=a*fineAxis.position;
            float thread=a*heavyAxis.position;
            float rot=scale*radius*(.058*sin(met*25.82+n*1.972)+.027*cos(met*43.55+n*.619))*wobble;
            float gasR=scale*radius*(1.017+.249*sec.z+.137*deflection);
            float hotR=scale*fineR.position*(.989-.077*rare);
            float coarseR=scale*heavyR.position*(.853-.117*rare);
            float factor=PI*sq(sec.x*scale)*power*power/parcelCount;
            Eddy waves[32];
            // Vortex sheets are emitted at the retarded time. A helical
            // perturbation deforms all populations of a parcel, with the
            // finer modes gradually losing contact with heavier particles.
            auto l3=phase(met*44.21+n*1.98),l5=phase(-met*92.79+n*.684);
            auto m2=phase(-met*61.4+n*.772),m8=phase(met*116.91+n*3.14);
            auto h5=phase(met*32.11+n*2.722),h13=phase(met*176.157);
            double adv=(met-delay)*6.47+n*2.607+3.57;
            auto a3=phase(adv),a1=phase(-adv*.637),a7=phase(-adv*1.703);
            auto r4=phase(adv*.736),r9=phase(-adv*1.401);
            for(int j=0;j<32;j++){
                const auto &v=sector[j];
                double l=v[3].sine(l3)+.51*v[5].cosine(l5);
                double m=v[2].cosine(m2)+.621*v[8].sine(m8);
                double h=.684*v[5].cosine(h5)+.225*v[13].cosine(h13);
                // Longitudinal temperature striations survive across
                // many cross-sections. Smaller surface waves break the
                // azimuthal sheets into irregular, advected filaments.
                double large=v[3].sine(a3)+.49*v[1].cosine(a1)+.381*v[7].cosine(a7);
                double roll=v[4].cosine(r4)+.431*v[9].sine(r9);
                float heat=float((cTemp+breakup*(h*126.+64.*l+large*73.+33.*cell)-750.)/1900.);
                l+=large*.746;
                m+=roll*.743;
                waves[j]={float(l*breakup*.194),float(m*breakup*.13),
                    float(breakup*(.107+.023*h)),float(breakup*(.048+.017*h)),heat};
            }
            if constexpr(raster){
                Slice& row=sheets[z][n];
                row.axes={carrier,carbon,thread,rot};
                row.radii={gasR,hotR,coarseR,factor};
                row.rotation={ex,ey,center?0.f:float(deflection),0.f};
                for(int i=0;i<32;i++){
                    auto v=waves[i];
                    row.wave[i][0]={v.radial,v.angle,v.gas,v.particle};
                    row.wave[i][1]={v.temperature,0,0,0};
                }
                continue;
            }
            for(auto p:particles){
                const auto v=waves[p.group];
                float shear=1.f+p.r2*v.radial;
                float tx=p.x*shear-p.y*v.angle;
                float ty=p.y*shear+p.x*v.angle;
                float dx=tx+p.dx*v.gas,dy=ty+p.dy*v.gas;
                // The same parcel carries all three populations. Use a
                // norm-preserving rotation, with decreasing response for
                // grains of larger inertia. The total scattered mass and
                // its radial second moment do not change in this pass.
                float arc=center?0.f:float(deflection)*p.scatter;
                auto turn=[&](float& x,float& y,float angle){
                    float t=.5f*angle*(1.f+.085f*angle*angle);
                    float s=2.f*t/(1.f+t*t),c=1.f-t*s;
                    float old=x;
                    x=c*x-s*y;y=s*old+c*y;
                };
                float x=carrier+gasR*dx,y=rot+gasR*dy;
                turn(x,y,arc);
                deposit(x*ex-y*ey,x*ey+y*ex,0,factor);
                x=carbon+hotR*(tx+p.dx*v.particle);
                y=rot+hotR*(ty+p.dy*v.particle);
                turn(x,y,arc*.627f);
                float hot=factor*p.active*1.4516f;
                deposit(x*ex-y*ey,x*ey+y*ex,1,hot,hot*v.temperature);
                x=thread+coarseR*(.27f*tx+.73f*p.x);
                y=.65f*rot+coarseR*(.27f*ty+.73f*p.y);
                turn(x,y,arc*.222f);
                deposit(x*ex-y*ey,x*ey+y*ex,2,factor);
            }
        }
        if constexpr(raster)continue;
        // Reconstruct a smooth concentration rather than isolated points.
        diffuse(1,plane,temp);diffuse(width,temp,plane);
        diffuse(1,plane,temp);diffuse(width,temp,plane);
        for(int k=0;k<width*width;k++){
            auto p=plane[k];
            auto dst=field[z*width*width+k];
            dst[0]=encode(p.gas);dst[1]=encode(p.interval*.5f);
            dst[2]=encode(p.coarse*.25f);dst[3]=u8(clamp(p.hot/(p.interval+.00001f))*255.f+.5f);
        }
    }
    if constexpr(raster)return reinterpret_cast<u8*>(sheets);
    return field[0];
}
inline u8* solve(double time,double pressure){return evaluate<false>(time,pressure);}
} // namespace Aerosol
