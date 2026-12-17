// Recirculation above the launcher in the seconds before liftoff. This is
// the low-speed fluid outside the five supersonic jets. Separate sources at
// the bell rims feed the transient and the developing downward jet entrains
// the same mixture through the cutout. Visual model fitted to film, not CFD
// for predicting loads or detailed chemistry.
#include "grid.hpp"
#include "../../engine/flight.hpp"
#include <array>
#include <chrono>
using namespace Flow;
namespace {
#ifdef PREVIEW
constexpr int samples=1;
#else
constexpr int samples=2;
#endif
constexpr int X=128*samples,Y=80*samples,Z=128*samples,FPS=32,HZ=160*samples;
constexpr float dx=.21875f/samples,dt=1.f/HZ;
static Grid<X,Y,Z> g(dx);
constexpr float base=-14*dx*samples;
float xx(int i){return (i-.5f-X*.5f)*dx;}
float yy(int i){return (i-.5f)*dx+base;}
struct Place{
    float a,b,r,d,edge;
    int id;
};
static Place position[(X+2)*(Z+2)];
static Q wind;
void initialize(){
    Flight::init();
    auto air=Flight::sounding(27.);
    auto frame=Flight::stack(-3.).r;
    wind=vec(frame.x.dot(air.wind),0.f,frame.z.dot(air.wind));
    g.ambient=wind;
    for(int z=1;z<=Z;z++)for(int x=1;x<=X;x++){
        float a=xx(x),b=xx(z),r=hypotf(a,b);
        int id=fabsf(a)>fabsf(b)?(a>0?0:2):(b>0?1:3);
        if(max(fabsf(a),fabsf(b))<2.235f)id=4;
        float u=a-(id==0?4.47f:id==2?-4.47f:0.f);
        float v=b-(id==1?4.47f:id==3?-4.47f:0.f);
        float d=hypotf(u,v),edge=max(fabsf(a),fabsf(b));
        position[x+(X+2)*z]={u,v,r,d,edge,id};
        for(int y=1;y<=Y;y++){
            int i=g.at(x,y,z);
            float h=yy(y);
            float bellRadius=1.849f-.798f*window(0.f,2.34f,h);
            bool solid=h<0.f?edge>7.04f:(h<2.76f?d<bellRadius:r<5.047f);
            if(h>2.68f&&h<10.4f&&id<4)
                solid|=d<(1.877f-.221f*max(0.f,h-4.45f));
            g.open[i]=solid?0.f:1.f;
            g.q[i]=solid?vec():wind*(.35f+.65f*window(-.3f,6.f,h));
        }
    }
}
void step(float t){
    g.advect(dt);
    g.confine(dt,11.734f);
    float exhaust[5],surge[5],vapour[5];
    constexpr float zero[]={-3.126f,-3.069f,-3.188f,-2.948f,-3.436f};
    for(int j=0;j<5;j++){
        float age=t-zero[j];
        exhaust[j]=sqrtf(float(Flight::f1Power(t,j)));
        surge[j]=pulse(-.297f,-.058f,.181f,.471f,age);
        vapour[j]=pulse(-.412f,-.12f,.099f,.376f,age);
    }
    const float sink=window(-2.831f,-2.21f,t);
    g.each([&](int i,int x,int y,int z){
        if(!g.open[i]){g.q[i]=g.tracer[i]=vec();g.source[i]=0.f;return;}
        auto [u,v,r,d,edge,id]=position[x+(X+2)*z];
        float h=yy(y);
        Q q=g.q[i],s=g.tracer[i];
        float dilation=0.f;
        if(d<3.3f&&h<.83f){
            float tuft=.364f*sinf(3.143f*u+2.22f*v+t*25.34f+id*4.76f)
                +.271f*sinf(4.31f*v-3.652f*h-19.43f*t)+.169f*sinf(5.94f*u-5.3f*v-38.71f*t);
            float band=window(2.35f,1.922f,d)*window(1.21f,1.617f,d)
                      *window(.733f,.15f,h)*window(-1.26f,-.546f,h);
            float pulse=surge[id]*(1.f-.735f*exhaust[id]);
            float inject=band*vapour[id];
            if(inject>.0f){
                float f=min(1.f,dt*38.43f*inject);
                float phase=1.437f*u-1.82f*v+id*3.211f;
                float swirl=3.17f*sinf(phase-21.31f*t)+3.212f*cosf(-1.72f*u+4.747f*h+9.42f*t);
                float radial=(8.326f+8.71f*tuft+.812f*swirl)*pulse;
                float up=(15.3f+14.35f*tuft+1.714f*swirl)*pulse;
                float seed=clamp((.517f+.419f*tuft)*surge[id],.0f,.77f);
                // Density, unburned fraction, air deficit, sensible heat
                // and soot. The outer wall film contains excess fuel.
                q=mix(q,vec(radial*u+swirl*v,up,radial*v-swirl*u,1.36f+.64f*tuft),f);
                s=mix(s,vec(1.16f,.73f-.16f*tuft,seed,.58f),f);
                dilation+=band*(25.21f+21.78f*tuft+.844f*swirl)*pulse;
            }
            if(h<.05f){
                float inner=window(2.13f,1.53f,d)*sq(exhaust[id]);
                q=mix(q,vec(.114f*u,-34.f,.114f*v),min(1.f,inner*dt*47.f));
                s*=1.f-min(1.f,inner*dt*49.f);
            }
        }
        // A compressible pressure source approximates the growing volume
        // of hot products. Fuel-limited and entrained-air-limited regions
        // both advect in the same pressure field. Redundant oxygen is
        // represented by the complement of tracer 1 (zero in ambient air).
        float heat=s[2];
        float contact=window(.137f,.411f,heat);
        float air=max(.0f,1.f-s[1]);
        float rate=min(s[0],air*1.38f)*contact;
        float burn=min(s[0],rate*dt*12.41f);
        s[0]-=burn;
        s[1]=clamp((s[1]+burn*.632f)*(1.f-dt*.839f),0.f,1.f);
        heat+=burn*1.226f;
        float cooling=(1.016f+.849f*heat)*dt;
        s[2]=min(1.52f,heat*(1.f-cooling));
        s[3]=clamp((s[3]+burn*.792f)*(1.f-dt*(.279f+2.684f*air*contact)),0.f,1.42f);
        dilation+=rate*9.82f;
        q[1]+=dt*9.81f*heat/(heat+.147f);
        if(r>5.14f&&r<9.6f&&h<7.61f){
            // Detached vortices rise in the lee of the nozzle bells. The
            // rapidly increasing axial momentum draws them back down.
            float updraft=window(5.41f,6.21f,r)*window(9.37f,6.86f,r)
                     *window(-.4f,.92f,h)*window(7.31f,2.73f,h);
            q[1]+=updraft*dt*10.21f*(1.f-sink)*heat*(12.29f-q[1]);
        }
        float capture=sink*window(13.1f,5.93f,r)*window(14.6f,1.942f,h);
        float drain=window(-1.63f,-2.78f,h)*window(7.65f,6.42f,edge);
        // The lower boundary is open for the flow into the deflector.
        dilation-=drain*(17.776f*sink+2.77f);
        float inv=1.f/max(r,.25f);
        float yRate=-10.65f-14.1f*window(5.5f,1.f,h);
        Q goal=vec(-xx(x)*inv*14.8f,yRate,-xx(z)*inv*14.8f,q[3]);
        q=mix(q,goal,dt*5.83f*capture);
        float dilution=.228f+.021f*norm(q-wind);
        q=mix(q,wind,dt*dilution);
        s*=1.f-.56f*dt*dilution;
        g.q[i]=q;g.tracer[i]=s;g.source[i]=dilation;
    });
    g.project(12+10*samples);
}

// Rows of first differences. Velocity is mass-weighted on a separate
// half-resolution lattice. Each bracketing key includes both fields.
using Byte=unsigned char;
struct Pixel{Byte r,g,b;};
struct FlowSample{Q v=vec();};
int quant(float f,int levels){return int(clamp(f,0.f,1.f)*levels+.5f);}
void save(FILE*out,float met){
    constexpr int X=128,Y=80,Z=128;
    std::vector<Byte> packed;
    std::vector<FlowSample> field(X*Y*Z/8);
    std::array<Pixel,X> row;
    int cells=0;
    float peak=0,lum=0,ymax=0,rmax=0;
    auto put=[&](int begin,int end,int width){
        if(end<begin){packed.push_back(width);return;}
        packed.push_back(begin);packed.push_back(end);
        for(int c=0;c<3;c++){
            int last=0;
            for(int x=begin;x<=end;x++){
                int v=c==0?row[x].r:c==1?row[x].g:row[x].b;
                packed.push_back(Byte(v-last));last=v;
            }
        }
    };
    for(int z=0;z<Z;z++)for(int y=0;y<Y;y++){
        int start=X,end=-1;
        for(int x=0;x<X;x++){
            Q q=vec(),s=vec();
            float weight0=0.f;
            for(int a=0;a<samples;a++)for(int b=0;b<samples;b++)for(int c=0;c<samples;c++){
                int i=g.at(x*samples+a+1,y*samples+b+1,z*samples+c+1);
                float w=g.q[i][3]+.011f;
                q+=g.q[i]*w;s+=g.tracer[i]*w;weight0+=w;
            }
            q/=weight0;s/=weight0;
            float mass=clamp(q[3],0.f,2.45f);
            float h=s[2];
            if(!std::isfinite(h+mass+norm(q)))std::abort();
            row[x]={};
            if(mass<.027f)continue;
            float ox=clamp(1.f-s[1],0.f,1.f);
            float mix=window(.031f,.235f,mass);
            float soot=clamp(s[3]*1.632f/(mass+.022f),.0f,1.f);
            float bright=window(.69f,1.09f,h)*mass;
            if(mass>.169f){
                ymax=max(ymax,yy((y+1)*samples));rmax=max(rmax,hypotf(xx((x+1)*samples),xx((z+1)*samples)));
                cells++;
            }
            lum+=bright;
            peak=max(h,peak);
            row[x]={Byte(quant(sqrtf(mass/2.45f),63)),Byte(quant(h/1.46f,127)),
                Byte(quant(mix*soot*(1.f-.26f*ox),31))};
            start=min(start,x);end=max(end,x);
            auto& v=field[x/2+X/2*(y/2+Y/2*(z/2))].v;
            float weight=sqrtf(mass);
            q[3]=1.f;v+=q*weight;
        }
        put(start,end,X);
    }
    for(int z=0;z<Z/2;z++)for(int y=0;y<Y/2;y++){
        int start=X/2,end=-1;
        for(int x=0;x<X/2;x++){
            auto v=field[x+X/2*(y+Y/2*z)].v;
            row[x]={31,31,31};
            if(v[3]<=.0f)continue;
            auto code=[&](int c){return Byte(quant(.5f+v[c]/(48.f*v[3]),62));};
            row[x]={code(0),code(1),code(2)};
            start=min(start,x);end=max(end,x);
        }
        put(start,end,X/2);
    }
    uint32_t size=packed.size();
    fwrite(&met,4,1,out);fwrite(&size,4,1,out);fwrite(packed.data(),1,size,out);
    printf("MET %7.3f live %6d height %5.2f radius %5.2f energy %6.3f luminous %7.0f size %6u\n",
            met,cells,ymax,rmax,peak,lum,size);
    fflush(stdout);
}
}
int main(int argc,char**argv){
    if(argc!=2)return 1;
    initialize();
    FILE*out=fopen(argv[1],"wb");if(!out)return 2;
    for(int i=0;i<=HZ*5/2;i++){
        float t=-4.f+i/float(HZ);
        if(i%(HZ/FPS)==0)save(out,t);
        step(t+dt*.5f);
    }
    return fclose(out);
}

