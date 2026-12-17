// Transonic flow about the assembled Apollo outer mould line.
// Finite-volume Euler equations in cylindrical coordinates, an accelerating
// vehicle frame and a slip wall. Integrate in order of actual mission time.
// The water phase is a dilute, one-way tracer in this visual model.
#include "grid.hpp"
#include "../../engine/flight.hpp"
#include <string>
#include <chrono>
using namespace Flow;
namespace {
constexpr float gasRatio=1.4f;
#ifdef COARSE
constexpr int nx=160,nr=60;
#elif defined(FINE)
constexpr int nx=512,nr=184;
#else
constexpr int nx=320,nr=112;
#endif
constexpr int pitch=nx+4,size=pitch*(nr+4);
constexpr float dx=128.f/nx,dr=48.f/nr;
constexpr float start=56.f,finish=84.f,interval=.25f;
static_assert(int((finish-start)/interval)+1==113);
static Q u[size],base[size],prim[size],fluxX[size],fluxR[size],slope[size];
static float radius[pitch],center[pitch],gradient[pitch];
// Station is measured from the thrust plane. Small protuberances,
// fins and the open tower are represented by an axisymmetric envelope.
float wall(float y){
    constexpr float sections[][2]={
        {0,5.029f},{66.82f,5.029f},{72.28f,3.302f},{85.57f,3.302f},
        {87.76f,2.99f},{94.04f,1.957f},{97.91f,1.957f},{98.2f,2.047f},
        {100.92f,.752f},{101.76f,.515f},{109.51f,.492f},{110.61f,0.f},{150.f,0.f}
    };
    for(int i=1;i<13;i++)if(y<=sections[i][0]){
        auto a=sections[i-1],b=sections[i];
        return a[1]+(b[1]-a[1])*(y-a[0])/(b[0]-a[0]);
    }
    return 0;
}
inline Q conservative(Q s){
    float d=s[0],a=d*s[1],b=d*s[2];
    return vec(d,a,b,s[3]*2.5f+.5f*(a*s[1]+b*s[2]));
}
inline Q primitive(Q c){
    float a=c[1]/c[0],b=c[2]/c[0];
    return vec(c[0],a,b,.4f*(c[3]-.5f*(a*c[1]+b*c[2])));
}
inline Q limiter(Q prev,Q a,Q next){
    Q left=(a-prev)*1.35f,right=(next-a)*1.35f,central=(next-prev)*.5f;
    Q z=vec();
    return .5f*(big(z,small(central,small(left,right)))+small(z,big(central,big(left,right))));
}
// Local Lax-Friedrichs interface flux on the actual sloping cell faces.
inline Q flux(Q a,Q b,float nx,float ny){
    float va=a[1]*nx+a[2]*ny,vb=b[1]*nx+b[2]*ny;
    float length2=nx*nx+ny*ny;
    float c=max(fabsf(va)+sqrtf(gasRatio*length2*a[3]/a[0]),
                fabsf(vb)+sqrtf(gasRatio*length2*b[3]/b[0]));
    Q shift=vec(0,nx*(a[3]+b[3]),ny*(a[3]+b[3]),va*a[3]+vb*b[3]);
    return (conservative(a)*(va+c)+conservative(b)*(vb-c)+shift)*.5f;
}
inline int id(int x,int r){return x+r*pitch;}
void update(float dt,float mach,float delta,bool correct){
    Q outer=vec(1.f,mach,0.f,1.f/gasRatio);
    for(int r=2;r<nr+2;r++){
        int row=id(2,r);
        prim[row-2]=prim[row-1]=outer;
        for(int i=row;i<row+nx;i++)prim[i]=primitive(u[i]);
        prim[row+nx]=prim[row+nx+1]=prim[row+nx-1];
        for(int i=row;i<row+nx+1;i++)slope[i]=limiter(prim[i-1],prim[i],prim[i+1]);
        slope[row-1]=vec();
        for(int i=row;i<row+nx+1;i++)fluxX[i]=flux(prim[i-1]+slope[i-1],prim[i]-slope[i],1,0);
    }
    for(int x=2;x<nx+2;x++){
        int bot=id(x,2),top=id(x,nr+2);
        float g=gradient[x];
        Q a=prim[bot];
        float v=(a[2]-g*a[1])/(1.f+g*g);
        prim[bot-pitch]=prim[bot-2*pitch]=a+vec(0,2.f*g*v,-2.f*v,0);
        prim[top]=prim[top+pitch]=outer;
        slope[bot-pitch]=vec();
    }
    for(int r=2;r<nr+3;r++){
        int row=id(2,r);
        for(int i=row;i<row+nx;i++)slope[i]=limiter(prim[i-pitch],prim[i],prim[i+pitch]);
        for(int x=2;x<nx+2;x++){
            int i=id(x,r);
            Q a=prim[i-pitch]+slope[i-pitch],b=prim[i]-slope[i];
            if(r==2)b=prim[i];
            fluxR[i]=flux(a,b,-gradient[x],1);
        }
    }
    for(int r=2;r<nr+2;r++){
        float off=(r-2)*dr;
        for(int x=2;x<nx+2;x++){
            int i=id(x,r);
            float mid=off+center[x]+dr*.5f;
            Q ax=fluxX[i+1]*(off+radius[x+1]+dr*.5f)-fluxX[i]*(off+radius[x]+dr*.5f);
            Q rad=fluxR[i+pitch]*(mid+dr*.5f)-fluxR[i]*(mid-dr*.5f);
            Q increment=(ax*(1.f/dx)+rad*(1.f/dr));
            increment[2]-=prim[i][3];
            Q c=u[i]-increment*(dt/mid);
            c[3]+=delta*(c[1]+delta*.5f*c[0]);
            c[1]+=delta*c[0];
            if(correct)c=(c+base[i])*.5f;else base[i]=u[i];
            u[i]=c;
        }
    }
}
void save(FILE* f,float met){
    float lo=1,hi=1;
    fwrite(&met,4,1,f);
    for(int r=2;r<nr+2;r++){
        for(int x=2;x<nx+2;x++){
            int i=id(x,r);
            prim[i]=primitive(u[i]);
            float v=prim[i][3]*gasRatio;
            if(!(v>.001f&&v<16.f)){
                fprintf(stderr,"nonphysical flow at %.4f x%d r%d (p %.6f)\n",met,x,r,v);exit(2);
            }
            lo=min(lo,v);hi=max(hi,v);
        }
        if(fwrite(prim+id(2,r),sizeof(Q),nx,f)!=size_t(nx))abort();
    }
    if(int(met*4)%4==0){
        printf("MET %.3f Ma %.4f pressure %.3f to %.3f\n",met,Flight::airMach(met),lo,hi);
        fflush(stdout);
    }
}
}
int main(int argc,char**argv){
    if(argc<2)return 1;
    Flight::init();
    auto begin=std::chrono::steady_clock::now();
    for(int i=2;i<=nx+2;i++)radius[i]=wall(128.f-(i-2)*dx);
    for(int i=2;i<nx+2;i++){
        center[i]=.5f*(radius[i+1]+radius[i]);
        gradient[i]=(radius[i+1]-radius[i])/dx;
    }
    auto ambient=[](double t){return float(Flight::airMach(t));};
    double t=start-1.25;
    for(auto &c:u)c=conservative(vec(1,ambient(t),0,1/gasRatio));
    FILE* f=fopen(argv[1],"wb");if(!f)return 1;
    int dim[2]={nx,nr};
    fwrite(dim,4,2,f);fwrite(center+2,4,nx,f);
    float mach=ambient(t);
    for(float target=start;target<=finish;target+=interval){
        while(t<target-1.e-9){
            float c=Flight::sounding(Flight::path(t).p.len()-Flight::R).sound();
            float limit=.719f/((mach+1.216f)/dx+1.527f/dr);
            double dt=min(double(limit/c),target-t);
            float next=ambient(t+dt);
            update(float(dt*c),mach,next-mach,false);
            update(float(dt*c),next,next-mach,true);
            t+=dt;mach=next;
        }
        save(f,target);
    }
    fclose(f);
    printf("Solved in %.2f seconds\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());
}
