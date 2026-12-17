#pragma once
namespace Mesh {
// Four 31-inch S-band reflectors and the folding boom. The hinge is built
// in CSM coordinates. The bearings and time to deploy are reconstructions.
constexpr double boomAz=-2.686,boomLength=1.465;
inline V antennaPivot(){return polar(boomAz,1.512,94.006);}
inline Pose boomPose(Pose cm,double t){
    double angle=.5*PI*smooth(separate+3.09,separate+8.73,t);
    return cm.then(antennaPivot(),Basis::around(Y,-boomAz)*Basis::around(Z,angle));
}
inline Pose arrayPose(Pose boom,double t){
    V q=boom*(-Y*boomLength),v=boom.r.inverse(-q.unit());
    V axis=X.cross(v);
    double theta=acos(clamp(v.x,-1.,1.))*smooth(separate+8.62,separate+15.45,t);
    return {q,boom.r*Basis::around(axis.len2()<1.e-9?Z:axis.unit(),theta)};
}
inline void antennaArm(){
    tube(Z*.116,Z*(-.116),.089,zinc,14,true);
    V q=-Y*boomLength;
    tube({},q,.047,tin,10,true);
    tube(-Y*.058,q*.316,.071,anodized,10,true);
    tube(q,q+Y*.164,.074,black,12,true);
    if(detail){
        for(int i=-1;i<=1;i+=2){
            V side=Z*(i*.044);
            tube(side*1.63,q+side,.021,steel,6);
            cable(side*1.63,q+side,X*.085,.011,i<0?brass:silver,10);
            tube(side*1.89,q*.237+side,.024,satin);
        }
        for(int k=0;k<5;k++)torus(q*(.151*k+.214),.066,.012,amber,12,4);
    }
}
inline void highGain(){
    V joint=-X*.064;
    tube(joint,-X*.166,.121,anodized,12,true);
    V pivot=joint-X*.043;
    for(int i=-1;i<=1;i+=2){
        tube(pivot+Y*(i*.432)+Z*.47,pivot+Y*(i*.432)-Z*.47,.027,trim);
        tube(pivot+Z*(i*.432)+Y*.47,pivot+Z*(i*.432)-Y*.47,.026,trim);
        for(int j=-1;j<=1;j+=2){
            V center=Y*(.416*i)+Z*(.416*j);
            tube(pivot-X*.018,center-X*.071,.037,iron,8);
            dish(center,X,.3937,Material(0x777469,GRAPHITE),tin,.337);
            if(detail)cable(center-X*.094,pivot,X*(-.042)+Z*(j*.045),.012,amber);
        }
    }
    obb(X*.068,X*.108,Y*.136,Z*.136,cinder);
    obb(X*.183,X*.018,Y*.129,Z*.129,foil);
    box(X*.208,{.016,.191,.191},pin);
}
// Probe carriage rides in the CM docking tunnel. At capture the probe
// stays in the drogue as the two docking flanges close the remaining gap.
inline Pose probePose(Pose cm,double t){
    double retract=.595*smooth(escape+.28,escape,t);
    if(t>dock-2.){
        auto separation=Rendezvous::sample(t).p;
        if(t>=dock)retract+=Rendezvous::contact-separation.y;
        // The head is centred by the throat before it can engage. Rotate
        // the joint and extend the carriage by the lost axial projection.
        double centre=smooth(.035,.0,separation.y-Rendezvous::contact);
        V radial=separation-Y*separation.y;
        if(centre>0.&&radial.len2()>1.e-17){
            V offset=Rendezvous::rotation(t).inverse(-radial)*centre;
            double advance=root(sq(probeReach)-offset.len2());
            Basis gimbal=Basis::around(Y.cross(offset).unit(),atan2(offset.len(),advance));
            return cm.then(Y*(probeBase-retract+probeReach-advance),gimbal);
        }
    }
    return cm.then(Y*(probeBase-retract));
}
inline void captureProbe(){
    cylinder(-.281,.319,.062,steel,16);
    cylinder(.247,.418,.095,silver,20);
    cylinder(.408,.576,.063,carbon,18);
    cylinder(.526,.687,.05,silver,20);
    torus(Y*.543,.064,.011,steel,20,5);
    torus(Y*.617,.052,.0057,black,20,5);
    cylinder(.646,.691,.067,iron,18);
    frustum(.687,probeReach,.065,.033,tin,24);
    cap(probeReach,.033,0,tin,24);
    if(detail)for(int i=0;i<3;i++){
        double a=i*TAU/3.;
        rbox(a,.061,.692,.01,.042,.017,bronze);
        tube(polar(a,.045,.629),polar(a,.061,.661),.01,iron);
    }
    for(int i=0;i<3;i++){
        V d=polar(i*TAU/3),out=d.cross(Y);
        V f=d*.368-Y*.027,g=d*.078+Y*.321;
        tube(f,g,.024,zinc,8);
        tube(f,mix(f,g,.432),.034,iron,8);
        tube(d*.051+Y*.162,f,.017,silver);
        tube(d*.048+Y*.439,d*.098+Y*.501,.023,brass);
        if(detail){
            tube(g-out*.042,g+out*.042,.024,bronze,8,true);
            tube(f-out*.052,f+out*.052,.021,tin,8,true);
            cable(d*.124-Y*.071,g,d*.093,.009,carbon);
        }
    }
}
inline void tunnel(){
    cylinder(101.241,101.502,.483,anodized,48,{},false);
    frustum(101.22,101.548,.39,.428,pin,48,0,TAU,true);
    cap(101.24,.39,.077,iron,48);
    cap(101.533,.517,.393,silver,48);
    torus(Y*101.571,.469,.046,tin,48,8);
    torus(Y*101.599,.463,.026,pin,48,6);
    torus(Y*101.612,.509,.023,satin,48,6);
    for(int i=0;i<12;i++){
        double a=i*TAU/12.;
        rbox(a,.475,101.423,.091,.142,.088,i%3?zinc:silver);
        if(detail){
            rbox(a,.537,101.473,.064,.088,.068,iron);
            tube(polar(a,.435,101.564),polar(a,.486,101.541),.018,brass,8,true);
            tube(polar(a,.393,101.509),polar(a,.314,101.332),.021,steel,6);
        }
    }
    boltRing(Y*101.536,Y,.496,.011,36);
}

inline void serviceBay(){
    // Six radial equipment sectors with two bands of white radiator panels.
    const double r=sm;
    frustum(94.04,97.947,r,r,Material(0xced0ce,ALUMINUM));
    cap(94.043,r,0,carbon,0,true);
    cylinder(93.827,94.044,.695,blackWrap,32);
    for(int i=0;i<6;i++){
        double a=i*PI/3.-.192;
        tube(polar(a,r,94.09),polar(a,r,97.956),.021,tin);
        if(i!=3){
            frustum(94.33,95.291,r+.026,r+.026,ivory.as(RADIATOR),segments/5,a+.062,.907);
            for(int k=0;k<=4;k++){
                double b=a+.062+k*.22675;
                tube(polar(b,r+.032,94.329),polar(b,r+.032,95.294),.012,satin,6);
            }
        }
        frustum(97.466,97.946,r+.027,r+.027,ivory.as(RADIATOR),segments/6,a+.053,.922);
        V d=polar(a);
        tube(d*.702+Y*94.,d*1.87+Y*94.,.036,iron);
        if(detail){
            for(int k=0;k<6;k++){
                double b=a+.133*k+.123;
                rbox(b,r+.032,97.72,.024,.412,.143,k%2?mylar:tin);
                rbox(b,r+.048,97.72,.013,.276,.076,k==2?red:anodized);
                if(i!=3)rbox(b,r+.043,95.283,.059,.064,.034,tin);
            }
            for(int j=0;j<12;j++)rbox(a+.035,r+.012,95.39+j*.165,.027,.025,.023,iron);
            rbox(a+.972,r+.029,96.23,.039,1.484,.022,trim);
            rbox(a+.113,r+.029,95.517,.039,.146,.122,anodized);
            rbox(a+.113,r+.058,95.551,.025,.041,.046,copper);
            if(i%2)fitting(a+.807,r,95.607,.118,steel);
            V p=polar(a,.709,93.956),q=polar(a,1.76,93.977);
            tube(p,q,.052,zinc);
            tube(q,polar(a+.54,.888,93.978),.031,anodized);
            cable(p,q,-Y*.115,.021,copper,8);
            cable(p,polar(a-.72,1.39,93.973),-Y*.069,.022,mylar,7);
            V b=polar(a+.516,1.237,94.022);
            tube(b,b-Y*.117,.163,iron,14,true);
            torus(b-Y*.122,.129,.016,zinc,14,5);
        }
    }
    for(int i=0;i<4;i++){
        double a=i*PI/2+.34;
        V d=polar(a);
        frustum(95.91,97.452,r+.017,r+.017,tin,segments/10,a-.173,.346);
        for(int j=-1;j<=1;j+=2){
            frustum(95.896,97.459,r+.029,r+.029,satin,2,a+.173*j-.011,.022);
            frustum(j>0?97.429:95.891,j>0?97.464:95.925,r+.03,r+.03,satin,segments/10,a-.183,.366);
        }
        V pod=polar(a,2.066,96.984);
        quadThruster(pod,a,.819);
        if(detail){
            rbox(a,r+.053,96.939,.133,.833,.462,tin);
            rbox(a,r+.091,96.688,.062,.084,.11,red);
            for(int j=-1;j<=1;j+=2){
                V edge=d.cross(Y)*(.118*j);
                tube(pod+edge-Y*.147,pod+edge+d*.163-Y*.147,.019,brass,8,true);
                tube(pod+edge+Y*.147,pod+edge+d*.163+Y*.147,.019,brass,8,true);
            }
            rbox(a+.222,r+.021,96.593,.037,.194,.027,carbon);
            decal(a-.251,96.656,r+.027,.249,.076,WARNING);
        }
    }
    // National markings follow KSC mating still S69-32370.
    for(int i=0;i<2;i++){
        double a=-2.014+i*PI;
        decal(a,96.973,r+.022,.741,.395,FLAG);
        decal(a,97.294,r+.031,1.123,.18,NAME);
        if(detail){
            rbox(a,r+.012,96.09,.027,.441,.049,red);
            decal(a,95.618,r+.015,.223,.074,CAUTION);
        }
    }
    band(94.114,r,.126,.044,anodized);
    band(94.301,r,.052,.031,steel);
    band(95.331,r,.036,.042,satin);
    band(97.432,r,.059,.039,ivory);
    band(97.964,r,.072,.033,carbon);
    tube(antennaPivot()+Y*.053,antennaPivot()-Y*.038,.114,steel,12,true);
    bell(Y*91.491,1.256,2.31,2);
    if(detail){
        boltRing(Y*94.037,-Y,1.811,.019,32);
        for(int j=0;j<6;j++){
            V d=polar(j*PI/3.);
            tube(d*.722+Y*92.86,d*.511+Y*93.811,.052,iron);
            tube(d*.617+Y*93.331,d*.782+Y*93.997,.034,steel);
        }
    }
}

inline double cmRadius(double y){return 1.958-(y-97.96)*.457534;}
inline void conePanel(double a,double low,double high,double bottom,double top,double gap,Material m){
    int n=detail?10:4;
    for(int i=0;i<=n;i++){
        double u=double(i)/n-.5;
        double lo=cmRadius(low),hi=cmRadius(high);
        V d=polar(a+bottom*u/lo),e=polar(a+top*u/hi);
        int k=vert(d*(lo+gap)+Y*low,(d+Y*.45753).unit(),m,u+.5,1.);
        vert(e*(hi+gap)+Y*high,(e+Y*.45753).unit(),m,u+.5,0.);
        if(i)quad(k-2,k-1,k+1,k);
    }
}
#include "cabin.hpp"
inline void commandModule(){
    Cabin::shell();
    frustum(101.12,101.262,.538,.497,steel);
    cap(101.259,.504,.419,iron,40);
    band(98.018,1.923,.09,.046,black);
    band(98.091,1.899,.046,.048,steel);
    for(int j=0;j<3;j++){
        double y=j==0?98.64:j==1?100.326:100.846;
        frustum(y,y+.016,cmRadius(y)+.008,cmRadius(y+.016)+.008,pin);
        frustum(y+.016,y+.031,cmRadius(y+.016)+.007,cmRadius(y+.031)+.007,silver);
    }
    constexpr double hatch=Cabin::hatch;
    for(int i=0;i<6;i++){
        double a=hatch+i*TAU/6.;
        double y=98.323;
        conePanel(a,y-.143,y+.151,.529,.51,.017,satin);
        conePanel(a,y-.122,y+.109,.482,.452,.023,iron);
        for(int j=-1;j<=1;j+=2){
            double b=a+.067*j;
            V p=polar(b,cmRadius(y)+.026,y);
            V normal=polar(b,1.,.45753).unit();
            tube(p,p+normal*.008,.076,pin,14,true);
            torus(p+normal*.009,.081,.009,tin,14,4,normal);
        }
        if(detail){
            conePanel(a+.326,98.171,98.541,.405,.385,.013,tin);
            conePanel(a+.326,98.2,98.516,.383,.365,.019,anodized);
            if(i)conePanel(a+.019,98.848,99.201,.436,.399,.009,i%2?zinc:anodized);
            conePanel(a+.128,100.543,100.852,.127,.124,.017,tin);
            V p=polar(a+.128,cmRadius(100.732)+.023,100.732);
            tube(p,p+polar(a+.128,.007,.004),.031,iron,8,true);
        }
    }
    if(detail){
        for(int i=0;i<8;i++)conePanel(i*PI*.25+.02,98.13,98.604,.031,.024,.013,khaki);
        // CM to SM umbilical fairing, flared toward the CM.
        double a=hatch+PI;
        rbox(a,1.973,97.681,.12,.49,.531,anodized);
        V start=polar(a,2.016,97.92),finish=polar(a,cmRadius(98.663)+.031,98.663);
        beam(start,finish,.412,.08,tin,polar(a));
        for(int j=-1;j<=1;j+=2){
            V u=polar(a).cross(Y)*(.207*j);
            tube(start+u,finish+u,.018,steel);
        }
    }
    tunnel();
}
inline void spacecraft(){serviceBay();commandModule();}
} // namespace Mesh
