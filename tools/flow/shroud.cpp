// Optical mixing in the thin annular outer layer, for the first few
// metres of a visible plume. Unwrap the mean cylindrical surface. Follow
// it in a periodic moving frame as it mixes into the hot products on one
// side and colder ambient on the other. These are dimensionless visual
// tracers. No engine internals or chemical kinetics are resolved here.
#include "grid.hpp"
#include <chrono>
using namespace Flow;
namespace {
constexpr float pi=3.14159265359f;
constexpr int nx=256,ny=64,nz=224,arc=191,layers=96,period=111;
constexpr float dx=2.f*pi*1.82f/nx,dt=.0234375f;
using Domain=Grid<nx,ny,nz,true>;
static Domain g(dx);
// Velocity xyz and density of cool absorbing particles in q. Tracer
// components are hot material, normalized thermal energy, dispersed
// material and an optical history that follows the rolling interfaces.
static Q inlet[ny+2],base[ny+2];
struct Record{float dim,defect,width,light;};
static Record history[period][layers][arc];
inline float radius(int y){return (y-(ny+1)*.5f)*dx;}
void initialize(){
    for(int y=1;y<=ny;y++){
        float r=radius(y);
        float hot=window(-.23f,-.38f,r);
        float total=window(.065f,-.06f,r);
        float film=total-hot;
        inlet[y]=vec(0,0,.765f*hot-.364f*(1.f-total),film);
        base[y]=vec(hot,hot+.245f*film,0,film);
    }
    parallel(nz,[](int layer){
        int z=layer+1;
        float phase=(z-.5f)*2*pi/nz;
        for(int x=1;x<=nx;x++){
            float theta=(x-.5f)*2*pi/nx;
            float a=0,b=0,c=0,d=0;
            for(int n=1;n<=23;n++){
                float f=theta*(1+(n*17)%37)+phase*((n*13)%33-16);
                float h=theta*(2+(n*11)%41)+phase*((n*9)%35-17);
                a+=sinf(f+rand01(n*11)*2*pi);
                b+=cosf(h+rand01(n*3+7)*2*pi);
                c+=sinf(h+rand01(n*13+1)*2*pi);
                d+=cosf(f+rand01(n*37)*2*pi);
            }
            for(int y=1;y<=ny;y++){
                int i=g.at(x,y,z);
                float r=radius(y);
                float hot=window(-.23f,-.38f,r+.0061f*a);
                float total=window(.065f,-.06f,r+.0075f*b);
                float film=total-hot;
                float inner=expf(-sq((r+.308f)*7.12f));
                float outer=expf(-sq(r*7.84f));
                float noise=(rand01(2*i+3)-.5f)*(inner+outer);
                float sy=.024f*inner*c+.023f*outer*d;
                g.q[i]=vec(.015f*(inner*b+outer*a)+.134f*noise,
                           sy+.118f*noise,.765f*hot-.364f*(1.f-total)+.049f*noise,film);
                g.tracer[i]=vec(hot,hot+.245f*film,0,film);
            }
        }
    });
    g.project(37);
}
void transfer(){
    g.bounds(g.q,g.tracer);
    g.each([](int i,int,int y,int){
        auto laplace=[i](const Q* a){
            return a[i-1]+a[i+1]+a[i-Domain::row]+a[i+Domain::row]
                +a[i-Domain::plane]+a[i+Domain::plane]-6.f*a[i];
        };
        Q v=g.q[i]+laplace(g.q.data())*vec(.005f,.005f,.005f,.0273f);
        Q s=g.tracer[i]+laplace(g.tracer.data())*vec(.042f,.0691f,.056f,.029f);
        float hot=clamp(s[0],0.f,1.f);
        float unburnt=clamp(v[3],0.f,1.f);
        float mixed=window(.039f,.294f,hot);
        float active=window(.274f,.651f,s[1]);
        // Energy exchange first disperses the dark material. The resulting
        // optically active intermediate has a short finite residence time.
        float loss=unburnt*(1.f-expf(-dt*(.093f+9.74f*active*(.058f+.942f*mixed))));
        v[3]=unburnt-loss;
        s[2]=clamp((s[2]+loss)*expf(-dt*3.52f),0.f,1.f);
        s[1]=clamp(s[1]+loss*.445f-dt*(.081f*s[1]*(1.f-hot)),0.f,1.44f);
        float buffer=window(.87f,1.33f,fabsf(radius(y)));
        g.predict[i]=mix(v,inlet[y],buffer);
        g.tracerTemp[i]=mix(s,base[y],buffer);
    });
    g.q.swap(g.predict);g.tracer.swap(g.tracerTemp);
}
void storeLayer(int n){
    float total=0,spatial=0,j=0,active=0,massLo=1.e3,massHi=0;
    for(int k=0;k<period;k++)for(int x=0;x<arc;x++){
        float a=(x+.5f)*nx/arc+.5f,b=(k+.5f)*nz/period+.5f;
        float weight=0,radiusSum=0,squareSum=0,glow=0,rest=0;
        for(int y=1;y<=ny;y++){
            auto cell=g.locate(a,y,b);
            Q q=cell.read(g.q.data()),s=cell.read(g.tracer.data());
            float cold=q[3],r=radius(y);
            weight+=cold;radiusSum+=cold*r;squareSum+=cold*r*r;
            glow+=s[2];rest+=s[3];
        }
        float mean=radiusSum/max(.00001f,weight);
        float sigma=sqrtf(max(.0001f,squareSum/max(.00001f,weight)-mean*mean));
        float column=weight*dx/.305f;
        float emission=glow*dx/.305f;
        history[k][n][x]={column,mean,sigma,emission};
        total+=column;active+=emission;j+=rest*dx/.305f;
        spatial+=column*column;massLo=min(massLo,column);massHi=max(massHi,column);
    }
    float inv=1.f/(arc*period);total*=inv;
    if(n%5==0){
        printf("Layer %2d opacity %.4f +/- %.3f [%5.3f %.3f] active %.4f material %.3f\n",
            n,total,sqrtf(max(0.f,spatial*inv-total*total)),massLo,massHi,active*inv,j*inv);
        fflush(stdout);
    }
}
void save(FILE* out){
    auto byte=[](float value){return uint8_t(clamp(value*255.f+.5f,0.f,255.f));};
    // Include the duplicated guard samples in both periodic dimensions.
    constexpr int stride=arc+1,plane=stride*layers,count=(period+1)*plane;
    std::vector<uint8_t> packed(4*count);
    uint8_t previous[stride][4]={};
    for(int k=0;k<=period;k++)for(int y=0;y<layers;y++)for(int x=0;x<=arc;x++){
        Record a=history[k%period][y][x%arc];
        if(!(a.dim>=0.f&&a.width<1.5f&&fabsf(a.defect)<1.5f&&a.light>=0.f))abort();
        uint8_t value[]={byte(sqrtf(a.dim)*.537f),byte(.5f+.615f*(a.defect+.15f)),
            byte(a.width*1.921f),byte(sqrtf(a.light)*1.24f)};
        // Delta code along material age. Adjacent sections are very
        // similar. This is lossless even across modulo-256 overflow.
        for(int c=0;c<4;c++){
            packed[c*count+k*plane+y*stride+x]=value[c]-(y?previous[x][c]:0);
            previous[x][c]=value[c];
        }
    }
    if(fwrite(packed.data(),1,packed.size(),out)!=packed.size())abort();
}
}
int main(int argc,char** argv){
    if(argc!=2)return 1;
    auto start=std::chrono::steady_clock::now();initialize();
    for(int t=0;t<layers;t++){
        if(t)for(int n=0;n<2;n++){
            g.advect(dt);
            g.confine(dt,1.681f);
            transfer();
            g.project(15);
        }
        storeLayer(t);
    }
    FILE *out=fopen(argv[1],"wb");if(!out)return 1;
    save(out);fclose(out);
    printf("%.2f seconds\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
}
