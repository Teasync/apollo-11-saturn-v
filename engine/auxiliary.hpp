#pragma once
#include "vehicle.hpp"

// Time, transform and drive for the small engines are shared by the
// near-field light calculation and the resolved volumetric jets.
namespace Flight::Auxiliary {
struct Stream {
    V exit,dir;
    double r,length,angle,drive;
    int material;
};
struct Annulus {V center,axis; double radius,watts;};
struct System {
    Stream jets[24];
    Annulus light[3];
    V quad[4];
    double drive[4];
    int count;
    void stream(Pose a,V mouth,V axis,double radius,double extent,double slope,double power,int kind=4){
        if(power<=.001)return;
        jets[count++]={a*mouth,(a.r*axis).unit(),radius,extent*(.38+.62*power),slope,power,kind};
    }
    void ring(int id,Pose a,double y,double r,double power){
        light[id]={a*(Y*y),a.r.y,r,power};
    }
    void sample(Scene const& s){
        count=0;
        double t=s.t;
        for(auto &f:light)f={};
        for(int i=0;i<4;i++){drive[i]=0.;quad[i]={};}
        auto joint=[&](double start,double y,double r,double brightness){
            double dt=t-start;
            if(dt>=0.&&dt<.18)ring(0,s.body[0],y,r,brightness*exp(-dt*28.));
        };
        joint(icSep,42.03,5.16,12.6);
        joint(skirt,47.55,5.14,6.53);
        joint(escape,98.01,2.1,2.14);
        joint(iiSep,72.28,3.43,8.3);
        joint(separate,94.04,2.03,1.7);
        if(t>=162.1&&t<166.56){
            // AS-506 table 2-2. S-II ullage ignition precedes staging.
            double a=pulse(icSep,icSep+.038,icSep+.423,icSep+.569,t);
            double b=pulse(162.1,162.183,166.01,166.39,t);
            Pose first=s.hardware(FIRST),skirt=s.hardware(RING);
            ring(1,first,8.92,6.97,a*48.);
            ring(2,skirt,41.1,5.99,b*19.);
            for(int k=0;k<4;k++){
                double az=k*PI*.5;
                for(int j=-1;j<=1;j+=2){
                    V side=polar(az).cross(Y)*j;
                    stream(first,polar(az,6.014,6.95)+side*.562,
                           Y+polar(az)*.242+side*.093,.213,20.1,.429,a);
                }
                stream(skirt,polar(az+.574,Mesh::hull+.312,42.16),
                       polar(az+.574,.176,-1.),.149,15.71,.448,b);
            }
        }
        if(t>=548.9&&t<553.17){
            double a=pulse(iiSep,iiSep+.043,iiSep+1.36,iiSep+1.56,t);
            double b=pulse(548.9,549.01,552.64,553.01,t);
            Pose second=s.hardware(SECOND),third=s.body[THIRD];
            ring(1,second,71.22,5.36,a*33.);
            ring(2,third,71.42,3.961,b*5.7);
            for(int k=0;k<4;k++){
                double az=k*PI*.5+.12;
                stream(second,polar(az,4.913,69.537),polar(az,.167,1.),.156,16.9,.476,a);
            }
            for(int k=0;k<2;k++){
                double az=k*PI+.96+PI*.5;
                stream(third,polar(az,3.47,72.18),polar(az,.318,-1.),.109,9.85,.421,b);
            }
        }
        if(t>=escape&&t<escape+1.11){
            double a=pulse(escape,escape+.046,escape+.814,escape+1.02,t);
            ring(1,s.body[TOWER],107.7,.892,a*14.82);
            for(int i=0;i<2;i++){
                double az=i*PI-.27;
                stream(s.body[TOWER],polar(az,.571,108.18),polar(az,i?.385:.32,-1.),
                       .128,11.38,.367,a*(i?1.:.78));
            }
        }
        if(t>=699.8&&t<9851.42)for(int i=0;i<2;i++){
            double u=t-.1*i;
            double a=pulse(699.8,699.842,786.5,786.54,u)+pulse(9774.5,9774.55,9851.2,9851.23,u);
            stream(s.body[THIRD],polar(.96+i*PI,3.452,72.23),-Y,.095,2.86,.593,.4*a,5);
        }
        if(t>=separate&&t<dock)rcs(s);
    }
    void rcs(Scene const& s){
        // Resolve the relative translation command and the reconstructed
        // pitch/roll start and stop torques onto the four SM quads.
        using namespace Rendezvous;
        double t=s.t,u=t-separate;
        Basis rot=rotation(t);
        double forceY=rot.inverse(force(u)).y;
        double translate=clamp(forceY/.012,-1.,1.);
        auto tap=[&](double a,double b){return pulse(a,a+.07,b-.07,b,u);};
        auto turn=[&](double a,double b,double r){return tap(a,a+r)-tap(b-r,b);};
        double pitch=turn(20.,26.,1.8)+turn(36.,44.,1.7)+turn(52.,59.,1.9)+turn(66.,154.,6.);
        double roll=-turn(54.,145.,9.);
        V axis=rot.inverse(Z)*pitch;
        Pose pose=s.body[COLUMBIA];
        for(int i=0;i<4;i++){
            double az=i*PI*.5+.34;
            V radial=polar(az),across=radial.cross(Y);
            V center=polar(az,2.066,96.984);
            double thrust=clamp(translate+axis.dot(across),-1.,1.);
            quad[i]=pose*center;
            auto fire=[&](V along,double amount){
                if(mag(amount)<.047)return;
                V orientation=along*(amount<0.?1.:-1.);
                V dir=(orientation+radial*.147).unit();
                V mouth=center+(orientation*.23+dir*.24)*.819;
                stream(pose,mouth,dir,.084,2.541,.69,mag(amount),5);
                drive[i]=mx(drive[i],mag(amount));
            };
            fire(Y,thrust);
            fire(across,-roll);
        }
    }
};
static System engines;
} // namespace Flight::Auxiliary
