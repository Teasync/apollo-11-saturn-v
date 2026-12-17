// Local mixing layer for the renderer. Follow an initially round stream
// in its convecting frame. Coordinates are scaled by its initial radius
// and the velocity difference. The 3D incompressible calculation supplies
// the turbulent scalar distribution, not the compressible mean expansion.
// Gas::solve supplies the latter and the travel time for the online solve.
#include "grid.hpp"
using namespace Flow;
namespace {
constexpr int W=128,L=208,D=80,Z=180;
constexpr float h=.04166667f;
static Grid<W,W,L,true> field(h);
constexpr int tiles=3;
constexpr float tau=6.28318530718f;
std::vector<uint8_t> archive(D*tiles*D*tiles*Z*2);
static float a(int x){return (x-(W+1)*.5f)*h;}
static void start(){
    auto& g=field;
    g.each([&](int i,int x,int y,int z){
        float u=a(x),v=a(y),angle=atan2f(v,u);
        float t=(z-.5f)*tau/L;
        float radius=sqrtf(u*u+v*v);
        // Seed unstable azimuthal modes and a correlated initial shear.
        float ripple=0,roll=0,bend=0;
        for(int j=0;j<11;j++){
            float k=j*2.f+1.f;
            float r=k*angle+((j*5+1)%14-6)*t+rand01(j)*tau;
            ripple+=sinf(r);
            roll+=cosf(r);
            bend+=sinf(k*angle-(j%6+4)*t+rand01(j+251)*tau);
        }
        float r=radius+ripple*.0047f;
        float layer=window(1.169f,.839f,r);
        float core=window(.96f,.733f,r);
        float lip=expf(-sq((radius-.954f)/.146f));
        float ur=lip*(.0151f*roll+.051f*(rand01(i*19)-.5f));
        float ut=lip*(.0117f*bend+.067f*(rand01(i*37)-.5f));
        float speed=.8f*layer+.2f*core+lip*(.024f*ripple+.081f*(rand01(i)-.5f));
        float inv=1.f/max(radius,h);
        g.q[i]=vec((u*ur-v*ut)*inv,(v*ur+u*ut)*inv,speed-.47f,layer);
        g.tracer[i]=vec(max(0.f,layer-core));
    });
    g.project(32);
}
void save(int step,float age){
    auto& g=field;
    double second=0,mass=0,entrained=0;
    for(int z=1;z<=L;z+=3)for(int y=1;y<=W;y+=2)for(int x=1;x<=W;x+=2){
        Q q=g.q[g.at(x,y,z)];
        second+=q[3]*(sq(a(x))+sq(a(y)));mass+=q[3];entrained+=q[3]*(1-q[3]);
    }
    float radius=sqrtf(2.f*second/mass);
    printf("age %.2f  RMS radius %.3f   scalar mixing %.3f\n",age,radius,entrained/mass);
    fflush(stdout);
    // A short shutter integrates along the stream direction, preserving
    // the smaller radial structures. Panels share a repeating axial axis.
    parallel(Z,[&](int z){
        for(int y=0;y<D;y++)for(int x=0;x<D;x++){
            float u=(x+.5f-D*.5f)/D*4.57f*radius/h+(W+1)*.5f;
            float v=(y+.5f-D*.5f)/D*4.57f*radius/h+(W+1)*.5f;
            if(u<1||v<1||u>W||v>W)continue;
            float e=0.f,s=0.f;
            for(int j=-4;j<=4;j++){
                auto sample=g.locate(u,v,(z+.5f)*L/Z+.5f+j*1.46f);
                float b=(5.f-abs(j))/25.f;
                e+=sample.read(g.q.data())[3]*b;
                s+=sample.read(g.tracer.data())[0]*b;
            }
            int i=x+D*(step%tiles)+D*tiles*(y+D*(step/tiles)+D*tiles*z);
            archive[i*2]=uint8_t(255.f*clamp(e,0.f,1.f)+.5f);
            archive[i*2+1]=uint8_t(255.f*clamp(s,0.f,1.f)+.5f);
        }
    });
}
}
int main(int argc,char **argv){
    if(argc<2)return 1;
    start();
    float delta=.0625f;
    int n=0;
    for(int i=0;i<9;i++){
        for(;n<20*i;n++){
            field.advect<true>(delta);  // Fixed, periodic stencil.
            field.confine(delta,1.166f);
            field.project(13);
        }
        save(i,delta*n);
    }
    FILE *fp=fopen(argv[1],"wb");
    if(!fp)return 1;
    if(fwrite(archive.data(),1,archive.size(),fp)!=archive.size())return 1;
    fclose(fp);
}
