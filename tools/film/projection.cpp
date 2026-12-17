// Read a track exported by inspect.cjs on stdin. Project the same centres,
// hardware detail and directions through the native camera. This allows
// a whole cut to be checked at every shutter phase before exposing it.
#include "../../engine/camera.hpp"
#include "../../engine/cover.hpp"
using namespace Flight;
static void output(V a){printf(" %.10g %.10g %.10g",a.x,a.y,a.z);}
int main(){
    initBodies();Cover::init();
    double buffer[24];
    static_assert(sizeof(Control)==sizeof(buffer));
    while(scanf("%lf",&buffer[0])==1){
        for(int i=1;i<24;i++)if(scanf("%lf",buffer+i)!=1)return 1;
        Control c=__builtin_bit_cast(Control,buffer);
        Scene s;s.sample(c.time);
        Camera v{};v.optics(c,s);
        if(v.hidden||v.alt<1.49||v.halfTan<=0)return 2;
        printf("%.9g %.9g %.9g",v.meterPixels,v.distance,v.alt);
        output(v.dir);output(v.right);output(v.up);
        int id=subject(int(c.focus),s.t);
        auto point=[&](V w){
            V p=w-v.eye;double z=p.dot(v.dir);
            output({.5*c.width+v.meterPixels*p.dot(v.right)/z,
                   .5*c.height-v.meterPixels*p.dot(v.up)/z,z});
        };
        point(s.focus(id));
        // A constant reference point and two off-axis points on every
        // visible section. Preserve the identity through separation.
        for(int i=FIRST;i<=EAGLE;i++){
            Pose m=s.hardware(i);
            point(m*(Y*pivot[i]));
            point(m*(Y*(pivot[i]+.29*s.span(i))+Z*2.));
            point(m*(Y*(pivot[i]-.32*s.span(i))+X*2.));
        }
        for(int i=0;i<2;i++){
            auto m=Cover::position(i,s.t);
            point(pad+padBasis*m.p);
            point(pad+padBasis*(m*Cover::eye));
            point(pad+padBasis*(m*(Z*.184-Y*.161)));
        }
        point(s.body[TOWER]*(Y*110.7));
        point(s.body[COLUMBIA]*(Y*CMport));
        point(s.body[EAGLE]*(Y*LMport));
        putchar('\n');
    }
}
