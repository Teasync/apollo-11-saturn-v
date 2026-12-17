#include "grid.hpp"
#include "steam.hpp"
#include "../../engine/flight.hpp"
#include "../../engine/smoke_format.hpp"
#include <chrono>
#include <filesystem>
#include <string>
using namespace Flow;
#ifdef PREVIEW
using Domain=Grid<104,60,160>;
constexpr float initialSpacing=5.4f;
constexpr int hz=12;
#elif defined(MASTER)
// 28.1 million control volumes. The grid follows the disturbance. Use
// smaller substeps during early expansion and preserve all 14 Hz keys.
using Domain=Grid<320,180,488>;
constexpr float initialSpacing=1.8f;
constexpr int hz=84;
#elif defined(ULTRA)
// 16.08 million active cells, 42 integration steps and 14 output volumes
// per second. Keep the pressure field warm between projection steps.
using Domain=Grid<264,150,406>;
constexpr float initialSpacing=2.16f;
constexpr int hz=42;
#elif defined(FINE)
using Domain=Grid<208,120,320>;
constexpr float initialSpacing=2.7f;
constexpr int hz=30;
#else
using Domain=Grid<156,90,240>;
constexpr float initialSpacing=3.6f;
constexpr int hz=24;
#endif
static float spacing=initialSpacing*PadVolume::size(-6.5);
static Domain field(spacing);
static Q wind[Domain::ny+2];
static Steam::Environment airColumn[Domain::ny+2];
constexpr int snapshots=hz>=42?14:6;
constexpr float ground=-24.5;
static float xAt(int i){return (i-.5f-Domain::nx*.5f)*spacing;}
static float yAt(int j){return ground+(j-.5f)*spacing;}
static float zAt(int k){return (k-.5f-Domain::nz*.5f)*spacing;}
static void build(bool initialize=true){
    auto &g=field;
    // Sample the near-launch sounding at each level in east/up/south.
    for(int j=0;j<=Domain::ny+1;j++){
        auto atmosphere=Flight::sounding(yAt(j)+Flight::deck);
        airColumn[j].set(float(atmosphere.p),float(atmosphere.temperature),float(atmosphere.humidity));
        auto v=atmosphere.wind;
        wind[j]=vec(v.x,0.f,v.z)*window(ground,ground+11.f,yAt(j));
    }
    g.ambient=wind[Domain::ny/2];
    g.each([&](int i,int x,int y,int z){
        float a=fabsf(xAt(x)),b=yAt(y),c=zAt(z),l=fabsf(c);
        float end=c<0.f?65.f:75.f;
        float embankment=clamp(min((92.f-a)/29.f,(end+32.f-l)/32.f),.0f,1.f);
        // Flame trench and the two curved surfaces of the deflector.
        // 58 ft clear width and a 42 ft drop to the refractory floor.
        // The tilted concrete banks end at the plain, matching mound().
        bool inlet=a<7.25f&&l<7.32f;
        bool trench=a<8.84f;
        bool bridge=c>39.6f&&c<75.f&&fabsf(b+12.1f)<=.5f*spacing;
        bool solid=bridge||(!trench&&b<ground+12.8f*embankment)||
            (b<0&&b>-9.f&&a<20.4f&&c>-36.f&&c<13.f&&!inlet);
        if(trench&&b<ground+12.65f*window(17.44f,-1.45f,l))solid=true;
        if(a<4.9f&&fabsf(c+24.3f)<4.9f&&b>0&&b<114)solid=true;
        if(!solid&&(initialize||g.open[i]==0.f))g.q[i]=wind[y];
        g.open[i]=solid?0:1;
        if(solid){g.pressure[i]=0;g.q[i]=g.tracer[i]=vec();g.source[i]=0;}
    });
}
// The fine nozzle flow is resolved separately. Here the source represents
// gas and deluge water after turning on the refractory surface. The two
// channels communicate via pressure and pass momentum to the ambient air.
static void drive(float t,float dt){
    auto &g=field;
    float thrust=Flight::throttle(t).f1;
    auto p=Flight::path(t);
    float height=p.p.len()-Flight::R-Flight::deck;
    float throttle=thrust*window(219.f,16.f,height);
    float turn=sqrtf(throttle);
    // A short overshoot as built-up water is expelled from the channels.
    float surge=pulse(-3.02f,-2.51f,-2.22f,-1.23f,t);
    float pulseN=1.f+.161f*sinf(t*3.127f+.721f)+.068f*cosf(t*8.13f);
    float pulseS=1.f+.113f*cosf(t*3.71f-.408f)+.072f*sinf(t*9.81f);
    float onset=window(-3.36f,-2.87f,t);
    float head=pulse(-3.23f,-2.6f,-2.47f,-1.65f,t);
    float scatter=window(2,127,height);
    float gust=1.f+.088f*sinf(12.18f*t)+.054f*cosf(7.98f*t+.36f);
    g.each([&](int i,int x,int y,int z){
        if(g.open[i]<=0)return;
        float a=xAt(x),b=yAt(y),c=zAt(z),l=fabsf(c);
        float dir=c<0?-1.f:1.f;
        Q f=g.q[i],s=g.tracer[i];
        float expansion=0;
        if(throttle>0&&b<23.f&&l<123.f&&fabsf(a)<60.f){
            float crossflow=dir*(1.48f*sinf(5.983f*t-.035f*l)+1.273f*sinf(10.842f*t-.144f*l+.54f*dir));
            float breadth=7.19f+scatter*2.11f+.65f*surge;
            float throat=window(breadth+4.8f,breadth-3.f,fabsf(a-crossflow))
                *window(-10.35f,-15.83f,b)*window(49.f,24.f,l)*window(0.f,6.2f,l);
            float curtain=onset*window(10.f,6.2f,fabsf(a))*window(7.8f,3.61f,l)
                  *window(1.89f,-.61f,b)*window(-16.f,-9.f,b);
            float side=dir*crossflow*.044f+.069f*sinf(5.142f*t-.33f*a-.084f*l);
            float speed=(196.f+8.1f*dir)*turn*gust*(1.f+head*.477f)*(dir<0?pulseN:pulseS);
            Q flow=vec(speed*side,speed*(.029f+.068f*sinf(14.45f*t+.65f*a-.21f*l)),dir*speed,2.65f*throttle+.51f*head);
            if(throat>0){
                float amount=throat*onset*window(.0f,.162f,throttle);
                f=mix(f,flow,amount*(1.f-expf(-39.f*dt)));
                s=mix(s,vec(1.21f*throttle,1.42f*throttle,.672f*throttle+.233f*head,.00871f*throttle),amount*min(1.f,33.f*dt));
                // Net addition of hot products on both sides of the divider.
                expansion=throat*turn*window(26.f,9.f,l)*11.43f;
            }
            if(curtain>0.f){
                float amount=curtain*turn*min(1.f,41.f*dt);
                f=mix(f,vec(.21f*a,-114.f*turn,1.16f*c,1.16f),amount);
                s=mix(s,vec(1.673f,1.67f,1.285f,.0023f),amount);
                expansion+=curtain*turn*2.37f;
            }
            // The entrainment layer on the roof of each outgoing stream
            // draws air under the platform. It only reaches the opening's
            // full width after the plume has broadened on ascent.
            if(b< -7.f&&b> -16.3f&&l<43.f){
                float roof=window(-7.5f,-10.f,b)*window(-16.3f,-12.6f,b)
                  *window(24.f,6.1f,fabsf(a))*window(43.f,16.f,l);
                float tangent=window(4.f,12.f,l);
                Q entrain=vec(-a*.72f,-8.1f-9.4f*(1.f-tangent),dir*(8.f+42.f*tangent),f[3]);
                f=mix(f,entrain,roof*turn*(1.f-scatter)*(1.f-expf(-14.4f*dt)));
            }
            // The surface sheet swept over the lip carries more steam and
            // less carbon than the interior of the trench.
            float r=sqrtf(a*a+c*c);
            // The vertical jet entrains air through the opening. Until
            // liftoff, much of the sheet is confined below the launcher.
            if(b>-.36f&&r<19.f){
                float collar=window(-2.f,1.f,b)*window(height+4.f,height-3.f,b);
                float exit=window(17.f,5.2f,r)*collar*turn;
                float down=27.f+74.f*window(11.2f,6.2f,r);
                float rho=f[3]*window(5.3f,14.f,r);
                f=mix(f,vec(-a*.61f,-down,-c*.61f,rho),exit*min(1.f,27.f*dt));
            }
            float apron=window(29.f+18.f*scatter,13.4f,r)*window(5.f,11.f,r)
                       *window(-4.42f+21.5f*scatter,-10.43f,b)*window(-17.f,-12.f,b);
            if(apron>.001f){
                float moving=.84f+.154f*sinf(6.19f*t+.31f*a-.083f*c);
                // Carried spray spills onto the apron as the plume grows wider
                // than the table opening. No independent source at lightoff.
                float u=turn*apron*1.29f*scatter*moving;
                float out=(24.54f+38.71f*scatter+head*17.31f)/max(r,1.f);
                f=mix(f,vec(a*out,1.81f+crossflow+scatter*13.7f,c*out,1.881f*throttle),u*min(1.f,8.75f*dt));
                s=mix(s,vec(.616f,.538f+.765f*scatter,.138f,.0146f*scatter),u*min(1.f,11.f*dt));
                expansion+=u*1.069f;
            }
        }
        // The mouth of the trench opens onto the plain. Divert some
        // horizontal momentum upward, and admit air at the free surface.
        // Local vaporization increases the displaced volume as pressure falls.
        if(l>24.f&&b<32.f&&f[3]>.009f){
            float axial=max(0.f,f[2]*(c<0?-1.f:1.f));
            float lip=c>0?53.1f:46.1f;
            float u=window(lip,lip+51.7f,l)*window(178.f,119.f,l)*window(32.f,-4.f,b);
            float gas=clamp(f[3]*1.43f,0.f,1.f);
            float curve=.00272f*u*((c<0?.892f:1.133f)+.637f*sinf(2.63f*t+c*.117f+.042f*a)+.126f*surge);
            float angle=clamp(curve*axial*dt,.0f,.28f);
            float lateral=sin(angle)*axial;
            f[1]+=lateral;
            f[2]*=cos(angle);
            float split=clamp(.092f*a-.195f+.155f*sinf(.347f*b+.417f*c+4.72f*t),-1.f,1.f);
            f[0]+=lateral*2.49f*split;
            expansion+=u*min(1.51f,axial*.0162f)*gas*window(.0f,.208f,throttle);
        }
        g.source[i]=expansion;
        // Buoyancy is bounded by dilution with cool air. Temperature,
        // droplets and entrained soot have different lifetimes.
        float heat=clamp(s[0],.0f,1.47f);
        float rise=9.80665f*heat/(.488f+heat)-.611f*s[1];
        f[1]+=dt*rise;
        float speed=norm(f);
        float air=window(36.f,144.f,l);
        float drag=(.010f+(.000587f+.00312f*air)*speed)*dt;
        // Entrainment in the freshly injected jet dilutes the optically
        // active fraction. Outside it, drag exchanges momentum with the
        // air while the suspended aerosol follows its own decay law.
        Q ambient=wind[y];
        ambient[3]=f[3]*window(1.35f,4.5f,t)*(1.f-window(.0f,.2f,expansion));
        f=mix(f,ambient,drag);
        if(speed>227.f){
            float rho=f[3];
            f*=227.f/speed;
            f[3]=rho;
        }
        f[3]=clamp(f[3]*(1.f-dt*.0423f),0.f,3.f);
        g.q[i]=f;
        s[0]*=1.f-.329f*dt;
        s[1]*=1.f-.062f*dt;
        s[2]*=1.f-.565f*dt;
        // Liquid is a separate advected phase with a finite relaxation time.
        s[3]=airColumn[y].evolve(s[0],s[1],s[3],dt);
        g.tracer[i]=s;
    });
}
struct State{unsigned char density,heat,gas,u,v,w;};
static void dump(const std::string& folder,int frame,float t){
    auto &g=field;
    char file[64];snprintf(file,sizeof(file),"/%04d.vol",frame);
    FILE *f=fopen((folder+file).c_str(),"wb");
    if(!f)std::abort();
    int dim[3]={g.nx,g.ny,g.nz};
    fwrite(dim,4,3,f);fwrite(&spacing,4,1,f);fwrite(&t,4,1,f);
    int count=0;
    float speed=0,reach=0,height=0,wide=0;
    double mass=0.;
    auto decode=[](float x){return uint8_t(clamp(x*255.f+.5f,0.f,255.f));};
    auto encode=[&](float a){return decode(.5f+.03125f*copysignf(sqrtf(fabsf(a)),a));};
    std::vector<State> row(g.nx);
    for(int z=1;z<=g.nz;++z)for(int y=1;y<=g.ny;++y){
        int lo=g.nx,hi=-1;
        for(int x=1;x<=g.nx;++x){
            int i=g.at(x,y,z);Q q=g.q[i],s=g.tracer[i];
            float density=Steam::aerosol(q[3],s[0],s[2],s[3]);
            if(density<.004f){row[x-1]={};continue;}
            if(density>.079f){
                reach=max(reach,fabsf(zAt(z)));
                height=max(height,yAt(y));wide=max(wide,fabsf(xAt(x)));
                count++;
            }
            mass+=density;
            speed=max(speed,norm(q));
            lo=min(x-1,lo);hi=x-1;
            row[x-1]={decode(sqrtf(density*.364f)),decode(sqrtf(s[0]*.685f)),decode(sqrtf(s[2]*.74f)),
                encode(q[0]),encode(q[1]),encode(q[2])};
        }
        uint16_t start=lo,n=hi<lo?0:hi+1-lo;
        fwrite(&start,2,1,f);fwrite(&n,2,1,f);
        if(n)fwrite(row.data()+start,sizeof(State),n,f);
    }
    fclose(f);
    if(frame%3==0){
        printf("#%d MET%7.2f extent %4.0f/%4.0f/%4.0f speed max%6.1f active cells %d mass %.0f\n",
                frame,t,wide,height,reach,speed,count,mass*spacing*spacing*spacing);
        fflush(stdout);
    }
}
int main(int argc,char**argv){
    if(argc<2)return 1;
    Flight::init();build();
    std::filesystem::create_directories(argv[1]);
    float stop=argc>2?atof(argv[2]):28.f;
    auto start=std::chrono::steady_clock::now();
    int frame=0;
    for(;;){
        float t=-6.5f+frame/float(snapshots);
        if(t>stop+.001f)break;
        dump(argv[1],frame++,t);
        if(t< -3.5f||t>stop-.001f)continue;
        int sub=hz==84?(t<2.5f?6:t<7.f?5:t<12.f?4:3):hz/snapshots;
        float dt=1.f/(snapshots*sub);
        for(int k=0;k<sub;k++){
            float met=t+dt*(k+.5f);
            float cell=initialSpacing*PadVolume::size(met+.5f*dt);
            field.advect(dt,cell/spacing-1.f);
            if(cell!=spacing){
                spacing=field.dx=cell;
                build(false);
            }
            field.confine(dt,2.186f);
            drive(met,dt);
            field.project(hz==84?28:hz==42?21:15);
        }
    }
    double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    printf("%d frames in %.2f s (%.2f s/frame)\n",frame,elapsed,elapsed/frame);
}
