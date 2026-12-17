// Native numerical regression suite. No graphics or test framework required.
#include "../engine/camera.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <initializer_list>
using namespace Flight;
static int checks=0;
static void check(bool good,const char *msg,double t=0,double observed=0){
    ++checks;
    if(!good){
        std::fprintf(stderr,"Check failed at MET %.9fs: %s (observed %.12g)\n",t,msg,observed);
        std::exit(1);
    }
}
static void near(double a,double b,double tolerance,const char* msg,double t){
    check(std::isfinite(a)&&mag(a-b)<=tolerance,msg,t,a);
}
static void unitFrame(Basis a,double t){
    near(a.x.len2(),1,1e-8,"x length",t);
    near(a.y.len2(),1,1e-8,"y length",t);
    near(a.z.len2(),1,1e-8,"z length",t);
    near((a.x.cross(a.y)-a.z).len(),0,1e-8,"right-handed frame",t);
}
static V spaceVelocity(double t){
    return toECI(velocity(t)+northAxis.cross(path(t).p)*omega,t);
}
static void guidance(){
    for(double h=50.;h<=191000.;h+=50.){
        double t=ascentCrossing(h);
        auto q=path(t);
        near(reportedHeight(q.p,q.range,t),h,1.e-5,"ascent crossing",t);
    }
    struct Observation{double t,h,space,climb;};
    Observation events[]={{66.3,7800,0,0},{83.,13600,0,0},{135.2,44000,1979.,772.},
        {icSep,66700,2773.9,904.},{460.62,180200,5707.5,89.36},{iiSep,187400,6918.8,73.8},
        {orbit,191100,7793.1,1.63},{tliOff,320900,10841.,1305.},{tli,334400,10834.31,1389.21}};
    for(auto [t,h,speed,climb]:events){
        auto q=path(t);
        double altitude=reportedHeight(q.p,q.range,t);
        near(altitude,h,60.,"reported altitude",t);
        if(speed){
            near(spaceVelocity(t).len(),speed,.77,"space-fixed velocity",t);
            near(velocity(t).dot(q.up),climb,.68,"radial velocity",t);
        }
    }
    for(auto e:{T0,icSep,iiSep,orbit,restart,burnEnd,tli,hold,separate,dock,extract}){
        auto l=spaceVelocity(e-.0003),r=spaceVelocity(e+.0003);
        near((r-l).len(),0.,.032,"state handoff",e);
    }
    double peak=0;
    for(double t=.6;t<orbit;t+=.03125){
        const double step=.002;
        V acceleration=(spaceVelocity(t+step)-spaceVelocity(t-step))/(step*2.);
        V r=toECI(path(t).p,t);
        double g=(acceleration+r.unit()*(mu/r.len2())).len()/9.80665;
        check(g<3.96,"unexpected acceleration spike",t,g);
        if(t<162.3)peak=mx(g,peak);
        if(t>3&&t<161.63)
            check(velocity(t+.01).len()>=velocity(t).len(),"boost speed reversed",t);
        near(g,properG(t),.096,"reported force vs motion",t);
        unitFrame(stack(t).r,t);
    }
    near(peak,3.94,.024,"peak longitudinal acceleration",161.7);
    near(properG(460.7),1.82,.012,"S-II peak g",460.7);
    near(properG(699.41),.69,.01,"S-IVB peak g",699.41);
    near(properG(tliOff),1.45,.02,"TLI peak g",tliOff);
    auto E=[](double t){return .5*spaceVelocity(t).len2()-mu/path(t).p.len();};
    double ref=E(tli);
    for(double t=tli+.5;t<=end;t+=13.264){
        near(E(t),ref,.21,"specific energy of transfer coast",t);
        unitFrame(stack(t).r,t);
    }
    constexpr double sicLoad=1499479.+646319.;
    near(sicLoad*propellant(-6.4),sicLoad,.01,"start mass",-6.4);
    near(sicLoad*propellant(.3),1468594.+637830.,.01,"holddown release mass",.3);
    near(sicLoad*propellant(135.2),216633.+99059.,.01,"CECO residual",135.2);
    near(sicLoad*propellant(icOff),18041.+13954.,.01,"OECO residual",icOff);
    near(sicLoad*propellant(icSep-1.e-6),15651.+12705.,.01,"S-IC residual",icSep);
    for(int id:{FIRST,SECOND,THIRD}){
        double from=id==1?minTime:id==2?icSep:iiSep,until=id==1?icSep:id==2?iiSep:separate;
        double p=1.;
        for(double t=from;t<until;t+=.75){
            double next=propellant(t);
            check(next>=0.&&next<=p,"propellant increases within the same stage",t,next);
            p=next;
        }
    }
}
static void hardware(){
    Scene s;
    for(int id=1;id<COUNT;id++){
        if(!movesIndependently(id))continue;
        auto &b=loose[id];
        double zero=b.time;
        double eps=1.e-8;
        s.sample(zero-eps);V a=s.body[id]*(Y*pivot[id]);
        s.sample(zero);V p=s.body[id]*(Y*pivot[id]);
        near((a-p).len(),0.,.0002,"disconnect positional continuity",zero);
        double until=mn(b.impact,end);
        check(b.time+b.elapsed(b.last)>=until-1.e-7,"no cached trajectory truncation",until);
        check(b.last<FreeBody::capacity,"trajectory storage",until);
        for(double time=zero;time<until;time+=.941){
            Pose q=b.pose(time);
            unitFrame(q.r,time);
            check(q.p.len()>R-160.,"invalid debris position",time,q.p.len());
        }
        if(id==FIRST||id==SECOND){
            double target=id==FIRST?543.7:1213.7;
            double wanted=id==FIRST?661400.:4392500.;
            V v=toECEF(b.sample(b.impact).p,b.impact);
            near(b.impact,target,.025,"stage impact time",zero);
            near(R*acos(v.unit().y),wanted,34.,"stage impact distance",zero);
            near(v.len(),R,.25,"ocean surface",b.impact);
            check(subject(id,b.impact-.1)==id,"stage trackable before impact",b.impact-.1);
        }
    }
    for(int i=PETAL0;i<=PETAL3;++i){
        for(double u=0;u<openDuration;u+=.125){
            s.sample(separate+u);
            near((s.body[i]*hinge(i)-s.body[0]*hinge(i)).len(),0.,1e-6,"fixed hinge",s.t);
        }
        s.sample(end);
        check((s.body[i]*hinge(i)-s.body[0]*hinge(i)).len()>8000.,"adapter drift",s.t);
    }
    s.sample(icSep+3.);
    check((s.body[FIRST]*(Y*42)-s.body[SECOND]*(Y*42)).len()>25,"S-IC clearance",s.t);
    s.sample(iiSep+4.);
    check((s.body[SECOND]*(Y*70)-s.body[THIRD]*(Y*70)).len()>22,"S-II clearance",s.t);
    s.sample(end);
    check((s.body[THIRD].p-s.body[EAGLE].p).len()>35.,"extraction clearance",s.t);
    // Repeat after widely separated, shuffled timestamps.
    for(double time:{-37.,3.,icSep+.63,iiSep+3.,tli,separate+2.6,separate+155.,dock,extract+60.,end}){
        Scene a;a.sample(time);
        s.sample(end-time*.2);s.sample(198.2);s.sample(time);
        for(int k=0;k<COUNT;k++){
            near((s.body[k].p-a.body[k].p).len(),0.,0.,"deterministic position",time);
            near((s.body[k].r.y-a.body[k].r.y).len(),0.,0.,"deterministic rotation",time);
        }
    }
}
static void rendezvous(){
    using namespace Rendezvous;
    // Launch REFSMMAT and the TLI PAD readback, GET 001:45:23.
    Basis front=platformFrame(162.058,90.,0.);
    near((front.x-X).len()+(front.y-Y).len(),0.,1.e-10,"pad roll and pitch reference",0.);
    Basis burn=platformFrame(179.,71.,1.);
    Basis orbitPose=toECI(attitude(path(restart),restart),restart);
    check(orbitPose.y.dot(burn.y)>cos(1.4*rad),"TLI pointing",restart);
    check(Slew::residual<2.*rad,"integrated TD&E attitude correction",hold,Slew::residual/rad);
    for(double t=approachAttitude-.015;t<hold+.01;t+=.12){
        Basis b=toECI(attitude(path(t),t),t);
        Basis c=toECI(attitude(path(t+.01),t+.01),t+.01);
        unitFrame(b,t);
        double rate=root(((b.x-c.x).len2()+(b.y-c.y).len2()+(b.z-c.z).len2())*.5)*100./rad;
        check(rate<1.36,"bounded attitude rate during TD&E",t,rate);
    }
    for(double t:{separate,extract}){
        Scene scene;scene.sample(t);
        Basis expected=t==separate?platformFrame(357.,107.,41.):platformFrame(301.,287.,319.);
        Basis got=toECI(scene.body[COLUMBIA].r,t);
        near((got.x-expected.x).len()+(got.y-expected.y).len(),0.,1.e-9,"TLI PAD gimbals",t);
        near(asin(scene.sun.dot(scene.body[EAGLE].r.y))/rad,21.,.21,"solar elevation above dock",t);
    }
    State s=relative[count];
    near((s.p-Y*contact-approachAxis*miss).len(),0.,.00001,"four-inch approach error",dock);
    near((sample(dock-.00001).p-sample(dock).p).len(),0.,.00001,"capture position continuity",dock);
    near((sample(dock-.00001).v-sample(dock).v).len(),0.,.00001,"capture rate continuity",dock);
    for(double t=dock-5.;t<dock+10.5;t+=.0137){
        auto a=sample(t);
        V rate=(sample(t+.0001).p-sample(t-.0001).p)*5000.;
        near((a.v-rate).len(),0.,.00001,"approach derivative",t);
        check(a.p.y>=contact-seating-1.e-9,"docking ring overlap",t,a.p.y);
    }
    near((s.v-closing).len(),0.,.00001,"docking speed",dock);
    near(sample(separate+7.1).v.y,.21336,.001,"separation delta-v",separate+7.1);
    double maxY=0;
    for(int i=0;i<=count;i++)maxY=mx(maxY,relative[i].p.y-pivot[COLUMBIA]);
    check(maxY>=30.48&&maxY<38.,"turnaround distance",separate,maxY);
    for(double t=dock;t<end;t+=.713){
        Scene world;world.sample(t);
        V a=world.body[COLUMBIA]*(Y*CMport),b=world.body[EAGLE]*(Y*LMport);
        near((a-b).len(),0.,t<dock+settle+stroke?root(sq(seating)+sq(clearance))+1.e-6:1.e-7,"hard dock",t);
        near(world.body[COLUMBIA].r.y.dot(world.body[EAGLE].r.y),-1.,1.e-10,"docking axes",t);
    }
}
static void cameras(){
    Scene s;Camera camera{};
    Control c{};c.zoom=1;c.aspect=1.6;c.height=960;c.width=1536;c.tracking=1;c.watchDeparture=1;
    s.sample(0.);c.mode=GROUND;c.preset=2;
    camera.optics(c,s);
    near(-camera.audio.emission,16.51,.12,"press site sound delay",0);
    near(camera.audio.rumble,0.,1.e-8,"no premature roar",0);
    s.sample(550.);camera.optics(c,s);
    check(camera.hidden,"solid Earth occlusion",s.t);
    for(int mode=0;mode<=2;mode++)for(int preset=0;preset<(mode==GROUND?8:7);preset++)
    for(double met:{-20.,2.,13.,83.,164.,170.,199.,552.,709.,5612.,restart,10200.,separate,dock,extract,end}){
        s.sample(met);c.mode=mode;c.preset=preset;c.passTime=met;c.zoom=1.;
        for(int id=0;id<=7;id++){
            c.focus=id;
            camera.optics(c,s);
            unitFrame({camera.right,camera.up,-camera.dir},met);
            check(camera.alt>1.4&&camera.halfTan>0.&&camera.nearZ>0.,"camera safety",met);
            if(camera.alt>83000.)near(camera.audio.rumble+camera.audio.wind,0.,1.e-9,"vacuum",met);
        }
    }
    c.mode=ORBIT;c.focus=0;s.sample(-20);
    for(double zoom:{.004,.02,.5,5.,100.,2000.,30000.,150000.}){
        c.zoom=zoom;
        for(int j=0;j<23;j++){
            c.azimuth=j*TAU/23.;
            c.elevation=1.4*sin(j*TAU/23.);
            camera.optics(c,s);
            check(camera.alt>=1.49,"dolly underground",s.t,camera.alt);
            if(zoom<=.02)check((camera.eye-pad-Y*54.95).len()>5.2,"inside S-II",s.t);
        }
    }
}
static void astronomy(){
    V start=sunAt(-60.,pad);
    near(asin(start.y)/rad,36.241020532,.00006,"JPL solar elevation",-60.);
    near(atan2(start.x,-start.z)/rad,83.439721560,.00006,"JPL solar azimuth",-60.);
    for(double met:{-60.,0.,404.,2423.,3701.,12152.,15540.,15543.}){
        auto sky=skyAt(met);
        V dir=(toECEF(sky.moon,met)-pad*.001).unit();
        if(met==-60.){
            near(asin(dir.y)/rad,14.541981327,.00006,"JPL lunar elevation",met);
            near(atan2(dir.x,-dir.z)/rad,76.266269867,.00006,"JPL lunar azimuth",met);
        }
        near(sky.pole.dot(sky.meridian),0.,1.e-7,"lunar reference frame",met);
        near(sky.solar.len2(),1.,1.e-9,"solar direction",met);
        check(sky.moon.len()>390000.&&sky.moon.len()<410000.,"lunar distance",met);
    }
    int contacts=0;double last=1.;
    for(double met=-60.;met<=end;met+=.25){
        V p=path(met).p;
        V a=grazingSun(p,sunAt(met,p));
        check(a.x>=0&&a.y>=0&&a.z>=0&&a.x<=1&&a.y<=1&&a.z<=1,"disc transmission",met);
        double v=a.dot({.2126,.7152,.0722});
        if((v>.5)!=(last>.5))contacts++;
        check(mag(last-v)<.048,"solar irradiance continuity",met,mag(last-v));
        last=v;
    }
    check(contacts==4,"two eclipses before TLI cutoff",end,contacts);
}
int main(){
    initBodies();
    astronomy();guidance();hardware();rendezvous();cameras();
    printf("Passed %d checks for astronomy, motion, staging, docking, cameras, sound and replay.\n",checks);
}
