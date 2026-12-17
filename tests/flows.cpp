// Native tests for the pressure-dependent jet calculation and the decoded
// fluid sequences. Pipe each decompressed archive to the matching mode.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../engine/condensate.hpp"
#include "../engine/wake.hpp"
#include "../engine/ignition.hpp"
#include "../engine/aerosol.hpp"
#include "../tools/flow/steam.hpp"
using namespace Flight;
static void droplets(){
    Steam::Environment air;
    air.set(101325.f,298.15f,.8f);
    assert(air.background>.015&&air.background<.017);
    assert(air.equilibrium(air.h0,air.background)==0.f);
    double previous=1.;
    for(int deg=0;deg<=88;deg++){
        float w=air.sat(deg),liquid=.022f;
        float H=Steam::enthalpy(deg,w,liquid);
        assert(std::abs(air.equilibrium(H,w+liquid)-liquid)<.002f);
        float L=air.equilibrium(float(air.h0+deg*8),.201f);
        assert(L>=0.f&&L<=previous+.0001);
        previous=L;
    }
    float l=0;
    for(int i=0;i<100;i++)l=air.evolve(.084f,.92f,l,.012f);
    assert(l>.095f);
    for(int i=0;i<100;i++)l=air.evolve(1.4f,.92f,l,.012f);
    assert(l<.00001f);
    printf("Moist enthalpy, condensation and evaporation passed\n");
}
// Recover the three integrated masses in each normalized plane. Each
// outboard contributes one unit at full power. This catches a change in
// the expanding coordinate frame, clipping or an unretarded shutdown.
static void ensembles(){
    using namespace Aerosol;
    std::vector<u8> previous;
    double maxError=0.;
    for(double t:{109.,128.,135.63,145.25,162.04,162.4,145.25}){
        double p=pressure(path(t).p.len()-R-deck);
        Gas::solve(t,p,FIRST);
        auto data=Aerosol::solve(t,p);
        assert(data);
        for(int z=0;z<stations;z++){
            double u=z/double(stations-1)*(Gas::count-1);
            F4 q=interpolate(0,u),a=interpolate(4,u);
            double cell=2.*1.095*(a.y+1.92*a.x)/width;
            double expected=0.;
            for(int i=0;i<5;i++)expected+=sq(f1Power(t-q.w,i));
            double sum[3]={};
            for(int k=0;k<width*width;k++)for(int c=0;c<3;c++){
                double x=field[z*width*width+k][c]/63.75;
                sum[c]+=x*x;
            }
            for(int c=0;c<3;c++){
                double mass=sum[c]*(1<<c)*sq(cell/q.x)/PI;
                double error=std::abs(mass-expected)/std::max(1.,expected);
                maxError=std::max(maxError,error);
            }
        }
        if(t==145.25){
            if(previous.empty())previous.assign(data,data+sizeof(field));
            else assert(!std::memcmp(previous.data(),data,sizeof(field)));
        }
    }
    printf("Lagrangian tracers, maximum integrated error %.5f, exact replay passed\n",maxError);
    assert(maxError<.034);
}
static void sections(){
    double previousWidth=0;
    for(auto t:f1Start)assert(throttle(t).f1==0.);
    assert(throttle(-5.4).f1==0.);
    assert(throttle(-1.6).f1>.88);
    assert(f1Power(-2.73,0)>0&&f1Power(-2.73,2)>0);
    assert(f1Power(-2.73,4)>f1Power(-2.73,1));
    assert(f1Power(-2.26,1)>f1Power(-2.26,3));
    for(double t:{-3.18,-2.43,-1.6,0.,24.,66.3,83.,120.,154.,162.28,164.37,231.,486.,555.,680.,699.98,9857.4,10203.63}){
        int stage=t<163?FIRST:t<550?SECOND:THIRD;
        double p=pressure(path(t).p.len()-R-deck);
        Gas::solve(t,p,stage);
        int hot=0;
        for(int i=0;i<Gas::count;i++){
            const auto a=Gas::tube[0][i],b=Gas::tube[1][i],c=Gas::tube[2][i],d=Gas::tube[3][i];
            assert(a.x>0.f&&a.y>=.0f&&a.z>=0.f&&a.z<=1.f);
            assert(i==0||a.w>Gas::tube[0][i-1].w);
            assert(b.x>180.f&&b.x<3300.f&&b.y>=0&&b.z>=0&&b.z<=1);
            assert(c.w>=0&&c.w<=1);
            if(c.w+d.x+d.y+d.z+d.w>0)hot++;
            if(stage==THIRD)assert(d.x==0&&d.y==0&&d.z==0&&d.w==0);
            if(stage==SECOND&&t>465.)assert(c.w==0);
            if(stage==FIRST&&t>137.)assert(c.w==0);
            for(auto& row:Gas::tube){
                auto v=row[i];
                assert(std::isfinite(v.x+v.y+v.z+v.w));
            }
        }
        assert(hot>0);
        if(t==-3.18){assert(Gas::tube[2][0].w>0&&Gas::tube[3][0].x==0);}
        if(t>=24.&&t<=154.){
            // Measure expansion just outside the lips. Farther downstream
            // shear entrains more mass and spreads faster in denser air.
            double width=Gas::tube[0][40].x;
            assert(width>previousWidth);
            previousWidth=width;
        }
        if(t==162.28)assert(Gas::tube[3][180].x>Gas::tube[3][0].x);
        if(t==699.98)assert(Gas::tube[2][160].w>Gas::tube[2][0].w);
    }
    auto solve=[](double t){Gas::solve(t,pressure(path(t).p.len()-R-deck),FIRST);};
    F4 recorded[Gas::rows][Gas::count];
    solve(84.713);std::memcpy(recorded,Gas::tube,sizeof(recorded));
    solve(159.63);solve(3.1);solve(84.713);
    assert(std::memcmp(recorded,Gas::tube,sizeof(recorded))==0);
    puts("Jet fields finite, pressure response, chamber count, delays and replay passed");
}
static void trail(){
    Wake::init();
    int checks=0;
    double maxIce=0.;
    for(int j=0;j<=2000;j++){
        double t=j*.1;
        int count=Wake::sample(t,stack(t).p);
        assert(count<Wake::capacity);
        if(t>10.&&t<171.)assert(count>=2);
        if(t>198.)assert(count==0);
        for(int i=0;i<count;i++){
            ++checks;
            auto node=Wake::node[i];
            assert(node.born>=8.&&node.born<=111.01&&node.age>0.);
            assert(std::abs(node.normal.len()-1.)<.00001);
            if(i>0){
                auto &a=Wake::node[i-1];
                assert(node.born<a.born);
                assert(node.normal.dot(node.p-a.p)>0.);
            }
            for(auto &row:Wake::curve){
                auto v=row[i];assert(std::isfinite(v.x+v.y+v.z+v.w));
            }
            assert(Wake::curve[1][i].w>=0);
            if(t<61.)assert(Wake::curve[2][i].y==0.);
            if(t>82.&&t<94.)maxIce=mx(maxIce,Wake::curve[2][i].y);
        }
    }
    assert(maxIce>.37&&maxIce<1.);
    F4 saved[3][Wake::capacity];
    int length=Wake::sample(84.0913,pad);
    std::memcpy(saved,Wake::curve,sizeof(saved));
    Wake::sample(143.3,pad);Wake::sample(23.17,stack(23.).p);
    assert(length==Wake::sample(84.0913,pad));
    for(int row=0;row<3;row++)assert(std::memcmp(saved[row],Wake::curve[row],sizeof(F4)*length)==0);
    printf("Wake %d cross sections, tangent planes, saturation and reverse seeking passed\n",checks);
}
static void volume(bool vent){
    int count=0,live=0,largest=0;double vmax=0;
    double previous=-61.,peak=0,lastMass=0,peakTime=-100;
    float stamp;
    while(std::fread(&stamp,sizeof(float),1,stdin)==1){
        unsigned n;
        assert(std::fread(&n,4,1,stdin)==1);
        assert(n<=unsigned(vent?VentVolume::capacity:PadVolume::capacity));
        assert(std::fread(Deflector::packed,1,n,stdin)==n);
        largest=std::max(largest,int(n));
        assert(stamp>previous);
        if(vent){
            assert(std::abs(stamp-VentVolume::start-count/double(VentVolume::fps))<1.e-6);
            auto *cells=VentVolume::unpack(n);
            int sum=0;
            for(int i=0;i<VentVolume::cells;i++)sum+=cells[i];
            if(sum)live++;
            if(stamp<=0.)assert(sum>6000);
            lastMass=sum;
        }else{
            assert(count?stamp-previous<=.5001:stamp==-6.5f);
            auto *cells=Deflector::unpack(n,stamp);
            int sum=0;int extent=0;
            // Verify that the decoded velocity at the nozzle end of the
            // trench includes the fast gas, even after both quantizers.
            if(stamp>=-2.5&&stamp<2.){
                for(int j=0;j<Deflector::N/8;j++){
                    double axial=std::abs(Deflector::flow[4*j+2]/255.-.5)*32.;
                    vmax=std::max(vmax,axial*axial);
                }
            }
            for(int i=0;i<Deflector::N;i++)if(cells[4*i]){
                sum+=cells[4*i];
                extent=std::max(extent,std::abs(i/(Deflector::W*Deflector::H)-Deflector::D/2));
            }
            double dx=PadVolume::pitch*PadVolume::size(stamp);
            lastMass=sum*dx*dx*dx*(2./255.);
            if(lastMass>peak){peak=lastMass;peakTime=stamp;}
            if(stamp==0.f)assert(extent*dx>215.);
            if(stamp>-3.1f)assert(sum>0);
            if(sum)live++;
        }
        ++count;
        previous=stamp;
    }
    assert(std::feof(stdin)&&!std::ferror(stdin));
    if(vent){
        assert(count==(VentVolume::end-VentVolume::start)*VentVolume::fps+1);
        assert(lastMass==0);
    }else{
        assert(vmax>170.&&vmax<=256.);
        printf("Peak stored speed in the channel %.1f m/s\n",vmax);
        assert(count>180&&previous==19.);
        assert(peakTime>4.&&peakTime<18.&&lastMass<peak*.95);
        printf("Packed aerosol peaks at %.2fs, end fraction %.3f\n",peakTime,lastMass/peak);
    }
    printf("%s passed, %d frames, %d nonempty, largest compressed slice %d bytes\n",
           vent?"Cold vapor":"Pad",count,live,largest);
}
static void lightoff(){
    float met=0,peak=0,bright=-4;
    int frame=0,lit=0;unsigned largest=0;
    while(std::fread(&met,4,1,stdin)==1){
        assert(met==-4.f+frame/32.f);
        unsigned size;
        assert(std::fread(&size,4,1,stdin)==1&&size<Deflector::capacity);
        assert(std::fread(Deflector::packed,1,size,stdin)==size);
        largest=std::max(largest,size);
        Ignition::unpack(size);
        float sum=0;
        for(auto v:Ignition::sources){
            assert(std::isfinite(v.x+v.y+v.z+v.w));
            assert(std::abs(v.x)<=14.f&&std::abs(v.z)<=14.f&&v.y>=-3.0625f&&v.y<=14.4375f&&v.w>=0);
            sum+=v.w;
        }
        if(sum>peak){peak=sum;bright=met;}
        if(sum>5.f)lit++;
        if(met==-4.f||met==-1.5f)assert(sum<1.);
        frame++;
    }
    assert(std::feof(stdin)&&!std::ferror(stdin)&&frame==81);
    assert(peak>200.f&&bright>-3.11f&&bright<-2.3f);
    assert(lit>17&&lit<64);
    printf("Lightoff %d keys, %d luminous, maximum slice %u bytes, peak %.2f s\n",frame,lit,largest,bright);
}
int main(int argc,char** argv){
    Flight::init();
    if(argc==1){droplets();sections();ensembles();trail();}
    else if(!std::strcmp(argv[1],"start"))lightoff();
    else volume(!std::strcmp(argv[1],"vents"));
}
