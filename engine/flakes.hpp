#pragma once
// Included inside Effects. In AS11-36-5310 and 5311, slow specks drift
// across the approach even minutes after the adapter has opened. Their
// size distribution is inferred from imagery, not a measured particle log.
namespace Fragments {
constexpr int count=1072;
struct Particle {
    V origin,velocity,axis;
    double time,radius,spin,angle;
};
static Particle dust[count];
static bool ready=false;
inline void init(){
    Rng r{2981511};
    for(int i=0;i<count;i++){
        int j=PETAL0+i%4;
        bool lip=i%7<4;
        double t=lip?r.get(.067,1.795):r.get(.006,.24);
        double a=(j-PETAL0)*PI*.5+r.get(-.774,.774);
        double h=lip?87.773:r.get(88.2,94.04);
        double radius=lip?2.986:lerp(2.997,1.972,ramp(87.76,94.04,h));
        V radial=polar(a),tangent=radial.cross(Y);
        V p=polar(a,radius,h);
        double u=t/openDuration,angle=PI*.25*(.5*u+.5*u*u);
        double speed=PI*.25*(.5+u)/openDuration;
        V rot=panelAxis(j);
        V arm=(p-hinge(j)).rotate(rot,angle);
        V v=rot.cross(arm)*speed;
        if(lip){arm=p-hinge(j);v={};}
        double v0=r.get(),slow=.0046+.083*sq(r.get());
        double impulse=slow+v0*v0*(lip?.253:2.27);
        V direction=(radial+tangent*r.get(-1.32,1.32)+Y*r.get(lip?-.27:-.26,1.52)).unit();
        V axis=V{r.get(-1.,1.),r.get(-1.,1.),r.get(-1.,1.)}.unit();
        double d=.0037+.018*sq(sq(r.get()))+(i%47==0?.016:0.);
        dust[i]={hinge(j)+arm,v+direction*impulse,axis,t,d,r.get(.41,3.67),r.get(.0,TAU)};
    }
    ready=true;
}
inline int draw(double t){
    double time=t-separate;
    if(time<0.||time>=912.||cam.distance>4200.)return 0;
    if(!ready)init();
    // First variation of the Kepler field, centred on the reference
    // trajectory. The source stays inertially oriented during docking.
    // Integrate the tidal term on the free line at its weighted centroid.
    double mid=separate+time/3.;
    V r=holdECI.inverse(toECI(path(mid).p,mid)),g=r.unit();
    double mu3=mu/(r.len2()*r.len());
    Pose body=scene.body[0];
    int n=0;
    for(int i=0;i<count;i++){
        const auto& f=dust[i];
        double x=time-f.time;
        if(x<0.)continue;
        V p=f.origin+f.velocity*x;
        V mid=f.origin+f.velocity*(x/3.);
        p+=(g*(3.*g.dot(mid))-mid)*(.5*x*x*mu3);
        V world=body*p,delta=world-cam.eye;
        double d=delta.dot(cam.dir);
        if(d<=.02||!visible(world,f.radius*2.2))continue;
        double actual=f.radius*root(smooth(912.,365.,time));
        double visibleRadius=mx(actual,.89*d/cam.meterPixels);
        double coverage=sq(actual/visibleRadius);
        if(coverage<.0016)continue;
        Splat& point=shards[n++];
        point.location.set(delta,visibleRadius);
        point.data.set(.5+i,f.angle,.72+.448*fraction(.447*i),1.168-.493*fraction(.773*i));
        // Store the subpixel solid-angle factor in the length of the
        // axis. The vertex stage recovers the rotation axis independently.
        point.axis.set(body.r*f.axis*coverage,f.angle+f.spin*x);
    }
    return n;
}
} // namespace Fragments
