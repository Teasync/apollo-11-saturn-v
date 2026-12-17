// Convert inspection views relative to a spacecraft into orbit controls.
// Each input row: MET, target, camera ray X Y Z, centre station in m,
// vertical view height in m, up vector X Y Z, roll in degrees.
// Coordinate axes follow the local frame used to build each mesh.
#include "../../engine/camera.hpp"
#include <cstdio>
using namespace Flight;
int main(){
    initBodies();
    V ray,top; int id;double met,y,w,roll;
    while(scanf("%lf%d%lf%lf%lf%lf%lf%lf%lf%lf%lf",&met,&id,&ray.x,&ray.y,&ray.z,&y,&w,
                &top.x,&top.y,&top.z,&roll)==11){
        if(id<1||id>7||met<75.||ray.len()<1.e-7)return 1;
        Scene s;s.sample(met);
        Basis b=s.hardware(id).r;
        if(id==EAGLE)b=b*Basis::around(Y,PI);
        V normal=b*ray.unit(),head=b*top.unit();
        V p=s.focus(id),h=p.unit(),t= s.traj.fwd;
        V a=(t-h*t.dot(h)).unit(),side=a.cross(h);
        Control c{}; c.mode=2;c.focus=id;c.time=met;c.aspect=16./9.;c.width=3840;c.height=2160;
        c.zoom=w/(s.span(id)*2.112*.784);
        c.panY=(y-pivot[id])/s.span(id);
        c.azimuth=atan2(normal.dot(side),normal.dot(a))-(.437-1.769+.144*smooth(130.,510.,met));
        c.elevation=asin(clamp(normal.dot(h),-1.,1.))-(.174+.075*smooth(70.,140.,met)
            +1.186*smooth(420000.,10700000.,p.len()-R));
        Camera cam{};cam.optics(c,s);
        c.roll=atan2(cam.right.dot(head),cam.up.dot(head))+roll*rad;
        V sun=b.inverse(s.sun);
        printf("{\"0\":%.7f,\"4\":2,\"5\":0,\"6\":%d,\"7\":%.10f,\"8\":%.10f,\"9\":%.9f,"
               "\"10\":0,\"11\":%.9f,\"19\":0,\"21\":%.10f,\"range\":%.5f,\"sun\":[%.5f,%.5f,%.5f]}\n",
               met,id,c.azimuth,c.elevation,c.zoom,c.panY,c.roll,cam.distance,sun.x,sun.y,sun.z);
    }
}
