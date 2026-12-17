// Spectral-band radiance transport on a spherical Earth. The direct beam
// is kept separate so that forward scattering, the planetary shadow and
// the sun's angular size are resolved per camera ray. Spherical symmetry
// leaves six independent diffuse moments up to and including l=2.
//
// Coordinates are km and unitless zenith cosines. x lies in the solar
// meridian, z is up. Radiances are per unit incident solar irradiance.
#include "flow/grid.hpp"
#include <chrono>
namespace Air {
using namespace Flow;
constexpr double earth=6371.,ceiling=100.,pi=3.141592653589793;
constexpr float g=.762f;
constexpr int dim=128;
#ifdef PROOF
constexpr int w=64,h=58,polar=10,azimuth=9,steps=22,orders=4;
#else
constexpr int w=128,h=128,polar=18,azimuth=21,steps=44,orders=7;
#endif
const Q molecular=vec(.005802f,.013558f,.03310f);
const Q aerosol=vec(.01424f,.01466f,.01510f);
const Q ozone=vec(.000433f,.000718f,.000283f);
const Q albedo=vec(.105f,.113f,.102f);
struct Coeff {
    Q ray,mie,ext;
    Coeff(float z){
        ray=molecular*expf(-z/8.f);
        float marine=.69f*expf(-z/.689f)+.31f*expf(-z/1.89f);
        mie=aerosol*marine;
        ext=ray+1.087f*mie+ozone*max(0.f,1.f-fabsf(z-25.f)/15.f);
    }
};
Q attenuate(Q depth){return vec(expf(-depth[0]),expf(-depth[1]),expf(-depth[2]),1.f);}
struct Segment {
    double range,closest,b,c;
    bool ground;
    Segment(double z,double mu){
        b=(earth+z)*mu;c=z*(2.*earth+z);
        double d=b*b-c;ground=b<0.&&d>=0.;
        range=ground?-b-sqrt(d):-b+sqrt(d+ceiling*(2.*earth+ceiling));
        closest=clamp(-b,0.,range);
    }
    float height(double t)const{
        double a=t*(t+2.*b)+c;
        return float(max(0.,a/(sqrt(earth*earth+a)+earth)));
    }
    // Samples cluster around the lowest point, split even on a ray
    // whose tangent lies in the middle of the atmospheric interval.
    double at(double u)const{
        if(closest==0.)return range*u*u;
        if(closest==range)return range*u*(2.-u);
        double f=sqrt(closest)/(sqrt(closest)+sqrt(range-closest));
        double k=(u-f)/(u<f?f:1.-f);
        return closest+(u<f?-closest:range-closest)*k*k;
    }
};
float horizon(float z){return -sqrtf(z*(2.f*earth+z))/(earth+z);}
struct Moment{Q j,x,z,xx,zz,xz;};
static Q beam[dim*dim];
static Moment last[w*h],next[w*h],total[w*h];
static Q soil[w],newSoil[w];
float sunAt(float u){
    float s=u-.414f;
    return s<0.f?-sq(s/.414f)*.481f:sq(s/.586f);
}
float sunUV(float mu){
    return .414f+(mu<0.f?-.414f*sqrtf(-mu/.481f):.586f*sqrtf(mu));
}
template<int nx,int ny> struct Lookup {
    int k;
    float u,v;
    Lookup(float x,float y){
        float a=clamp(x*(nx-1),0.f,nx-1.000025f),b=clamp(y*(ny-1),0.f,ny-1.000025f);
        k=int(a)+nx*int(b);u=a-int(a);v=b-int(b);
    }
    template<class T> Q get(const T* src,Q T::*member)const{
        auto p=src+k;
        return mix(mix(p[0].*member,p[1].*member,u),mix(p[nx].*member,p[nx+1].*member,u),v);
    }
    Q get(Q* src)const{
        const Q* p=src+k;
        return mix(mix(p[0],p[1],u),mix(p[nx],p[nx+1],u),v);
    }
};
Q direct(float z,float mu){
    float cutoff=horizon(z);
    float d=mu-cutoff;
    if(d<-.004575f)return vec();
    float s=sqrtf(max(0.f,d)/(1.f-cutoff));
    return Lookup<dim,dim>(s,sqrtf(z*.01f)).get(beam)*window(-.004575f,.004575f,d);
}
void transmittance(){
    parallel(dim,[](int row){
        float z=ceiling*sq(row/float(dim-1)),cut=horizon(z);
        for(int x=0;x<dim;x++){
            Segment ray(z,max(double(cut)+.0000001,double(cut+(1.f-cut)*sq(x/float(dim-1)))));
            Q depth=vec();
            if(ray.ground)std::abort();
            double a=0.;
            for(int k=0;k<384;k++){
                double b=ray.at((k+1)/384.);
                depth+=Coeff(ray.height((a+b)*.5)).ext*float(b-a);a=b;
            }
            beam[row*dim+x]=attenuate(depth);
        }
    });
}
inline float phase(float nu,float k){
    float v=1.f+k*k-2.f*k*nu;
    return (1.f-k*k)/float(4.*pi)/(v*sqrtf(v));
}
inline Q secondary(float z,float mu,float x,float vz,const Coeff& coeff){
    Lookup<w,h> sample(sunUV(mu),sqrtf(z*.01f));
    Q j=sample.get(last,&Moment::j);
    Q f=sample.get(last,&Moment::x)*x+sample.get(last,&Moment::z)*vz;
    float yy=1.f-x*x-vz*vz;
    Q d=sample.get(last,&Moment::xx)*(x*x-yy)
        +sample.get(last,&Moment::zz)*(vz*vz-yy)+sample.get(last,&Moment::xz)*(2.f*x*vz);
    // The l=2 coefficient is 0.1 for Rayleigh scattering and g^2 for HG.
    Q scatter=coeff.ray*(j+.75f*d)+coeff.mie*(j+(3.f*g)*f+(7.5f*g*g)*d);
    return big(vec(),scatter);
}
template<bool first>
Q incident(float z,float sun,float nu,float mu){
    Segment ray(z,mu);
    Q lum=vec(),trans=vec(1,1,1);
    double begin=0;
    float pr=.059683104f*(1.f+nu*nu),pm=phase(nu,g);
    for(int k=0;k<steps;k++){
        double end=ray.at((k+1.)/steps),distance=(begin+end)*.5;
        float ds=end-begin;begin=end;
        float altitude=ray.height(distance);
        float s=((earth+z)*sun+distance*nu)/(earth+altitude);
        Coeff c(altitude);
        Q source;
        if constexpr(first)source=(pr*c.ray+pm*c.mie)*direct(altitude,s);
        else{
            float vz=(ray.b+distance)/(earth+altitude);
            float x=clamp((nu-vz*s)/sqrtf(max(.000001f,1.f-s*s)),-1.f,1.f);
            source=secondary(altitude,s,x,vz,c);
        }
        // Solve the constant-coefficient transport in this segment.
        Q low=attenuate(c.ext*ds);
        lum+=trans*source*(1.f-low)/(c.ext+1.e-15f);
        trans*=low;
    }
    if(ray.ground){
        float s=((earth+z)*sun+ray.range*nu)/earth;
        if constexpr(first)lum+=trans*direct(0.f,s)*albedo*(max(0.f,s)/float(pi));
        else{
            float u=clamp(sunUV(s)*(w-1),0.f,w-1.000025f);
            lum+=trans*mix(soil[int(u)],soil[int(u)+1],u-int(u));
        }
    }
    return lum;
}
template<bool first>
void integrate(){
    // Split the sphere at the horizon. A quadratic spacing on either
    // side resolves both grazing ground radiance and limb brightening.
    parallel(h,[](int y){
        float z=ceiling*sq(y/float(h-1)),cut=horizon(z);
        for(int x=0;x<w;x++){
            int i=y*w+x;
            float sun=sunAt(x/float(w-1)),cosAz=sqrtf(max(.0f,1.f-sun*sun));
            Moment m={};
            Q irradiance=vec();
            for(int a=-polar;a<polar;a++){
                float u=(a+.5f)/polar;
                float side=a<0?-1.f-cut:1.f-cut;
                float vz=cut+side*u*u;
                float xx=max(.0f,1.f-vz*vz);
                float weight=side*u/(polar*azimuth);
                for(int b=0;b<azimuth;b++){
                    float vx=cosf((b+.5f)*(float(pi)/azimuth))*sqrtf(xx);
                    float nu=vz*sun+vx*cosAz;
                    Q v=incident<first>(z,sun,nu,vz)*weight;
                    m.j+=v;m.x+=v*vx;m.z+=v*vz;
                    m.xx+=v*(vx*vx-1.f/3.f);m.zz+=v*(vz*vz-1.f/3.f);m.xz+=v*(vx*vz);
                    if(y==0&&vz>0.f)irradiance+=v*(vz*4.f);
                }
            }
            if(y==0)newSoil[x]=irradiance*albedo;
            next[i]=m;
            auto& sum=total[i];
            sum.j+=m.j;sum.x+=m.x;sum.z+=m.z;sum.xx+=m.xx;sum.zz+=m.zz;sum.xz+=m.xz;
        }
    });
    std::copy(next,next+w*h,last);std::copy(newSoil,newSoil+w,soil);
}
static uint8_t result[7][dim*dim][4];
void write(FILE* out){
    Q Moment::*member[6]={&Moment::j,&Moment::x,&Moment::z,&Moment::xx,&Moment::zz,&Moment::xz};
    float peak[6]={};
    for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
        int k=x+dim*y;
        Lookup<w,h> point(x/float(dim-1),y/float(dim-1));
        for(int c=0;c<3;c++){
            result[0][k][c]=uint8_t(sqrtf(beam[k][c])*255+.5f);
            for(int j=0;j<6;j++){
                float v=point.get(total,member[j])[c];
                if(!std::isfinite(v))abort();
                peak[j]=max(peak[j],fabsf(v));
                float encoded=j?128.+127.f*copysignf(sqrtf(fabsf(v)*32.f),v):255.f*sqrtf(v*16.f);
                result[j+1][k][c]=uint8_t(clamp(encoded+.5f,.0f,255.f));
            }
        }
    }
    printf("Peak diffuse moments ");
    for(float a:peak)printf("%.6f ",a);
    printf("\n");
    if(fwrite(result,1,sizeof(result),out)!=sizeof(result))abort();
}
}
int main(int argc,char**argv){
    using namespace Air;
    if(argc!=2)return 1;
    auto start=std::chrono::steady_clock::now();
    transmittance();
    for(int i=0;i<orders;i++){
        if(i)integrate<false>();else integrate<true>();
        Q m=last[w-1].j;
        printf("order %d zenith %.7f %.7f %.7f s=%.2f\n",i+1,m[0],m[1],m[2],
            std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        fflush(stdout);
    }
    if(total[w-1].j[0]<=0||total[w-1].j[2]<=total[w-1].j[0]||total[0].j[2]>.00001f)return 2;
    FILE* f=fopen(argv[1],"wb");if(!f)return 3;write(f);return fclose(f);
}
