// Buckling and plastic creases in a compressed sheet on a compliant
// backing. A staggered triangular lattice has six equivalent in-plane
// links. A discrete curvature term penalizes folds up to the plastic
// limit. Geometry on the vehicle carries only the longer draped folds.
// The tile stores normal moments and eight-direction horizon occlusion.
#include "../engine/math.hpp"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
namespace Sheet {
constexpr int n=512,N=n*n;
constexpr double height=.866025403784;
static V offset[N],speed[N],moment[N],force[N],plastic[N];
static double strain[N],stiffness[N];
int address(int x,int y){return (x&(n-1))+n*(y&(n-1));}
double value(int x,int y,int w){
    auto field=[&](int a,int b){return (hash32(169741u+a+b*479+w*563+23)>>8)/16777216.;};
    int i=x/w,j=y/w,u=(i+1)%(n/w),v=(j+1)%(n/w);
    double a=ease(double(x%w)/w),b=ease(double(y%w)/w);
    return lerp(lerp(field(i,j),field(u,j),a),lerp(field(i,v),field(u,v),a),b);
}
V lap(const V* points,int x,int y){
    int h=x+(y&1);
    return points[address(x-1,y)]+points[address(x+1,y)]+points[address(h,y-1)]
        +points[address(h-1,y-1)]+points[address(h,y+1)]+points[address(h-1,y+1)]
        -points[address(x,y)]*6.;
}
void prepare(){
    Rng rand{74439};
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        int i=address(x,y);
        double a=value(x,y,64),b=value(x,y,32),c=value(x,y,8),d=value(x,y,16);
        offset[i].z=rand.get(-.093,.093)+(d-.5)*1.27+(c-.5)*.756+(b-.5)*1.71;
        stiffness[i]=.013+.056*sq(d)+.018*b;
        strain[i]=.061+.209*sq(a)+.104*c+.051*d;
    }
}
void advance(double u){
    double tension=.271+.729*smooth(0.,.162,u)-.681*smooth(.552,.838,u);
    double dt=.208;
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        int i=address(x,y);
        V k=lap(offset,x,y)-plastic[i];
        if(k.len2()>.071&&u<.65){
            double irreversible=1.-.2665/k.len();
            plastic[i]+=k*(irreversible*.041);
        }
        moment[i]=k*stiffness[i];
        double z=offset[i].z;
        // An elastic substrate limits long folds. Increasing the load
        // near the end lets the bonded sheet relax against the backing.
        force[i]=offset[i]*-.000711+V{0,0,-z*(.0018+.0041*smooth(.659,1.,u)+.000366*sq(z))};
    }
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        int i=address(x,y);
        auto edge=[&](int xx,int yy,double dx,double dy){
            int j=address(xx,yy);
            V v=offset[j]-offset[i]+V{dx,dy,0.};
            double rest=1.+.5*(strain[i]+strain[j])*tension;
            V stress=v*(1.-rest/root(v.len2()+1.e-11));
            force[i]+=stress;force[j]+=stress*-1.;
        };
        edge(x+1,y,1.,0.);
        edge(x+(y&1),y+1,.5,height);
        edge(x-1+(y&1),y+1,-.5,height);
        force[i]+=lap(moment,x,y)*-1.;
    }
    double friction=.979-.078*smooth(.818,1.,u);
    for(int i=0;i<N;i++){
        speed[i]=(speed[i]+force[i]*dt)*friction;
        offset[i]+=speed[i]*dt;
    }
}
double sample(double x,double y){
    double a=x-.5*(int(y)&1),i=flr(a);
    return lerp(offset[address(i,y)].z,offset[address(i+1,y)].z,a-i);
}
void output(FILE* dest){
    int maximum=0;
    double mean=0.,curl=0.;
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        double h=sample(x,y);
        V dx{2.,0.,sample(x+1,y)-sample(x-1,y)};
        V dy{0.,2.*height,sample(x,y+1)-sample(x,y-1)};
        V normal=dx.cross(dy).unit();
        double occ=0.;
        for(int j=0;j<8;j++){
            double a=j*TAU/8.,maxSlope=0.;
            for(int r=1;r<=24;r=r*3/2+1){
                double d=sample(x+cos(a)*r,y+flr(sin(a)*r+.5))-h;
                maxSlope=mx(d/r,maxSlope);
            }
            occ+=(1./8.)/(1.+sq(maxSlope));
        }
        if(!std::isfinite(occ+normal.len2()))std::abort();
        auto byte=[](double f){return u8(255.*clamp(f)+.5);};
        u8 data[]={byte(.5+.62*normal.x),byte(.5+.62*normal.y),byte(normal.z),byte(occ)};
        std::fwrite(data,1,4,dest);
        maximum=std::max(maximum,int(mag(h)*1000));
        mean+=normal.z;curl+=occ;
    }
    std::fprintf(stderr,"Mean cosine %.5f, mean sky visibility %.6f, maximum relief %.3f cells\n",
        mean/N,curl/N,maximum*.001);
}
}
int main(int argc,char** argv){
    Sheet::prepare();
    int steps=argc>1?std::atoi(argv[1]):720;
    for(int i=1;i<=steps;i++)Sheet::advance(i/double(steps));
    Sheet::output(stdout);
}
