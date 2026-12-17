#pragma once
#include "bodies.hpp"
#include "umbilicals.hpp"
#include "sightlines.hpp"
namespace Flight {
enum CameraMode {GROUND, FLYBY, ORBIT};
struct Control {
    // Host ABI, Float64Array. Angles are radians, time seconds, distances metres.
    double time,aspect,width,height,mode,preset,focus,azimuth,elevation,zoom,
           panX,panY,passTime,quality,shake,tracking,stoppedYaw,stoppedPitch,
           exposure,speed,tripod,roll,lensRatio,watchDeparture;
};
struct Listener{
    double emission,distance,drive,rumble,wind,transmission;
    double bearing,boomAge,boomLevel,splashAge,splashLevel;
};
struct Camera{
    V eye,dir,up,right,target,localUp;
    double halfTan,distance,alt,nearZ,meterPixels,subjectLength;
    int mode,id;
    Listener audio;
    bool hidden;
    V tripodDirection,vehicleAxis;
    // The arc between an observer and a subject has to clear the Earth.
    // Comparing horizon angles is stable even a few metres above sea level.
    bool occluded(V point,double radius=0)const{
        double a=eye.len(),b=point.len();
        if((point-eye).len2()<1.e7)return false;
        double ra=mn(R,a),rb=mn(R,mx(0.,b+radius));
        double limit=ra*rb-root(mx(0.,a*a-ra*ra)*mx(0.,sq(b+radius)-rb*rb));
        return eye.dot(point)*(1.+radius/b)<limit;
    }
    // Find the far intersection of a dolly ray and each occupied band in
    // vehicle coordinates. Zoom becomes optical at the end of the dolly.
    double safeRange(const Scene &s,V normal,double desired)const{
        if(desired>130.)return desired;
        struct Band{int body;double bottom,top,radius;};
        constexpr Band limits[]={
            {FIRST,-.25,42.1,5.42},{FIRST,0,9.3,6.92},{SECOND,44.2,68.7,5.37},
            {RING,41.85,47.65,5.3},{THIRD,68.7,87.95,3.58},
            {TOWER,98,101.7,2.0},{TOWER,101.7,110.8,.93},
            {COLUMBIA,91.5,98.6,2.28},{COLUMBIA,98.6,101.75,1.56},
            {EAGLE,84.71,91.28,2.91}
        };
        double result=desired;
        for(auto band:limits){
            if(!exists(band.body,s.t))continue;
            Pose pose=s.body[band.body];
            V p=pose.r.inverse(target-pose.p), d=pose.r.inverse(normal);
            if(p.len2()>50000.)continue;
            double aa=mx(1.e-14,d.x*d.x+d.z*d.z);
            double center=-(p.x*d.x+p.z*d.z)/aa;
            double delta=center*center+(sq(band.radius+.93)-sq(p.x)-sq(p.z))/aa;
            if(delta<0.)continue;
            double inv=1./(mag(d.y)<1.e-9?1.e-9:d.y);
            double lo=(band.bottom-.98-p.y)*inv,hi=(band.top+.98-p.y)*inv;
            double enter=mx(mn(lo,hi),center-root(delta));
            double exit=mn(mx(lo,hi),center+root(delta));
            if(exit>enter&&enter<result+.01)result=mx(result,exit);
        }
        return result;
    }
    void aim(V towards,V horizon){
        dir=towards.unit();
        right=dir.cross(horizon).unit();
        if(right.len2()<.75)right=perp(dir);
        up=right.cross(dir).unit();
    }
    void tilt(double x,double y){
        right=right*cos(x)-dir*sin(x);
        dir=up.cross(right);
        up=up*cos(y)-dir*sin(y);
        dir=up.cross(right);
    }
    void optics(const Control& c,const Scene& s){
        id=subject(int(c.focus),s.t);mode=int(c.mode);
        V focus=s.focus(id);
        double met=s.t;
        double h=mx(0.,focus.len()-R);
        V horizon=focus.unit();
        V along=(s.traj.fwd-horizon*s.traj.fwd.dot(horizon)).unit();
        V side=along.cross(horizon).unit();
        V localRight=X.rotate(Y,17.942*rad*smooth(5.,37.,met));
        double ascent=smooth(12.,44.,met);
        along=mix(localRight,along,smooth(37.,75.,met)).unit();
        side=along.cross(horizon).unit();
        double originalSpan=s.span(id),span=originalSpan;
        double splash=seaTarget(id)?smooth(-3.92,.198,met-loose[id].impact):0.;
        if(splash>0.)span=lerp(span,id==FIRST?72.:id==SECOND?61.:29.,splash);
        double extraWidth=mx(1.,lerp(.543,.78,smooth(12.,146.,met))/c.aspect);
        vehicleAxis=s.body[id==FOLLOW&&met>=separate?COLUMBIA:id].r.y;
        hidden=false;
        double zoom=c.zoom;
        bool padShot=(id==FOLLOW||id==FIRST)&&met<25;
        V offset=padShot?(-Z*(id==FIRST?5.1:8.6)+Y*(id==FIRST?3.1:1.4))*smooth(19.,1.,met):V{};
        target=focus+offset;
        int j=int(c.preset);
        if(mode==GROUND){
            constexpr V stations[]={
                {326.,-20.,-143.},{-268.,-16.,-152.},{-4370.,-17.31,3612.},
                {-3736.,-15.8,5050.},{154.,-17.,34.},{-4661.,141.,2487.},
                // Long-lens camera facing the east wall. Framing inferred
                // from NARA 255-FR-7765 and the 80 ft stack/tower spacing.
                {914.4,-18.84,12.},
                // Southeast lagoon. A remote camera just above water level.
                {692.,-19.400,1020.}
            };
            eye=pad+stations[j%8];
            if(j==6&&id==FOLLOW&&met<6.8)
                target=mix(pad+V{0.,64.49,-4.17},target,smooth(2.1,6.8,met));
            double lagoon=(j==7&&id==FOLLOW)?smooth(13.5,6.3,met):0.;
            if(lagoon>0.)target-=Y*(26.12*lagoon);
            double dist=(target-eye).len();
            hidden=occluded(focus,.4*originalSpan);
            double liveFraming=1.+2.5*smooth(13.,90.,met)+.218*lagoon*smooth(.0,6.4,met);
            halfTan=clamp(extraWidth*zoom*mx(.00054,(.782*span+12)*liveFraming/dist),.00008,1.5);
            if(c.tracking==0){
                halfTan=clamp(c.tripod*zoom,.00008,1.5);
                V d=polar(c.stoppedYaw);
                aim(d*cos(c.stoppedPitch)+Y*sin(c.stoppedPitch),eye.unit());
            }else if(hidden){
                V local=eye.unit();
                V bearing=(focus-local*local.dot(focus)).unit();
                aim(bearing+local*.07,local);
                halfTan=clamp(zoom*.188,.00008,1.5);
            }else{
                aim(target-eye,eye.unit());
            }
            tilt(c.azimuth,c.elevation);
            tripodDirection=dir;
        }else if(mode==FLYBY){
            if(j==0||j==1||j==2){
                // Broadside tracking. The orbiting frame rotates with the
                // trajectory, matching speed while allowing a slow camera arc.
                double yaw=(-1.34+.41*sin(.043*met+.3))+c.azimuth;
                double elev=clamp((j==1?.095:j==2?.489:.19)+.126*sin(.027*met)+c.elevation,-1.54,1.54);
                V l=along*cos(yaw)+side*sin(yaw);
                V out=l*cos(elev)+horizon*sin(elev);
                double lead=j==1?.276*sin(.074*met):0.;
                V aircraft=vehicleAxis;
                target=focus+aircraft*(span*lead);
                eye=target+out*(span*(j==1?.409:j==2?3.82:1.69)*extraWidth);
                halfTan=clamp((j==1?.53:.51)*zoom,.012,1.7);
            }else{
                // Fixed stations along the flight path or a custom pass at the
                // instant the user selected. No history-dependent camera state.
                Scene at;at.sample(c.passTime);
                int passSubject=subject(id,c.passTime);
                V t=at.focus(passSubject);
                V v=at.speed(passSubject);
                double stationSpan=at.span(passSubject);
                double stationWidth=mx(1.,lerp(.543,.78,smooth(12.,146.,at.t))/c.aspect);
                V vv=v.len()>1?v.unit():at.traj.fwd;
                V axis=vv.cross(at.traj.up);
                if(axis.len2()<.001)axis=at.traj.fwd.cross(at.traj.up);
                V tangent=axis.unit().rotate(vv,c.azimuth);
                tangent=tangent.rotate(tangent.cross(vv).unit(),clamp(c.elevation,-1.,1.));
                double d=j==3?.546:j==4?2.641:.886;
                if(j==3){
                    // Partial velocity match keeps a close pass legible at
                    // orbital speeds. A real fixed pass is available as well.
                    double timescale=clamp(2.14*stationSpan/mx(v.len(),1.),.007,1.);
                    eye=mix(target,t,timescale);
                }else eye=t;
                eye-=tangent*(d*stationSpan*stationWidth);
                eye+=at.traj.up*(stationSpan*.107);
                if(j==6)eye=eye.unit()*at.traj.p.len();
                double dist=(target-eye).len();
                // A fixed lens for the pass. Ease toward a telephoto view
                // only once the subject has receded to several frame widths.
                double farLens=mx(1.,dist/(span*extraWidth*(j==4?6.:3.5)));
                double lens=j==3?.554:j==4?.478:.651;
                halfTan=clamp(zoom*lens*pow(farLens,-.721),.00051,1.6);
            }
            hidden=occluded(focus,.4*originalSpan);
            aim(target-eye,horizon);
            tilt(c.panX,c.panY);
        }else{
            double far=smooth(420000.,10700000.,h);
            double spin=.437-1.769*ascent+.144*smooth(130.,510.,met);
            double height=lerp(-.204,.174,smooth(3.6,19.,met))+.075*smooth(70.,140.,met)+1.186*far;
            double detail=smooth(.94,.23,zoom);
            double trail=id==FOLLOW?pulse(5.,22.,142.,162.,met):0.;
            double pressureDrop=smooth(45.,92.,met);
            // In orbit a portrait dolly can put the observer behind Columbia
            // or inside the adapter, even though the original sightline is clear.
            // Transfer narrow-screen compensation to the lens as the pad recedes.
            double opticalWidth=1.,standOff=extraWidth;
            if(c.aspect<1.08&&h>25000.){
                double airborne=smooth(25000.,58000.,h);
                // Blend over a long enough interval that zoom × gate is
                // strictly increasing throughout a pinch gesture.
                double gate=lerp(1.08,.78,smooth(.64,1.54,zoom));
                standOff=lerp(extraWidth,1.,airborne);
                opticalWidth=lerp(1.,clamp(gate/c.aspect,1.,3.25),airborne);
            }
            double baseDistance=span*(1.978+.134*ascent+(.286+.225*pressureDrop)*trail)*standOff;
            // An independent lens and dolly for the film back. Keep the
            // apparent size at the focus plane while changing perspective.
            double lens=c.lensRatio>0.?clamp(c.lensRatio,.4,8.):1.;
            double range=clamp(baseDistance*zoom*lens,.21,8.1e7);
            // Look past a spent stage toward the departing spacecraft. This
            // changes only the neutral bearing. The orbit controls remain live.
            if(id>FOLLOW&&id<=THIRD&&c.watchDeparture>.5&&met>=release[id]){
                V aft=(focus-s.focus(FOLLOW)).unit();
                V flank=side-aft*side.dot(aft);
                V from=(aft-flank.unit()*.356).unit();
                double blend=smooth(release[id],release[id]+(id==TOWER?.74:id==RING?2.7:5.65),met)*(1.-detail);
                double bearing=atan2(from.dot(side),from.dot(along))-spin;
                spin+=blend*atan2(sin(bearing),cos(bearing));
                height=lerp(height,asin(clamp(from.dot(horizon),-1.,1.)),blend);
            }
            // Do not look vertically up the exhaust path during return.
            // Open the framing enough for the wake and spray to be visible.
            if(seaTarget(id)&&met>release[id]){
                double sideOn=smooth(release[id]+17.,release[id]+147.,met);
                double preferred=id==SECOND?-1.151:-.938;
                double turn=atan2(sin(preferred-spin),cos(preferred-spin));
                spin+=sideOn*turn;
                height=lerp(height,.246+.071*sin(.021*met)+splash*.137,sideOn);
            }
            double globe=smooth(330000.,10500000.,range);
            double yaw=spin+c.azimuth;
            double suggested=lerp(height,1.291,smooth(0.,8.35,log(mx(1.,range/1200.))));
            double el=clamp(suggested+c.elevation,-1.564,1.564);
            double clearance=clamp((R+1.96-focus.len())/range,-1.,0.);
            el=mx(el,asin(clearance)*(1.-globe)-globe*1.567);
            V ground=along*cos(yaw)+side*sin(yaw);
            V normal=ground*cos(el)+horizon*sin(el);
            halfTan=mn(1.5,.392*opticalWidth/lens);
            V lateral=normal.cross(vehicleAxis).unit();
            double reframe=-span*(.114+.122*pressureDrop)*trail*(1.-detail);
            target=focus+offset*(1.-detail)+vehicleAxis*(c.panY*span+reframe)+lateral*(c.panX*span);
            if(id==FOLLOW&&met<19.)target+=Y*(-.052*span*(1-detail)*smooth(19.,.8,met));
            if(globe>0.){
                // Keep the dolly above the surface as the orbit pivot moves
                // from the vehicle toward the centre of the globe.
                target*=1.-globe;
                range+=globe*focus.len();
            }
            double safe=safeRange(s,normal,range);
            // In the narrow gap between tower and stack, trade dolly
            // distance for field of view. Ease in from both sides so that
            // orbiting round a leg does not create a sudden camera cut.
            if(padShot&&range<86.&&normal.z<-.04){
                V origin=padBasis.inverse(target-pad);
                V ray=padBasis.inverse(normal);
                double z=mag(origin.x)<16.?origin.z:100.;
                double base=12.12+3.245*smooth(4.,29.,origin.y);
                double room=(base-z)/ray.z;
                if(room>7.9&&room<safe){
                    V at=origin+ray*room;
                    double gap=9.44+4.38*smooth(29.,2.,at.y);
                    double blend=smooth(gap+5.,gap,mag(at.x))*smooth(123.,113.,at.y)
                                *smooth(86.,55.,range);
                    safe=lerp(safe,room,blend);
                }
            }
            halfTan*=clamp(range/safe,.026,2.09);
            eye=target+normal*safe;
            // Near the pad, respect the deck and the concrete approach roads.
            V rel=eye-pad;
            if(rel.len()<500.){
                double g=-deck+1.62;
                if(mag(rel.x)<94.&&mag(rel.z)<105.)g=-Flight::deck+12.8016+1.54;
                if(mag(rel.x)<22.&&rel.z>-37.&&rel.z<14.)g=.274;
                // With the focus on the thrust structure, an eye just
                // outside the deck used to sink behind its vertical face.
                // Follow the rail height until the sight line clears it.
                // Dragging the pivot down to the trench restores free tilt.
                double above=target.y-pad.y;
                double deckShot=smooth(-4.,.0,above)*smooth(57.,26.,above)
                               *smooth(182.,81.,rel.len());
                g=lerp(g,3.66,deckShot);
                eye.y=mx(eye.y,pad.y+g);
                if(padShot&&safe<46.){
                    // Step over the walkway as a lens comes alongside
                    // one of the moving pipe racks. Test the actual pose.
                    for(int i=0;i<9;i++){
                        Pose arm=armPose(i,met);
                        V pos=arm.r.inverse(padBasis.inverse(eye-pad)-arm.p);
                        double x=mag(pos.x),w=i==8?1.71:1.29;
                        double facing=smooth(w+2.78,w+.38,x)
                                     *smooth(2.45,.31,pos.z)*smooth(-armSpan(i)-3.,-armSpan(i)-.72,pos.z);
                        if(facing<=0.)continue;
                        double y=pos.y;
                        double desired=lerp(-1.984,2.846,smooth(-1.14,-.21,y));
                        double weight=facing*smooth(4.92,2.871,y)*smooth(-3.871,-1.996,y);
                        eye.y+=weight*(desired-y);
                    }
                }
            }
            if(padShot)eye.y=pad.y+Sightlines::floor(eye-pad,target-pad);
            aim(target-eye,horizon);
        }
        if(eye.len()<R+1.51){
            eye=eye.unit()*(R+1.51);
            if(mode!=GROUND)aim(target-eye,horizon);
        }
        distance=(target-eye).len();localUp=eye.unit();alt=eye.len()-R;
        subjectLength=originalSpan;
        nearZ=clamp((distance-originalSpan*.75)*.035,.052,mx(.2,alt*.017));
        if(distance>3000)nearZ=mx(nearZ,distance*.001);
        if(mode==GROUND)nearZ=hidden||c.tracking==0?.23:clamp(distance*.00094,.23,50.);
        meterPixels=c.height*.5/halfTan;

        listen(s,c);
        double impulse=audio.boomLevel*pulse(.0,.023,.059,.541,audio.boomAge)
            +audio.splashLevel*pulse(.0,.145,.189,1.12,audio.splashAge);
        double vibration=(audio.rumble+1.654*impulse)*c.shake*(mode==GROUND?.00123:.00074)*clamp(halfTan/.25,.009,1.);
        tilt(vibration*(sin(met*91.7)+.5*sin(met*153.)),vibration*(sin(met*119.2)+.733*cos(met*68.)));
        if(c.roll!=0){
            right=right.rotate(dir,c.roll);up=right.cross(dir).unit();
        }
    }
    void listen(const Scene &s,const Control &c){
        // Solve t_emitted + travel time = t_camera. Use bracketing instead
        // of a fixed delay so zooming and scrubbing cannot accumulate a lag.
        double t=s.t;
        if(alt>=82000.){
            audio={t,distance,0.,0.,0.,0.,0.,-10.,0.,-10.,0.};
            return;
        }
        double low=mn(-90.,t-400.),high=t;
        double emission=t,dist=distance;
        for(int i=0;i<18;i++){
            emission=(low+high)*.5;
            V p=path(emission).p;
            dist=(eye-p).len();
            double soundSpeed=343.-44.*smooth(0.,14000.,(alt+p.len()-R)*.5);
            if(emission+dist/soundSpeed<t)low=emission;else high=emission;
        }
        double attenuation=1./(1.+pow(dist/1850.,.806));
        double atm=exp(-mx(0.,alt)*.000068)*smooth(82000.,23000.,alt);
        double emissionAlt=path(emission).p.len()-R;
        double source=exp(-mx(0.,emissionAlt)*.000042)*smooth(83000.,19000.,emissionAlt);
        // At a supersonic chase camera the observer is embedded in the
        // near-field shock layer. Far-field ground observers hear retarded sound.
        if(mode!=GROUND&&distance<3100.&&dist>distance*3.&&(id==FOLLOW||t<release[id])){
            dist=distance;emission=t-mn(.8,distance/343.);
            source=exp(-mx(0.,s.traj.p.len()-R)*.000032);
            attenuation=1./(1.+pow(dist/1850.,.806));
        }
        V point=path(emission).p;
        double drive=throttle(emission).power();
        double boomAge=-10.,boomLevel=0.;
        bool fixed=mode==FLYBY&&c.preset>=4.;
        if(fixed&&c.passTime>60.&&c.passTime<160.&&id==FOLLOW){
            // Local straight-line approximation at closest approach. The
            // observer hears the bow shock when the expanding cone reaches
            // the station. At a fixed ground lens we keep the full delayed path.
            auto q=stack(c.passTime);
            V from=q*(Y*110.7)-eye,v=velocity(c.passTime);
            double speed=v.len(),axial=from.dot(v.unit());
            double transverse=root(mx(.0,from.len2()-axial*axial));
            double mach=airMach(c.passTime);
            double arrive=(transverse*root(mx(0.,sq(mach)-1.))-axial)/mx(1.,speed);
            boomAge=t-c.passTime-arrive;
            double m=smooth(1.,1.216,mach);
            boomLevel=m*exp(-alt/29300.)/(1.+transverse*.00247);
            drive*=lerp(1.,smooth(-.013,.196,boomAge),m);
        }
        double splashAge=-10.,splashLevel=0.;
        double rumble=drive*attenuation*atm*source;
        double slipstream=mode==GROUND?.13:.12+(fixed?.14:.424)*smooth(10.,65.,t);
        if(seaTarget(id)&&t>release[id]){
            V site=loose[id].water(loose[id].impact).p;
            double range=(eye-site).len();
            splashAge=t-loose[id].impact-range/343.;
            double power=id==FIRST?1.12:id==SECOND?.981:.417;
            splashLevel=power*atm/(1.+range/461.);
            // A camera chasing wreckage hears the local rush of air. Do
            // not transplant the active vehicle's near field to its position.
            if(mode!=GROUND&&distance<3100.){
                rumble=0.;drive=0.;source=0.;
                point=site;
            }
            double close=1./(1.+distance/516.);
            slipstream=.193+.81*close*smooth(35.,293.,s.speed(id).len())*smooth(.76,-.065,splashAge);
        }
        double bearing=(point-eye).unit().dot(right);
        audio={emission,dist,drive,rumble,slipstream*atm,atm*source,bearing,
               boomAge,boomLevel,splashAge,splashLevel};
    }
};
} // namespace Flight
