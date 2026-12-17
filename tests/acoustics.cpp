#include "../engine/acoustics.hpp"
#include "../engine/pass_sound.hpp"
#include <cassert>
#include <vector>
#include <algorithm>
#include <cstring>
#include <iterator>
using namespace Acoustics;

// A steep positive pressure front should sharpen relative to a receding
// rarefaction. Count the seam as well as all interior samples.
static double slopeSkew(const float* p){
    double second=0.,third=0.;
    for(int i=0;i<length;i++){
        const double d=p[i]-p[(i+length-1)%length];
        second+=d*d;
        third+=d*d*d;
    }
    return third/length/std::pow(second/length,1.5);
}

static void verifyPropagation(){
    std::vector<float> stream(length),shifted(length);
    constexpr double z=24.36;
    for(float p:{-4.12f,0.f,1.38f}){
        std::fill(stream.begin(),stream.end(),p);
        propagate(stream.data(),shifted.data(),z,0.);
        for(float q:shifted)assert(std::abs(q-soft(.242*p))<1e-6);
    }
    engines();
    const auto *source=samples+2*length;
    // Rotate an actual turbulent record across all 2048-sample block
    // boundaries and the loop seam. The solution must translate with it.
    constexpr int offset=2057;
    for(int i=0;i<length;i++)stream[i]=source[(i+offset)%length];
    propagate(stream.data(),shifted.data(),z,.034);
    for(int i=0;i<length;i++)assert(std::abs(shifted[i]-samples[length+(i+offset)%length])<1e-6);
    const double near=slopeSkew(samples),developed=slopeSkew(samples+length);
    printf("Pressure slope skewness at %d Hz, near %.2f, developed %.2f\n",frequency,near,developed);
    assert(near>.5&&developed>2.*near);
}

static void verifyCrossing(){
    const V speed={453.,80.,-105.},wind={-4.,.31,11.};
    const double c=295.;
    Ray rays[2],after[2];
    assert(!passRays({-9.,87.,13.},speed,wind,c,rays));
    assert(!passRays({381.,87.,13.},speed*.5,wind,c,rays));
    for(double time:{.34,.5,1.,1.3,2.,5.,8.}){
        const V x=V{0.,87.,13.}+speed*time;
        constexpr double dt=.0000001;
        assert(passRays(x,speed,wind,c,rays));
        assert(passRays(x+speed*dt,speed,wind,c,after));
        assert(rays[1].delay>rays[0].delay&&rays[0].delay>0.);
        assert(rays[0].rate>0.&&rays[1].rate<0.);
        for(int j=0;j<2;j++){
            const auto r=rays[j];
            assert(std::abs(r.offset.len()-c*r.delay)<1e-8);
            const double rate=1.-(after[j].delay-r.delay)/dt;
            assert(std::abs(rate-r.rate)<.00001);
        }
    }
}
int main(){
    build();
    const int n=sizeof(samples)/sizeof(float);
    const std::vector<float> first(samples,samples+n);
    int i=0;
    for(int count:{length,length,length,length,waveFrames,waterFrames,waterFrames,startFrames}){
        double power=0,peak=0,bias=0;
        for(int j=0;j<count;j++){
            float x=samples[i+j];
            assert(std::isfinite(x));
            power+=x*x;bias+=x;peak=std::max(peak,std::abs(double(x)));
        }
        double rms=std::sqrt(power/count);
        assert(peak<=1.&&rms>.001&&rms<.55&&std::abs(bias/count)<.007);
        printf("offset %d, %d frames, RMS %.5f, peak %.5f\n",i,count,rms,peak);
        i+=count;
    }
    assert(i==n);
    std::fill(samples,samples+n,0.f);
    for(int i=0;i<steps;i++)
        assert(preparePart(i)==(i==steps-1?samples:nullptr));
    assert(!std::memcmp(first.data(),samples,n*sizeof(float)));
    verifyPropagation();
    verifyCrossing();
    printf("All %d pressure samples finite and repeatable\n",n);
}
