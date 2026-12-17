// Atlas of the mean compressible structure of one representative plume.
// We use a dimensionless, round, two-temperature jet convecting into air.
// This is a visual model: imposed exit conditions, calorically perfect gas,
// two passive transported colors, no chemistry or engine-internal model.
// Interaction between neighbouring plumes is handled by the stream tubes.
//
// x is downstream, r is radial. Cell averages are advanced with an HLLC
// Riemann flux, limited linear reconstruction and explicit SSP RK2.
// Averaging removes the coherent starting vortex; the animated material
// in the shear layer comes from the separate convecting 3D calculation.
#include "grid.hpp"
#include "../../engine/flight.hpp"
#include <array>
#include <chrono>
using namespace Flow;
namespace {
#ifdef DRAFT
constexpr int factor=1;
#else
constexpr int factor=2;
#endif
constexpr int W=192,H=96,levels=16,nx=factor*W,nr=factor*H;
constexpr int columns=nx+4,cells=columns*(nr+4);
constexpr float dx=24.f/nx,ratio=1.255f,cv=1.f/(ratio-1.f);
constexpr float p0=.0874f;
using Pair=float __attribute__((vector_size(8)));
struct State{Q q;Pair dye;};
using Frame=std::array<Q,W*H>;
using Buffer=std::vector<State>;
using Byte=uint8_t;
struct Image{Byte px[H*W*4];};
inline State con(State s){
    Q a=s.q;
    Q v=vec(a[0],a[0]*a[1],a[0]*a[2],cv*a[3]+.5f*a[0]*(sq(a[1])+sq(a[2])));
    return {v,s.dye*a[0]};
}
inline State prim(State s){
    Q a=s.q;float d=max(1.e-8f,a[0]),v=1.f/d;
    Q r=vec(d,a[1]*v,a[2]*v,max(1.e-9f,(a[3]-.5f*v*(sq(a[1])+sq(a[2])))*(ratio-1.f)));
    return {r,s.dye*v};
}
inline Q profile(Q l,Q c,Q r){
    Q a=(c-l)*1.31f,b=(r-c)*1.31f,m=(r-l)*.5f,z=vec();
    return .5f*(big(z,small(a,small(b,m)))+small(z,big(a,big(b,m))));
}
inline State limit(State a,State b,State c){
    Q v=profile(a.q,b.q,c.q);
    return {v,Pair{0,0}};
}
inline State plus(State s,State v){return {s.q+v.q,s.dye+v.dye};}
inline State minus(State s,State v){return {s.q-v.q,s.dye-v.dye};}
template<int k> inline State flux(State l,State r){
    float ul=l.q[k],ur=r.q[k];
    float cl=sqrtf(ratio*l.q[3]/l.q[0]),cr=sqrtf(ratio*r.q[3]/r.q[0]);
    float a=min(ul-cl,ur-cr),b=max(ul+cl,ur+cr);
    Q L=con(l).q,R=con(r).q;
    Q fl=ul*L,fr=ur*R;
    fl[k]+=l.q[3];fr[k]+=r.q[3];fl[3]+=ul*l.q[3];fr[3]+=ur*r.q[3];
    if(a>=0)return {fl,l.dye*fl[0]};
    if(b<=0)return {fr,r.dye*fr[0]};
    float m=l.q[0]*(a-ul),n=r.q[0]*(b-ur);
    float u=(r.q[3]-l.q[3]+m*ul-n*ur)/(m-n);
    bool left=u>0;
    Q v=left?l.q:r.q,I=left?L:R;
    float speed=left?a:b,mass=left?m:n;
    float rho=mass/(speed-u);
    Q middle=vec(1,v[1],v[2],I[3]/v[0]+(u-v[k])*(u+v[3]/mass));
    middle[k]=u;
    Q hllc=(left?fl:fr)+speed*(rho*middle-I);
    // A little two-wave diffusion near strong discontinuities damps
    // odd-even decoupling at a shock parallel to the mesh.
    Q hll=(fl*b-fr*a+(R-L)*(a*b))/(b-a);
    float f=.096f+.493f*fabsf(l.q[3]-r.q[3])/(l.q[3]+r.q[3]);
    Q out=mix(hllc,hll,f);
    return {out,(out[0]>0?l.dye:r.dye)*out[0]};
}
float speed(State a){
    return fabsf(a.q[1])+fabsf(a.q[2])+2.f*sqrtf(ratio*a.q[3]/a.q[0]);
}
struct Jet {
    Buffer u,base,q,fx,fr,slope;
    State air;
    State inlet[nr+4];
    Frame mean{};
    int samples=0;
    Jet(int level):u(cells),base(cells),q(cells),fx(cells),fr(cells),slope(cells){
        float p=expf(-10.f*sq(level/float(levels-1)));
        double lo=0.,hi=Flight::icOff;
        for(int it=0;it<25;it++){
            double t=(lo+hi)*.5;
            double h=Flight::path(t).p.len()-Flight::R;
            if(Flight::pressure(h)>p)lo=t;else hi=t;
        }
        float coflow=Flight::velocity(hi).len()/2515.;
        float temperature=Flight::sounding(Flight::path(hi).p.len()-Flight::R).temperature/2080.;
        air={vec(p/.673f/temperature,coflow,0,p0*p/.673f),Pair{0,0}};
        for(auto& cell:u)cell=con(air);
        for(int r=2;r<nr+2;r++){
            float a=(r-1.5f)*dx;
            float jet=window(1.039f,.965f,a);
            float shroud=window(.79f,.964f,a);
            State hot{vec(1.f+.824f*shroud,1.f-.43f*shroud,.036f*a,p0),Pair{jet,jet*shroud}};
            inlet[r]={mix(air.q,hot.q,jet),hot.dye};
        }
    }
    float advance(float dt,bool final){
        float c=1.72f;
        for(int i=2;i<nr+2;i++){
            int start=columns*i+2;
            q[start-2]=q[start-1]=inlet[i];
            for(int k=start;k<start+nx;k++){
                q[k]=prim(u[k]);
                c=max(c,speed(q[k]));
            }
            q[start+nx]=q[start+nx+1]=q[start+nx-1];
            for(int k=start;k<=start+nx;k++)slope[k]=limit(q[k-1],q[k],q[k+1]);
            for(int k=start;k<=start+nx;k++)fx[k]=flux<1>(plus(q[k-1],slope[k-1]),minus(q[k],slope[k]));
        }
        for(int j=2;j<nx+2;j++){
            int a=j+columns*2,b=j+columns*(nr+2);
            State flip=q[a];flip.q[2]*=-1.f;
            q[a-columns]=q[a-2*columns]=flip;
            q[b]=q[b+columns]=q[b-columns].q[2]>.0f?q[b-columns]:air;
        }
        for(int i=2;i<=nr+2;i++){
            int start=columns*i+2;
            for(int k=start;k<start+nx;k++)slope[k]=limit(q[k-columns],q[k],q[k+columns]);
            for(int k=start;k<start+nx;k++){
                // Store the radial face flux immediately. The values in
                // the previous radial row must be radial slopes, too.
                if(i==2)slope[k-columns]={};
                fr[k]=flux<2>(plus(q[k-columns],slope[k-columns]),minus(q[k],slope[k]));
            }
        }
        for(int i=2;i<nr+2;i++){
            int start=columns*i+2;
            float inv=1.f/(i-1.5f),a=1.f+.5f*inv,b=1.f-.5f*inv;
            for(int k=start;k<start+nx;k++){
                Q delta=fx[k+1].q-fx[k].q+fr[k+columns].q*a-fr[k].q*b;
                delta[2]-=q[k].q[3]*inv;
                Pair dye=fx[k+1].dye-fx[k].dye+fr[k+columns].dye*a-fr[k].dye*b;
                State next={u[k].q-delta*(dt/dx),u[k].dye-dye*(dt/dx)};
                if(final){
                    next.q=(next.q+base[k].q)*.5f;
                    next.dye=(next.dye+base[k].dye)*.5f;
                }else base[k]=u[k];
                u[k]=next;
            }
        }
        return c;
    }
    void accumulate(){
        for(int r=0;r<nr;r++)for(int x=0;x<nx;x++){
            auto a=prim(u[x+2+(r+2)*columns]);
            if(!(a.q[0]>1.e-8&&a.q[3]>1.e-9&&a.q[3]<12.f&&a.dye[0]>=-.09f&&a.dye[0]<1.1f)){
                fprintf(stderr,"Invalid state x=%d r=%d density %.5g p %.5g mix %.4g\n",x,r,a.q[0],a.q[3],a.dye[0]);
                std::abort();
            }
            float d=a.q[0],gas=clamp(a.dye[0],0.f,1.f),film=clamp(a.dye[1],0.f,gas);
            float T=a.q[3]/(p0*d);
            mean[x/factor+W*(r/factor)]+=vec(d*gas,d*gas*T,d*film,a.q[3]/p0);
        }
        ++samples;
    }
    void run(int level,Image& out){
        // In dense air the head of a new column advances much more
        // slowly than the core. Let it leave before the averaging window.
        float t=0,maxSpeed=2.f;
        float next=43.f+34.f*sqrtf(air.q[0]);
        float finish=next+23.f;
        int steps=0;
        while(t<finish){
            float dt=.588f*dx/max(1.92f,maxSpeed);
            if(!(dt>1.e-5f))std::abort();
            maxSpeed=advance(dt,false);
            maxSpeed=max(maxSpeed,advance(dt,true));
            t+=dt;
            if(t>=next){accumulate();next+=.321f;}
            steps++;
        }
        auto unit=[](float v){return Byte(clamp(255.f*v+.5f,0.f,255.f));};
        for(int i=0;i<W*H;i++){
            Q a=mean[i]*(1.f/(factor*factor*samples));
            float gas=a[0],temp=a[1]/max(1.e-7f,gas),film=a[2]/max(1.e-7f,gas);
            auto *p=out.px+4*i;
            p[0]=unit(sqrtf(.49f*gas));
            p[1]=unit(gas>.000024f?temp*.679f:0.f);
            p[2]=unit(gas>.000024f?film:0.f);
            p[3]=unit(sqrtf(a[3]*.431f));
        }
        printf("Level %2d   %4d steps   %d samples   on-axis partial density at 2R/10R/18R %.4f %.4f %.4f\n",
              level,steps,samples,sq(out.px[16*4]/255.f)/.49f,sq(out.px[80*4]/255.f)/.49f,sq(out.px[144*4]/255.f)/.49f);
        fflush(stdout);
    }
};
}
int main(int argc,char **argv){
    if(argc<2)return 1;
    Flight::init();
    const auto start=std::chrono::steady_clock::now();
    std::vector<Image> images(levels);
    int limit=argc>2?min(levels,atoi(argv[2])):levels;
    parallel(limit,[&](int i){
        int level=limit<levels?i*(levels-1)/max(1,limit-1):i;
        Jet jet(level);
        jet.run(level,images[level]);
    });
    FILE *f=fopen(argv[1],"wb");if(!f)return 1;
    if(fwrite(images.data(),sizeof(Image),levels,f)!=levels)return 1;
    fclose(f);
    printf("Computed in %.2f s\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
}
