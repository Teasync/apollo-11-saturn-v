// Crystals intersect the near field and enclose the camera just after
// liftoff. Check a superset of the film apertures in both directions.
#include "../engine/renderer.hpp"
#include "../engine/atmospherics.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace Effects;
struct Record {int count;unsigned int sum;};
int main(){
    initBodies();
    Record record[10][73]{};
    int high=0,checks=0;
    for(int sweep=0;sweep<2;sweep++)for(int q=0;q<10;q++){
        for(int tick=0;tick<73;tick++){
            int i=sweep?9-q:q,j=sweep?72-tick:tick;
            double time=-3.+.25*j;
            double az=i<4?-.831+.137*i:.447*i;
            double zoom=i<4?.048:(i<7?.411:1.159);
            double tilt=i<4?-.078:.123;
            controls={time,16./9.,3840.,2160.,2.,.0,.0,az,tilt,zoom,
                .0,i<4?-.506:(i<7?-.32:.0),20.,3.,0.,1.,0.,0.,1.,0.,.18,.0,1.38,1.};
            scene.sample(time);cam.optics(controls,scene);
            int n=ice(.00011);
            assert(n>=0&&n<=frostCapacity);
            if(n>high){
                printf("peak %d at %.2f, zoom %.3f, azimuth %.2f\n",n,time,zoom,az);
                high=n;
            }
            unsigned int sum=2166136261u;
            for(int k=0;k<n;k++){
                auto p=shards[k].location;
                assert(p.w>0.&&p.w<.25f);
                assert(__builtin_isfinite(p.x+p.y+p.z));
                const unsigned char* b=(unsigned char*)&shards[k];
                for(unsigned m=0;m<sizeof(Splat);m++)sum=(sum^b[m])*16777619u;
            }
            Record& r=record[i][j];
            if(!sweep)r={n,sum};
            else assert(n==r.count&&sum==r.sum);
            checks+=n;
        }
    }
    printf("Checked %d particle appearances. Peak %d of %d\n",checks,high,frostCapacity);
    assert(high<frostCapacity);
}
