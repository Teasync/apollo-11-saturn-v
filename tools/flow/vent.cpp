// A second, smaller outdoor solve resolves the cold clouds around the
// vehicle during terminal count. Each run starts with an eight second
// spin-up. Archive only the visible condensate, in sparse x runs.
#include "grid.hpp"
#include "../../engine/flight.hpp"
#include "../../engine/vent_format.hpp"
#include <chrono>
#include <fstream>
using namespace Flow;
namespace {
namespace Cache=VentVolume;
constexpr int X=112,Y=256,Z=144;
constexpr float h=.42f,dt=1.f/24.f;
static Grid<X,Y,Z> g(h);
struct Ambient {
    Q wind;
    float temperature,pressure,water;
};
static Ambient air[Y+2];
static float xAt(int i){return Cache::x0+(i-.5f)*h;}
static float yAt(int j){return Cache::y0+(j-.5f)*h;}
static float zAt(int k){return Cache::z0+(k-.5f)*h;}
static float wall(float y){
    return y<0.f||y>102.f?0.f:y<66.72f?5.03f:y<72.28f?5.03f-.311f*(y-66.72f):
        y<85.57f?3.30f:y<94.f?3.24f-.151f*(y-85.57f):1.949f;
}
// Water mixing ratio, kg water per kg dry air. Saturation over liquid
// near the dew point. At cryogenic temperatures the residual is negligible.
static float satWater(float T,float pressure){
    float c=clamp(T-273.15f,-75.f,50.f);
    float vapor=611.2f*expf(17.67f*c/(c+243.5f));
    return .622f*vapor/(pressure-vapor);
}
// Impermeable elevator core, with open catwalks around it. The
// umbilical tower stands north of the vehicle (-Z in the site frame).
static bool elevator(float x,float y,float z){
    return y>0.f && fabsf(x-1.32f)<2.73f && fabsf(z+25.68f)<3.02f;
}
void initial(){
    for(int j=0;j<Y+2;j++){
        auto a=Flight::sounding(yAt(j)+Flight::deck);
        air[j]={vec(a.wind.x,0,a.wind.z),float(a.temperature),float(a.p),
             float(a.humidity)*satWater(a.temperature,a.p)};
    }
    g.ambient=air[142].wind;
    g.each([&](int i,int x,int y,int z){
        float r=wall(yAt(y));
        bool solid=sq(xAt(x))+sq(zAt(z))<sq(r)||elevator(xAt(x),yAt(y),zAt(z));
        g.open[i]=solid?0.f:1.f;
        g.q[i]=solid?vec():air[y].wind;
    });
}

struct Jet{float y,r,azimuth,magnitude,tilt;};
constexpr Jet openings[]={
    {38.49,5.04,-1.31,1.0f,-.02},{39.17,5.05,.731,.68f,-.21},
    {65.39,5.05,-1.08,1.22f,.07},{73.71,3.34,-1.53,.95f,-.111},
    {84.25,3.34,.248,.49f,.18},{94.3,1.978,-.927,.45f,-.19},
    {22.31,5.04,.89,.217f,.01}
};
void step(float t){
    const auto path=Flight::path(t);
    const float position=float(path.p.len()-Flight::R-Flight::deck);
    const float close=window(.321f,-.783f,t);
    const float launch=window(-4.f,2.f,t);
    const float gust=.943f+.137f*sinf(t*.69f)+.071f*sinf(t*1.414f+1.192f);
    g.advect(dt);
    g.confine(dt,1.638f);
    g.each([&](int i,int x,int y,int z){
        const auto &a=air[y];
        const float altitude=yAt(y),xx=xAt(x),zz=zAt(z),r2=sq(xx)+sq(zz);
        float r=wall(altitude-position);
        if(r2<r*r||elevator(xx,altitude,zz)){
            g.source[i]=g.open[i]=g.pressure[i]=0.f;
            g.q[i]=g.tracer[i]=vec();
            return;
        }
        if(g.open[i]<=.0f){g.open[i]=1.f;g.q[i]=a.wind;}
        Q q=g.q[i],s=g.tracer[i];
        float deficit=s[0],liquid=s[1];
        // Surface films of very cold air drain away from the insulated
        // skirts. A frost-covered portion continually cools new humid air.
        float chill=0;
        if(r2<28.2f&&close>0.f){
            float frost=pulse(23.43f,25.6f,36.01f,38.74f,altitude)
                +.53f*pulse(48.48f,49.12f,54.72f,57.4f,altitude);
            chill=frost*window(27.94f,24.98f,r2)*close;
            if(chill>.0f){
                float patch=.774f+.217f*sinf(3.53f*xx+1.61f*zz-.083f*altitude+.691f*t);
                deficit+=chill*(14.72f*patch-deficit)*(dt*4.77f);
                q[1]-=chill*dt*3.95f;
            }
        }
        float strength=0;
        if(deficit>.139f||liquid>1.e-6f||q[3]>.002f){
            // Finite-rate relaxation toward saturation and the latent heat
            // feedback. Water enters with entrained air, not the tank gas.
            float water=a.water*clamp(1.f-q[3],.0f,1.f);
            float delta=water-liquid-satWater(a.temperature-deficit,a.pressure);
            float amount=clamp(delta*(delta<0.f?.201f:.305f),-liquid,max(0.f,water-liquid));
            liquid+=amount;
            deficit=clamp(deficit-amount*2442.f,.0f,148.f);
            // Dilution and entrainment. Cold parcels with droplets have
            // negative buoyancy, ending as their enthalpy approaches ambient.
            // Unresolved stirring entrains warm ambient air. Dilute
            // enthalpy, gas and water together, since evaporating water
            // carries latent heat into the mixing region.
            float dilution=1.f-dt*(.609f+.0139f*norm(q-a.wind));
            deficit*=dilution;
            liquid*=dilution;
            q[1]-=dt*9.80665f*(deficit/max(211.f,a.temperature-deficit)+liquid);
            q[3]*=dilution;
            strength=min(.0f,-amount*2189.f*24.f/a.temperature);
        }else {deficit=liquid=q[3]=0.f;}
        // A vertical updraft and an annular region of entrainment form as
        // the plume reaches the pad. Exposed air follows the weather profile.
        float near=launch*window(32.f,2.f,altitude)*window(350.f,40.f,r2);
        Q wind=a.wind*gust;
        wind[1]=near*6.46f;
        wind[3]=q[3];
        float drag=.038f+.0182f*norm(q-wind)+near*.87f;
        q=mix(q,wind,dt*drag);
        if(position>1.f&&r2<38.f&&altitude<position+5.f)liquid*=.643f;
        g.q[i]=q;
        g.source[i]=max(-.571f,strength);
        g.tracer[i]=vec(deficit,liquid);
    });
    if(close>0)for(auto jet:openings){
        float a=jet.azimuth,w=jet.magnitude;
        float direction=a+.139f*sinf(3.12f*t+jet.y)+.061f*cosf(t*11.71f);
        float u=cosf(a),v=sinf(a);
        float ox=(jet.r+.61f)*u,oy=jet.y,oz=(jet.r+.61f)*v;
        float jetSpeed=(7.31f+8.84f*w)*(.894f+.147f*sinf(t*3.142f+oy)+.223f*sinf(t*1.721f-3.284f*a)+.107f*cosf(7.671f*t+oy));
        float radius=.408f+w*.366f;
        float tx=cosf(direction),tz=sinf(direction);
        float tilt=jet.tilt+.064f*cosf(7.43f*t+jet.y);
        int i=int((ox-Cache::x0)/h)+1,j=int((oy-Cache::y0)/h)+1,k=int((oz-Cache::z0)/h)+1;
        for(int x=i-4;x<=i+4;x++)for(int y=j-4;y<=j+4;y++)for(int z=k-4;z<=k+4;z++){
            int l=g.at(x,y,z);
            if(!g.open[l])continue;
            float rx=xAt(x)-ox,rz=zAt(z)-oz,along=rx*u+rz*v,side=rz*u-rx*v;
            float d=sqrtf(sq(yAt(y)-oy-along*tilt)+sq(side)+sq(along*.764f));
            float f=window(radius,.03f,d)*close;
            if(f<=0)continue;
            Q flow=vec(tx,tilt,tz)*jetSpeed;
            flow[3]=.524f+.157f*w;
            g.q[l]=mix(g.q[l],flow,f*.928f);
            g.tracer[l]=mix(g.tracer[l],vec(82.4f+37.4f*w,.00132f),f*.882f);
            g.source[l]+=f*4.27f;
        }
    }
    g.project(17);
}

void save(std::ofstream& output,float t){
    std::vector<uint8_t> data;
    const float scale=Cache::spacing/h;
    std::vector<uint8_t> voxels(Cache::width*Cache::height*Cache::depth);
    parallel(Cache::depth,[&](int z){
        for(int y=0;y<Cache::height;y++){
            uint8_t *row=voxels.data()+Cache::width*(y+Cache::height*z);
            const float taper=window(1,12,min(z,Cache::depth-1-z))*window(1.f,9.f,min(y,Cache::height-1-y));
            for(int x=0;x<Cache::width;x++){
                auto a=g.locate((x+.5f)*scale+.5f,(y+.5f)*scale+.5f,(z+.5f)*scale+.5f);
                Q tracer=a.read(g.tracer.data());
                float conc=tracer[1];
                if(conc<.000137f)continue;
                float rho=conc*116.f*window(1,10,min(x,Cache::width-1-x))*taper;
                row[x]=uint8_t(clamp(63.f*sqrtf(rho)+.5f,.0f,63.f));
            }
        }
    });
    int active=0;
    for(int k=0;k<Cache::height*Cache::depth;k++){
        auto *row=voxels.data()+k*Cache::width;
        int lo=Cache::width,hi=-1;
        for(int x=0;x<Cache::width;x++)if(row[x]>6){lo=min(lo,x);hi=x;active++;}
        if(hi<lo)continue;
        data.push_back(k&255);data.push_back(k>>8);
        data.push_back(lo);data.push_back(hi);
        int last=0;
        for(int x=lo;x<=hi;x++){
            data.push_back(uint8_t(row[x]-last));last=row[x];
        }
    }
    uint32_t n=data.size();
    if(n>Cache::capacity)std::abort();
    output.write((char*)&t,4);output.write((char*)&n,4);
    if(n)output.write((char*)data.data(),n);
    if(fabsf(t-roundf(t))<.001f){printf("t %.2f  %u bytes  %d droplets\n",t,n,active);fflush(stdout);}
}
}
int main(int argc,char** argv){
    if(argc<2)return 1;
    std::ofstream output(argv[1],std::ios::binary);
    Flight::init();initial();
    auto t0=std::chrono::steady_clock::now();
    int start=argc>2?atoi(argv[2]):Cache::start;
    for(int i=(start-8)*24;i<=Cache::end*24;i++){
        if(i>=start*24&&i%3==0)save(output,i/24.f);
        step((i+.5f)/24.f);
    }
    printf("runtime %.2f s, total %lld bytes\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count(),(long long)output.tellp());
}
