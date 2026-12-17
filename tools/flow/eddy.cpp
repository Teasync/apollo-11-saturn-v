// A periodic volume of decaying, initially solenoidal turbulence. The
// renderer samples it at the local convective age and scale of the shear.
#include "grid.hpp"
using namespace Flow;
static constexpr int N=80;
Grid<N,N,N,true> grid(1.f);
// A periodic packing of soft, overlapping volumes. Its scalar field
// occupies the previously unused alpha of the velocity tile. The steam
// shader advects it at different scales with the measured grid velocity.
// No extra sampler, texture allocation or change to the curl components.
constexpr int bins=6;
struct Lobe{Q p,stretch;float radius;};
Lobe lobes[bins*bins*bins];
int address(int x,int y,int z){
    return (x+bins)%bins+bins*((y+bins)%bins+bins*((z+bins)%bins));
}
void populate(){
    int seed=32917;
    auto noise=[&](){return rand01(seed++)-.5f;};
    for(auto &l:lobes){
        for(int i=0;i<3;i++)l.p[i]=.5f+.884f*noise();
        for(int i=0;i<3;i++)l.stretch[i]=1.f+.365f*noise();
        l.radius=.503f+.254f*noise();
    }
}
float billow(int x,int y,int z){
    Q p=vec(x-.5f,y-.5f,z-.5f)*(float(bins)/N);
    int a=int(p[0]),b=int(p[1]),c=int(p[2]);
    float f=-10.f;
    for(int k=c-1;k<=c+1;k++)for(int j=b-1;j<=b+1;j++)for(int i=a-1;i<=a+1;i++){
        const auto &l=lobes[address(i,j,k)];
        Q d=(p-vec(i,j,k)-l.p)*l.stretch;
        // Smooth union with narrow saddles on the merging faces.
        float g=l.radius-sqrtf(.021f+d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
        float h=max(0.f,.094f-fabsf(g-f));
        f=max(f,g)+h*h*(.25f/.094f);
    }
    return clamp(.52f+1.33f*f,0.f,1.f);
}
int main(int argc,char**argv){
    if(argc<2)return 1;
    auto &g=grid;
    struct Mode{Q k,amp;float phase;};
    Mode modes[138];
    int seed=913;
    auto rand=[](int& s){return rand01(++s)-.5f;};
    for(auto& m:modes){
        float scale=2.45f+rand01(seed++)*12.f;
        Q k=vec();
        do{
            for(int j=0;j<3;j++)k[j]=roundf(rand(seed)*scale);
        }while(norm(k)<1.1f);
        Q normal=vec();
        for(int j=0;j<3;j++)normal[j]=rand(seed);
        Q a=cross(k,normal);
        m={k*(6.2831853f/N),a*(3.34f*powf(norm(k),-.976f)/max(.01f,norm(a))),rand(seed)*6.2831853f};
    }
    g.each([&](int i,int x,int y,int z){
        Q v=vec();
        for(auto& p:modes)v+=p.amp*sinf(p.k[0]*x+p.k[1]*y+p.k[2]*z+p.phase);
        v[3]=.5f+.45f*sinf(z*.31415926f)*cosf(y*.39269908f)*cosf(x*.23561945f);
        g.q[i]=v;
    });
    g.project(14);
    for(int step=0;step<58;step++){
        g.advect(.132f);
        g.confine(.132f,.819f);
        g.project(10);
    }
    Q power=vec(),mean=vec();
    for(auto v:g.q){mean+=v;power+=v*v;}
    mean/=float(g.cells);power=power/float(g.cells)-mean*mean;
    Q scale=vec();
    for(int j=0;j<4;j++){
        scale[j]=.19f/sqrtf(max(.0001f,power[j]));
        printf("%d mean %.3f deviation %.3f\n",j,mean[j],sqrtf(power[j]));
    }
    std::vector<unsigned char> out(N*N*N*4);
    populate();
    g.each([&](int i,int x,int y,int z){
        int k=x-1+N*(y-1+N*(z-1));
        Q v=(g.q[i]-mean)*scale;
        for(int j=0;j<3;j++)out[4*k+j]=uint8_t(clamp(128.f+v[j]*255.f,0.f,255.f));
        out[4*k+3]=uint8_t(.5f+255.f*billow(x,y,z));
    });
    FILE* f=fopen(argv[1],"wb");
    fwrite(out.data(),1,out.size(),f);fclose(f);
}
