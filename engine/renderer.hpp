#pragma once
#include "camera.hpp"
#include "gas.hpp"
#include "complex.hpp"
#include "radiosity.hpp"
#include "auxiliary.hpp"

namespace Renderer {
using namespace Flight;
using namespace Mesh;
struct Draw {
    F4 transform[4];
    int first,num,flags,part;
};
static_assert(sizeof(Draw)==80);
constexpr int VISIBLE=1,SHADOW=2,WIDE=4,CUTOUT=8;
static Draw commands[128];
static F4 frame[50];
static double telemetry[40];
static int draws=0;
static Scene scene;
static Control controls;
static Camera cam;
static V shadowFocus;
static double shadowScale;
static bool aerialPad;
static V castOrigin[128];

// Render interactive shadows in the light's coordinate system. This
// also avoids subtracting two large camera-relative floats over the pad.
// Compare the actual inputs of the depth shader, with no tolerance or
// clock quantization. Camera turns can leave an entire map unchanged.
struct ShadowList {
    Draw caster[128];
    F4 projection[3];
    int count;
    bool update(bool wide){
        auto differs=[](F4 a,F4 b){return a.x!=b.x||a.y!=b.y||a.z!=b.z||a.w!=b.w;};
        F4 basis[]={frame[12],frame[13],frame[4]};
        basis[0].w=wide?481.f:frame[11].w;
        basis[1].w=wide?694.f:frame[12].w;
        basis[2].w=0.f;
        bool changed=false;
        for(int i=0;i<3;i++){
            changed|=differs(projection[i],basis[i]);
            projection[i]=basis[i];
        }
        V centre=wide?pad+Y*27.:shadowFocus;
        int n=0;
        for(int i=0;i<draws;i++){
            auto &d=commands[i];
            if(!(d.flags&(wide?WIDE:SHADOW)))continue;
            Draw &last=caster[n++];
            F4 offset;
            offset.set(castOrigin[i]-centre,1.);
            changed|=last.first!=d.first||last.num!=d.num||differs(last.transform[3],offset);
            for(int k=0;k<3;k++)changed|=differs(last.transform[k],d.transform[k]);
            last=d;
            last.transform[3]=offset;
        }
        changed|=count!=n;
        count=n;
        return changed;
    }
};
static ShadowList shadows[2];

inline void submit(int part,Pose pose,int level,int flags=3){
    if(aerialPad&&level==0&&aerialPart(part))level=aerialLevel;
    auto [first,num,solid]=parts[part][level];
    if(frame[27].w>0.&&part!=PAD_GROUND&&part!=FAR&&part!=VEG)flags|=WIDE;
    if(flags&(WIDE|SHADOW)){
        // A shadow pass has its own orthographic volume, unrelated to
        // visibility in the main camera. Retain offscreen casters inside
        // it. The retrieval line is the only non-rigid model transform.
        double r=reach[part][level];
        if(part==RETRIEVAL)r*=mx(1.,pose.r.y.len());
        // Match padProject in common.glsl, including the light direction.
        if((flags&WIDE)&&(pose.p-pad-Y*27.).len2()>
           sq(r+root(2.*sq(frame[27].w)+sq(694.))))flags&=~WIDE;
        if((flags&SHADOW)&&(pose.p-shadowFocus).len2()>
           sq(r+root(2.*sq(shadowScale)+sq(frame[12].w))))flags&=~SHADOW;
    }
    if(!num||!flags)return;
    if(draws>=127)__builtin_trap();
    castOrigin[draws]=pose.p;
    Draw &d=commands[draws++];
    d.transform[0].set(pose.r.x);d.transform[1].set(pose.r.y);d.transform[2].set(pose.r.z);
    d.transform[3].set(pose.p-cam.eye,1.);
    d.first=first;d.num=solid;d.flags=flags;
    d.part=part==HGA_ARRAY||part==HGA_ARM||part==PROBE?int(COLUMBIA):part;
    if(int(frame[22].w)==part&&frame[20].w>-.63)d.flags|=CUTOUT;
    if(solid<num){
        if(solid)castOrigin[draws]=pose.p;
        Draw &leaves=solid?commands[draws++]:d;
        leaves=d;leaves.first+=solid;leaves.num=num-solid;
        leaves.flags|=CUTOUT;
    }
}
inline bool visible(V p,double r){
    V rel=p-cam.eye;
    double z=rel.dot(cam.dir),extent=cam.halfTan;
    if(z<-r||z>r*cam.meterPixels*2.34||cam.occluded(p,r))return false;
    return mag(rel.dot(cam.right))<z*extent*controls.aspect+r*(1.+extent*controls.aspect)
        && mag(rel.dot(cam.up))<z*extent+r*(1.+extent);
}
inline void ground(bool moving){
    double t=scene.t,dist=(cam.eye-pad).len();
    aerialPad=moving&&dist>1500.&&cam.meterPixels<.19*(dist-600.);
    if(dist>128000.||cam.alt>82000.)return;
    Pose origin{pad,{}};
    double pixels=cam.meterPixels/mx(1.,dist)*(controls.quality>2.?2.41:controls.quality>1.?1.52:1.);
    int detail=pixels>7.3?2:pixels>1.6?1:0;
    bool drawPad=visible(pad+Y*55.,77.);
    int flags=(drawPad?VISIBLE:0)+((shadowFocus-pad).len()<251.?SHADOW:0);
    if(drawPad||(flags&SHADOW)||frame[27].w>0.){
        const Pose platform{pad,padBasis};
        submit(LAUNCHER,platform,detail,flags);
        submit(TOWER_BASE,platform,detail,flags);
        submit(TOWER_PIPES,platform,detail,flags);
        submit(CRANE,platform,detail,flags);
        for(int i=0;i<9;i++){
            auto arm=armPose(i,t);
            Pose structure=platform.then(arm.p,arm.r);
            submit(ARM0+i,structure,detail,flags);
            if(feeds(i))submit(PLATE0+i,structure.then(carrierSlip(i,t)),detail,flags);
        }
        auto fit=[&](int part,Pose pose){
            submit(part,platform.then(pose.p,pose.r),detail,flags);
        };
        if(detail||t<2.)for(int k=0;k<2;k++){
            Pose s=Cover::position(k,t);
            fit(NOSE_SHELL,s);
            if(detail){
                V a=s*Cover::eye;
                int count=detail==2?7:3;
                for(int j=0;j<count;j++){
                    V b=Cover::cordPoint(k,s,t,(j+1.)/count);
                    Basis line=Basis::along(b-a);
                    line.y=b-a;
                    fit(RETRIEVAL,{a,line});a=b;
                }
            }
        }
        for(int j=0;j<3;j++){
            fit(TSM,tailMount(j));
            fit(TAIL_CARRIER,mastEnd(j,t));
            fit(TAIL_VISOR,visorPose(j,t));
        }
        for(int j=0;j<4;j++){
            fit(HOLD_STAND,shoeMount(j));
            fit(HOLD_ARM,linkPose(j,t));
            fit(HOLD_COVER,capPose(j,t));
        }
    }
    if(visible(pad,490.)||frame[27].w>0.){
        submit(TRENCH,origin,detail,3);
        submit(UTILITIES,origin,detail,3);
        submit(TANK_FARM,origin,detail>0?1:0,3);
        submit(PAD_GROUND,origin,0,1);
    }
    if(visible(pad,1590.)&&pixels>.047)submit(VEG,origin,pixels>.81?1:0,1);
    if(visible(pad,7100.))submit(FAR,origin,0,1);
}
inline void vehicles(){
    for(int i=1;i<COUNT;i++){
        if(!exists(i,scene.t))continue;
        // The closed SLA is opaque. Omit concealed parts at a distance.
        if(i==EAGLE&&scene.t<separate&&cam.distance>13.)continue;
        V p=scene.body[i]*(Y*pivot[i]);
        double span=i==FIRST?47:i==SECOND?34:i==THIRD?21:i==TOWER?14:i==COLUMBIA?11:9;
        double dist=mx((p-cam.eye).len()-span*.37,.26);
        double px=cam.meterPixels/dist;
        int flags=visible(p,span*.64)?VISIBLE:0;
        if((p-shadowFocus).len()<shadowScale*2.4+span)flags|=SHADOW;
        if(px*span<.72)continue;
        double density=px*(controls.quality>2.?2.16:controls.quality>1.?1.29:1.);
        int level=density>11.?2:density>1.36?1:0;
        submit(i,scene.hardware(i),level,flags);
        if(i==COLUMBIA){
            if(scene.t>escape-.04)submit(PROBE,probePose(scene.body[i],scene.t),level,flags);
            if(scene.t>=separate){
                auto hinge=boomPose(scene.body[i],scene.t);
                submit(HGA_ARM,hinge,level,flags);
                submit(HGA_ARRAY,arrayPose(hinge,scene.t),level,flags);
            }
        }
    }
}
inline void metrics(){
    double t=scene.t;
    int id=cam.id;
    V speed=scene.speed(id);
    bool free=movesIndependently(id)&&t>=release[id];
    V bodyPoint=free?scene.body[id]*(Y*pivot[id]):scene.traj.p;
    V fixed=cam.mode==GROUND?cam.tripodDirection:cam.dir;
    double altitude=reportedHeight(bodyPoint,scene.traj.range,t);
    double met=t<0?0.:t;
    auto f=scene.engines;
    double downrange=scene.traj.range;
    double g=properG(t);
    if(free){
        if(id!=THIRD){
            downrange=R*acos(clamp(bodyPoint.unit().y,-1,1));
            altitude=mx(.0,bodyPoint.len()-R);
        }
        State state=loose[id].sample(t);
        double u=(t-loose[id].time)/mx(.0001,loose[id].motorTime);
        V powered=loose[id].totalImpulse*(6.*clamp(u)*clamp(1.-u)/mx(.0001,loose[id].motorTime));
        g=(accel(state,loose[id].bc)+state.p.unit()*(mu/state.p.len2())+powered).len()/9.80665;
    }
    if(free&&seaTarget(id)&&t>=loose[id].impact){
        g=(speed+bodyPoint.unit()*2.86).len()/(.336*9.81);
    }
    if(t>=separate&&(id==COLUMBIA||id==FOLLOW))g=Rendezvous::force(t-separate).len()/9.80665;
    telemetry[0]=altitude;telemetry[1]=speed.len();telemetry[2]=g;
    bool inspectThird=id==THIRD&&t>=separate;
    bool inspectEagle=id==EAGLE&&t>=separate;
    telemetry[3]=downrange;
    telemetry[4]=(free||inspectThird||inspectEagle)?id:active(t);
    telemetry[5]=free||inspectThird?0.:inspectEagle?1.:propellant(t);
    telemetry[6]=id;
    telemetry[7]=cam.distance;telemetry[8]=cam.alt;telemetry[9]=cam.halfTan;
    telemetry[10]=cam.audio.emission;telemetry[11]=cam.audio.distance;
    telemetry[12]=cam.audio.rumble;telemetry[13]=cam.audio.wind;
    telemetry[14]=cam.audio.transmission;telemetry[15]=cam.audio.drive;
    telemetry[16]=atan2(fixed.z,fixed.x);telemetry[17]=asin(clamp(fixed.unit().y,-1,1));
    telemetry[18]=cam.hidden;telemetry[19]=f.power();telemetry[20]=scene.traj.p.len()-R-deck;
    telemetry[21]=mag(met);telemetry[22]=cam.subjectLength;
    telemetry[23]=speed.dot(bodyPoint.unit());
    for(int i=1;i<=TOWER;i++)telemetry[23+i]=loose[i].impact;
    telemetry[28]=(speed+northAxis.cross(bodyPoint)*omega).len();
    telemetry[32]=scene.t<separate?0.:(scene.body[EAGLE]*(Y*LMport)-scene.body[COLUMBIA]*(Y*CMport)).len();
    telemetry[33]=scene.t<separate?0.:Rendezvous::sample(scene.t).v.y;
    telemetry[34]=splashDuration;
    telemetry[35]=cam.audio.bearing;
    telemetry[36]=cam.audio.boomAge;telemetry[37]=cam.audio.boomLevel;
    telemetry[38]=cam.audio.splashAge;telemetry[39]=cam.audio.splashLevel;
    telemetry[29]=cam.eye.x;telemetry[30]=cam.eye.y;telemetry[31]=cam.eye.z;
}
inline void prepare(double pupilX=0.,double pupilY=0.,double iris=0.,double filmHeight=0.,
                    double focusBias=0.,bool moving=false){
    auto &s=scene;auto &c=controls;
    s.sample(c.time);cam.optics(c,s);
    frame[49].set();
    if(iris>0.&&filmHeight>0.){
        // Thin lens in SI units. Parallel axes with an offset projection
        // keep one subject plane registered across every aperture sample.
        double focalLength=filmHeight/(2.*cam.halfTan);
        double radius=mn(focalLength/(2.*iris),.213);
        double dx=pupilX*radius,dy=pupilY*radius;
        double focus=mx(1.,cam.distance+focusBias);
        cam.eye+=cam.right*dx+cam.up*dy;
        cam.localUp=cam.eye.unit();cam.alt=cam.eye.len()-R;
        double halfHeight=cam.halfTan*focus;
        frame[49].set(-dx/(halfHeight*c.aspect),-dy/halfHeight,0.,0.);
    }
    double t=s.t;
    V up=cam.localUp;
    double h=mx(0.,s.traj.p.len()-R-deck);
    const auto sky=skyAt(t);
    V sun=sunAt(t,cam.eye);
    V moon=toECEF(sky.moon*1000.,t)-cam.eye;
    V pole=toECEF(sky.pole,t);
    V equator=toECEF(sky.meridian,t);
    V target=cam.target.len()>R-100.?cam.target:cam.eye;
    double sunElev=up.dot(sun);
    V solar=grazingSun(target,sun);
    double occlusion=solar.dot({.2126,.7152,.0722});
    double horizon=-root(mx(0.,1.-sq(R/(R+cam.alt))));
    double vis=smooth(-.002,.017,sunElev-horizon);
    frame[40].set(solar/mx(1.e-8,occlusion),vis);
    frame[41].set(moon.unit(),1737400./moon.len());
    frame[42].set(pole,cos(omega*t));
    frame[43].set(equator,sin(omega*t));
    frame[44].set(pole.cross(equator),horizon);
    V shadowX=sun.cross(mag(sun.dot(Y))<.92?Y:Z).unit();
    V shadowY=shadowX.cross(sun);
    shadowScale=clamp(cam.distance*cam.halfTan*1.09,6.,mx(21.,cam.subjectLength*.73));
    if(cam.mode==GROUND&&t<20.)shadowScale=85.;
    shadowFocus=cam.target;
    if(cam.mode==GROUND&&h>30000.)shadowScale=84.;
    if(cam.mode!=GROUND&&cam.distance>60000.)shadowScale=198.;
    double depth=mx(135.,shadowScale*2.3);
    auto e=s.engines;
    // Keep tail-off attached to the departing stage until it burns out.
    int stage=t<icSep+.668?FIRST:t<iiSep+.634?SECOND:THIRD;
    double nozzle=stage==FIRST?0.:stage==SECOND?j2base:ivbase;
    Pose assembly=s.hardware(stage);
    V outlet=assembly*(Y*nozzle);
    V rel=outlet-cam.eye;
    V axis=s.body[stage].r.y;
    double atm=pressure(h);
    bool hot=t>=-3.36&&t<=ivOff+2.38;
    hot=hot||(t>restart&&t<tliOff+2.38);
    hot=hot&&!cam.occluded(outlet,64.);
    if(hot)Gas::solve(t,atm,stage);
    else Gas::plumeLength=Gas::spread=0.;
    double relTime=t;
    frame[0].set(cam.right,cam.halfTan);
    frame[1].set(cam.up,c.aspect);
    frame[2].set(cam.dir,relTime);
    frame[3].set(up,cam.alt);
    frame[4].set(sun,occlusion);
    frame[5].set(pad-cam.eye,c.quality);
    frame[6].set(northAxis,lon);
    frame[7].set(rel,cam.occluded(outlet,4.)?0.:e.power());
    frame[8].set(axis,stage);
    frame[9].set(assembly.r.x,e.center);
    frame[10].set(assembly.r.z,atm);
    frame[11].set(shadowFocus-cam.eye,shadowScale);
    frame[12].set(shadowX,depth);
    frame[13].set(shadowY,Gas::plumeLength);
    frame[14].set(cam.nearZ,c.width,c.height,cam.distance);
    frame[15].set(cam.target-cam.eye,cam.subjectLength);
    frame[16].set(e.f1,e.j2,e.j2s,h);
    frame[17].set(c.exposure,cam.mode,Gas::spread,sunElev);
    // Earth longitude/latitude basis, rotated into a conventional map frame.
    frame[18].set(Y*cos(lat)+Z*sin(lat),lat);
    frame[19].set(X,deck);
    auto &aux=Auxiliary::engines;
    aux.sample(s);
    for(int i=0;i<3;i++){
        auto light=aux.light[i];
        frame[30+2*i].set(light.center-cam.eye,light.watts);
        frame[31+2*i].set(light.axis,light.radius);
    }
    for(int i=0;i<4;i++)frame[36+i].set(aux.quad[i]-cam.eye,aux.drive[i]);
    // State for the local water surface, impact and re-entry lighting.
    bool tracked=seaTarget(cam.id)&&t>release[cam.id];
    frame[20].set(0,0,0,-900.);
    frame[21].set();
    frame[22].set();
    frame[23].set();
    // Before any breakup this vector can carry the relative distance
    // through the air. Integrate from a fixed epoch for exact replay.
    if(t>=56.&&t<=84.){
        constexpr int intervals=32;
        double dt=(t-56.)/intervals,swept=0.;
        V relative;
        for(int i=0;i<=intervals;i++){
            double met=56.+dt*i;
            relative=Flight::velocity(met)-sounding(path(met).p.len()-R).wind;
            swept+=relative.len()*(i==0||i==intervals?1.:(i&1?4.:2.));
        }
        V flow=relative.unit();
        frame[23].set(swept*dt/3.,flow.dot(assembly.r.x),flow.dot(assembly.r.z),0.);
    }
    double glow=0.,entryX=0.,entryZ=0.;
    if(tracked){
        int id=cam.id;
        const FreeBody &b=loose[id];
        double age=t-b.impact;
        V site=b.water(b.impact).p,surface=site.unit();
        V axis=northAxis.cross(surface).unit();
        double size=id==FIRST?1.:id==SECOND?.818:.411;
        frame[20].set(site-cam.eye,age);
        frame[21].set(axis,size);
        frame[22].set(axis.cross(surface),id);
        if(age>-.67){
            V hardware=b.pose(b.impact).r.y;
            V trailing=hardware*((hardware.dot(surface)>0.?1.:-1.)*s.span(id)*.414);
            entryX=trailing.dot(axis);entryZ=trailing.dot(axis.cross(surface));
        }
        V v=s.speed(id);
        double h=s.focus(id).len()-R;
        double tau=id==FIRST?78.:id==TOWER?58.:32.;
        double ramp=smooth(release[id]+13.,release[id]+tau,t);
        glow=pulse(10180.,29500.,55700.,98100.,h)*smooth(1250.,6510.,v.len())*ramp;
        frame[23].set(v.unit(),glow);
    }
    frame[24].set(cam.meterPixels,s.speed(0).len(),entryX,entryZ);
    bool padArea=c.quality>.5&&(cam.eye-pad).len()<10500.&&visible(pad+Y*53.,559.);
    frame[27].set(pad+Y*27.-cam.eye,padArea?481.:0.);
    frame[28].set(cam.vehicleAxis,cam.hidden?1.:0.);
    frame[29].set(f1Power(t,0),f1Power(t,1),f1Power(t,2),f1Power(t,3));
    draws=0;
    ground(moving);vehicles();metrics();
}
} // namespace Renderer
