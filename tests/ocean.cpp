#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include "../engine/ocean.hpp"
using namespace Ocean;
int main(){
    Ocean::init();
    constexpr double t=48.137;
    for(int j=0;j<count;j++){
        auto bandInfo=band[j];double variance=0.,slope=0.;
        solve(j,t);
        if(bandInfo.depth>0.){
            for(int m=0;m<live[j];m+=37){
                const auto& v=spectrum[j][m];
                double k=std::hypot(v.kx,v.kz);
                double w2=(9.80665*k+.000072*k*k*k)*std::tanh(k*bandInfo.depth);
                assert(mag(sq(v.omega)/w2-1.)<.000002);
            }
        }
        for(int i=0;i<N*N;i++){
            auto v=field[i];
            assert(std::isfinite(v.h.i+v.h.r+v.gradient.r+v.gradient.i));
            variance+=sq(v.h.r);slope+=sq(v.gradient.r)+sq(v.gradient.i);
        }
        double rms=root(slope/cells);
        printf("Band %d, %d waves, Hs %.4f, rms slope %.6f\n",j,live[j],4.*root(variance/cells),rms);
        assert(mag(rms/bandInfo.rms-1.)<.12);
        for(int k=0;k<36;k++){
            int x=(k*97)%128,z=(k*37)%128;
            double h=0.,dx=0.,dz=0.,curvature=0.;
            for(int m=0;m<live[j];m++){
                auto v=spectrum[j][m];
                int i=v.index%N,a=v.index/N;
                if(i>N/2)i-=N;
                if(a>N/2)a-=N;
                double phase=TAU*(i*x+a*z)/N+v.phase-t*v.omega;
                h+=cos(phase)*v.amplitude;
                dx-=sin(phase)*v.kx*v.amplitude;
                dz-=sin(phase)*v.kz*v.amplitude;
                curvature+=(sq(v.kx)+sq(v.kz))*cos(phase)*v.amplitude;
            }
            auto v=field[x+N*z];
            assert(mag(h-v.h.r)<.000036*bandInfo.vertical);
            assert(mag(dx-v.gradient.r)<.000007&&mag(dz-v.gradient.i)<.000007);
            assert(mag(curvature-v.h.i)*bandInfo.peak<.00007);
        }
    }
    u8 saved[sizeof(texture)];
    std::memcpy(saved,sample(t,count),sizeof(texture));
    sample(1214.17,count);sample(-6.613,count);
    sheltered(t);
    assert(!std::memcmp(saved,sample(t,oceanBands),sizeof(texture)));
    puts("Height, slope, curvature and deterministic ocean replay passed.");
}
