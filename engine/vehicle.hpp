#pragma once
#include "boattail.hpp"
#include "upper_stage.hpp"

namespace Mesh {
constexpr double hull=5.029,upper=3.302,sm=1.957;
constexpr double f1Spacing=4.47, j2Spacing=2.64, j2base=44.27, ivbase=69.17;
constexpr int USA=0,UNITED=1,FLAG=2,SERIAL=3,MARK=4,CAUTION=5,NAME=6,SECOND_SERIAL=7,
    FIN=8,TOWER_NUM=9,PAD_NUM=10,LEVEL=11,LM_NAME=12,THIRD_SERIAL=13,WARNING=14,STAGE_NUM=15;
inline void seams(double a,double b,int runs,double r,Material c){
    if(!detail)return;
    for(int i=1;i<runs;i++){
        double k=lerp(a,b,double(i)/runs);
        frustum(k-.016,k+.014,r+.012,r+.012,c.dim(.67));
        if(detail>1) frustum(k+.014,k+.043,r+.014,r+.014,c);
    }
}
inline void rollPattern(double a,double b,double r0,double r1,Surface style=RIB,double offset=0.){
    for(int j=0;j<8;j++)frustum(a,b,r0,r1,(j%2?ivory:ink).as(style),
            segments/8,offset+(j-.5)*PI/4.,PI/4.);
}
inline void tankCap(double y,double r,bool up,Material c){
    ellipsoid(Y*y,{r,r*.234,r},c,segments,detail?12:5,up?0.:-PI*.5,up?PI*.5:0.);
    if(detail){
        double dir=up?1.:-1.;
        for(int j=1;j<=3;j++){
            double a=j*.4;
            torus(Y*(y+r*.234*sin(a)*dir),r*cos(a),.028,steel,segments,4);
        }
        cylinder(y+r*.234*dir-.09,y+r*.234*dir+.09,r*.19,steel,24);
        for(int i=0;i<12;i++){
            V d=polar(i*PI/6.);
            for(int k=0;k<5;k++){
                double a=.26*k,b=a+.26;
                tube(d*(r*cos(a))+Y*(y+dir*r*.234*sin(a)),d*(r*cos(b))+Y*(y+dir*r*.234*sin(b)),.036,c,5);
            }
        }
    }
}
inline void bell(V pos,double radius,double h,int type){ // 0 F-1, 2 SPS
    auto prev=base;
    base=prev.then(pos);
    int n=detail==2?48:detail==1?24:12;
    Material bellSkin(0x514744,NOZZLE);
    constexpr double hfrac[]={0,.08,.17,.28,.39,.54,.68,.79,.875,.96,1.};
    constexpr double rfrac[]={1,.973,.932,.874,.813,.707,.594,.484,.376,.269,.218};
    for(int i=0;i<10;){
        int j=i+(detail?1:2);
        double a=h*hfrac[i],b=h*hfrac[j],ra=radius*rfrac[i],rb=radius*rfrac[j];
        if(type!=0)frustum(a,b,ra,rb,bellSkin,n);
        frustum(a,b,ra-.035,rb-.035,Material(0x40322d,LINER),n,0,TAU,true,{},1-hfrac[i]*.85,1-hfrac[j]*.85);
        if(type!=0&&detail&&i%2==0)torus(Y*a,ra,.018*radius,steel,n,4);
        i=j;
    }
    cap(h,.221*radius,0,type==0?black.as(THROAT):black,n,true);
    if(type==0){insulatedBell(pos,radius,n);base=prev;return;}
    cap(0,radius,radius-.036,zinc,n,true);
    cylinder(h,h+.36*radius,radius*.28,carbon,n);
    if(detail==0){base=prev;return;}
    torus(Y*(h*.39),radius*.814,.055*radius,steel,n,6);
    torus(Y*(h*.74),radius*.539,.065*radius,silver,n,6);
    for(int j=0;j<(detail==2?32:12);j++){
        V d=polar(j*TAU/(detail==2?32.:12.));
        tube(d*radius,Y*(h*.28)+d*(.875*radius),.009*radius,zinc,4);
        if(detail>1)tube(Y*(h*.28)+d*(.875*radius),Y*(h*.54)+d*(.714*radius),.01*radius,trim,4);
    }
    for(int j=0;j<4;j++){
        V d=polar(.41+j*PI*.5);
        V p=d*(radius*.51)+Y*(h+.12*radius);
        tube(Y*(h*.55)+d*(radius*.705),p,.055*radius,silver,8);
        tube(p,Y*h+d*(radius*.21),.075*radius,copper);
        ellipsoid(p,white*(.127*radius),iron,10,4);
        if(detail==2) {
            torus(p,.14*radius,.03*radius,zinc,10,6,d);
            cable(p,p+Y*(.43*radius),d*(.26*radius),.052*radius,copper,5);
        }
    }
    base=prev;
}
inline void raceway(double a,double y0,double y1,double r,Material m,double width=.36){
    rbox(a,r+.04,(y0+y1)*.5,.145,y1-y0,width,m);
    rbox(a,r+.11,(y0+y1)*.5,.07,y1-y0-.17,width*.78,m);
    if(detail){
        for(double y=y0+.6;y<y1-.2;y+=1.8)rbox(a,r+.123,y,.092,.058,width*.98,trim);
        for(int j=0;j<2;j++)tube(polar(a,r+.05,j?y1:y0),polar(a,r+.18,j?y1-.25:y0+.25),width*.24,m,8);
    }
}
inline void fitting(double a,double r,double y,double size,Material m){
    V d=polar(a);
    rbox(a,r+.04,y,.13,size*1.24,size,m);
    if(detail){
        tube(d*(r+.10)+Y*y,d*(r+.17)+Y*y,size*.355,iron,16,true);
        tube(d*(r+.17)+Y*y,d*(r+.19)+Y*y,size*.264,trim,12,true);
        if(detail==2){
            for(int j=0;j<8;j++){
                V c=d*(r+.17)+Y*y+(Y*cos(j*PI/4)+d.cross(Y)*sin(j*PI/4))*size*.299;
                tube(c,c+d*.026,.016,trim,5,true);
            }
        }
    }
}
inline void fin(int i){
    auto prev=base;base=prev.then({},Basis::around(Y,-i*PI*.5));
    heatCurtain();
    // D-section fairing blending the outboard engine bay into the thrust skirt.
    int n=detail?22:9;
    for(int j=0;j<=n;j++){
        double a=(double(j)/n-.5)*PI;
        V d=polar(a);
        V normal=(d+Y*.213).unit();
        int k=vert({4.83+1.746*d.x,3.45,1.81*d.z},normal,ivory.dim(.78),a,3.45);
        vert({4.92+1.46*d.x,5.85,1.47*d.z},normal,ivory,a,5.85);
        vert({5.01+.136*d.x,11.77,.143*d.z},normal,ivory,a,11.77);
        if(j){quad(k-3,k-2,k+1,k);quad(k-2,k-1,k+2,k+1);}
    }
    V a{5.59,4.01,0},b{9.17,4.2,0},c{9.17,4.92,0},d{5.65,9.06,0};
    for(double side=-1;side<=1;side+=2){
        V x=Z*(side*.105),z=Z*(side*.029);
        face(a+x,b+z,c+z,d+x,trim);
        // In the launch frame, 0,1,2,3 are NE, SE, SW, NW.
        // Keep each letter right-reading from either face of the fin.
        int k=(4-i)%4;
        V p{7.326,5.074,side*.0761};
        V dx{.398*side,0.,-.00847},dy=Y*.436;
        double u=((k%2)+.5)*.125,v=.5+((k/2)+.5)*.125;
        face(p-dx+dy,p+dx+dy,p+dx-dy,p-dx-dy,ivory.as(DECAL),u-.061,v-.061,u+.061,v+.061);
        if(detail){
            V tip=Z*(side*.113);
            face(a+tip,{7.01,4.11,tip.z},{7.,6.94,tip.z},d+tip,silver.dim(.9));
            tube(b+z,c+z,.038,trim);
        }
    }
    face(b-Z*.03,b+Z*.03,c+Z*.03,c-Z*.03,steel);
    face(c-Z*.03,c+Z*.03,d+Z*.106,d-Z*.106,zinc);
    face(a-Z*.105,a+Z*.105,b+Z*.03,b-Z*.03,iron);
    if(detail){
        for(int j=-1;j<=1;j+=2){
            V lo{6.21,4.07,.79*j},hi{6.0,5.83,.79*j};
            tube(lo,hi,.15,steel,10,true);
            tube(lo-Y*.1,lo,.134,carbon,8,true);
            for(int l=0;l<5;l++)tube({6.16-l*.045,4.5+l*.34,.99*j},{6.37-l*.045,4.5+l*.34,.51*j},.023,zinc,4);
        }
        tube({6.62,3.52,0},{6.41,5.88,0},.022,seal);
    }
    base=prev;
}
inline void stageOne(){
    constexpr double r=hull;
    rollPattern(3.49,10.6,r,r,RIB);
    rollPattern(10.60,18.05,r,r,PAINT);
    frustum(18.05,24.28,r,r,ivory.as(RIB));
    frustum(24.28,38.64,r,r,frost);
    rollPattern(38.64,42.03,r,r,RIB);
    frustum(39.01,42.03,r-.105,r-.105,steel,0,0,TAU,true);
    cap(42.03,r,r-.118,trim);
    tankCap(39.24,r-.11,true,trim);
    baseShield(r,f1Spacing);
    // The horizontal tank seams continue through both roll-pattern colors in the paint shader.
    seams(24.28,38.64,5,r,frost);
    band(3.52,r,.15,.064,trim);
    band(10.60,r,.082,.041,seal);
    band(18.05,r,.11,.054,trim);
    band(24.28,r,.075,.052,ivory);
    band(38.65,r,.086,.043,trim);
    band(41.96,r,.105,.064,ivory);
    for(int i=0;i<4;i++){
        double a=i*PI/2+PI/4.;
        decal(a,14.05,r+.035,1.72,5.94,USA);
        decal(a,30.32,r+.044,3.56,1.893,FLAG);
        fin(i);
        bell(polar(i*PI/2,f1Spacing),1.858,2.64,0);
        if(detail){
            fitting(a+.157,r,5.78,.57,ink);
            fitting(a-.18,r,8.25,.33,trim);
            fitting(a-.133,r,41,.38,ivory);
            raceway(a+.366,6.99,41.61,r,ivory,.30);
            raceway(a+.32,5.38,23.86,r,steel,.094);
            decal(a,7.78,r+.034,1.09,.32,SERIAL);
            decal(a,39.76,r+.039,.81,.40,MARK);
            decal(a,21.25,r+.036,.71,.31,CAUTION);
            for(int j=0;j<4;j++)rbox(a+.21+j*.061,r+.052,40.6,.098,.76,.16,(j%2)?ink:ivory);
            for(int j=-1;j<=1;j+=2){
                double b=a+.22*j;
                for(int k=0;k<3;k++)rbox(b,r+.055,19.6+.32*k,.12,.135,.31,trim);
            }
            rbox(a,r+.114,4.09,.23,1.21,1.13,trim);
            rbox(a,r+.25,4.15,.106,.58,.94,iron);
            tube(polar(a,4.99,3.12),polar(a,4.99,4.63),.37,steel,10,true);
        }
    }
    bell({},1.858,2.64,0);
    if(detail==2){
        for(int i=0;i<76;i++){
            double a=i*TAU/76.;
            rbox(a,r+.055,3.71,.143,.145,.086,zinc);
            tube(polar(a,4.86,39.39),polar(a,4.86,42.01),.043,iron,4);
        }
    }
}

inline void interstage(){
    constexpr double r=hull;
    rollPattern(42.03,47.55,r,r,RIB);
    frustum(42.03,47.55,r-.091,r-.091,steel.as(METALRIB),0,0,TAU,true);
    cap(42.03,r+.032,r-.11,zinc,0,true);
    cap(47.55,r+.032,r-.11,zinc);
    band(42.12,r,.09,.049,ivory);
    band(47.42,r,.076,.06,trim);
    if(detail){
        for(int i=0;i<20;i++){
            double a=i*PI/10.+.247;
            rbox(a,r-.115,44.74,.128,5.37,.071,iron);
        }
        for(int i=0;i<4;i++){
            double a=i*PI/2.+.574;
            V lo=polar(a,r+.25,42.51);
            tube(lo,lo+Y*1.959,.178,ivory,12,true);
            tube(lo,lo-Y*.35+polar(a)*.062,.14,iron,9,true);
            for(int j=0;j<3;j++)rbox(a,r+.21,42.76+j*.775,.53,.09,.42,trim);
            ellipsoid(lo+Y*1.959,{.18,.362,.18},ivory,10,5);
            decal(a+.17,43.22,r+.036,.75,.42,STAGE_NUM);
        }
    }
}
inline void stageTwo(){
    constexpr double r=hull;
    rollPattern(47.55,49.62,r,r,RIB);
    frustum(49.62,52.27,r,r,frost.as(RIB));
    frustum(52.27,64.20,r,r,frost);
    frustum(64.20,66.82,r,r,ivory.as(RIB));
    Upper::cluster(r,j2Spacing,j2base);
    seams(52.27,64.2,6,r,ivory);
    band(47.64,r,.093,.07,steel);
    band(49.62,r,.059,.04,ivory);
    band(52.27,r,.09,.049,trim);
    band(64.22,r,.074,.038,trim);
    band(66.78,r,.08,.05,ivory);
    for(int i=0;i<5;i++){
        double a=TAU*i/4+.78;
        V o=polar(a,i==4?0.:j2Spacing);
        Upper::bell(o+Y*j2base,1.016,2.34);
        if(i==4)continue;
        decal(a,58.16,r+.035,.99,11.12,UNITED);
        if(detail){
            raceway(a-.34,48.93,66.46,r,ivory,.26);
            raceway(a+.22,53.51,66.1,r,ivory,.11);
            fitting(a+.29,r,65.44,.43,trim);
            fitting(a-.16,r,50.89,.54,ivory);
            decal(a,65.65,r+.04,.7,.28,SECOND_SERIAL);
            for(int j=0;j<5;j++)rbox(a+.051*j,r+.059,48.18,.094,.22,.092,trim);
            for(int j=0;j<4;j++){
                V floor=polar(a+j*.3927,r-.22,47.68);
                tube(floor,floor*.62+Y*17.4,.09,steel);
            }
        }
    }
    // The tapered adapter remains with S-II.
    frustum(66.82,72.28,r,upper,ivory.as(RIB));
    frustum(66.82,72.28,r-.11,upper-.11,steel.as(METALRIB),0,0,TAU,true);
    for(int i=0;i<4;i++){
        double a=i*TAU/4.-.36;
        frustum(68.0,72.28,4.683,upper+.024,ink.as(RIB),segments/8,a,.72);
        V p=polar(a-.315,r,66.97),q=polar(a-.315,upper,72.19);
        if(detail){
            tube(p,q,.13,ivory);
            V vent=polar(a+.48,4.83,69.04);
            tube(vent-polar(a+.48,.1,1.98),vent,.183,ivory,10,true);
            tube(vent,vent+polar(a+.48,.083,.497),.148,carbon,12,true);
            tube(p-polar(a-.31,.26),q-polar(a-.31,.26),.19,steel);
            for(int j=0;j<6;j++)ellipsoid(mix(p,q,j*.165),{.187,.09,.187},trim,9,3);
        }
    }
    cap(72.28,upper+.052,upper-.114,trim);
    tankCap(66.83,r-.15,true,steel);
    band(72.23,upper,.12,.076,zinc);
}
inline void stageThree(){
    double r=upper;
    Upper::bell(Y*ivbase,1.016,2.41);
    Upper::single(r,ivbase);
    frustum(72.28,73.76,r,r,ivory.as(RIB));
    frustum(73.76,81.79,r,r,frost);
    frustum(81.79,83.70,r,r,ivory.as(RIB));
    frustum(83.70,85.57,r,r,ink.as(RIB));
    band(72.35,r,.14,.106,ivory);
    band(73.76,r,.072,.062,trim);
    band(81.79,r,.12,.035,trim);
    band(84.65,r,.052,.045,seal);
    band(85.5,r,.066,.038,ink);
    seams(73.76,81.79,4,r,ivory);
    for(int i=0;i<4;i++){
        double a=i*PI*.5+.35;
        raceway(a,72.69,84.24,r,ivory,.26);
        if(detail){
            fitting(a-.43,r,82.79,.381,ivory);
            fitting(a+.26,r,84.18,.265,zinc);
            decal(a-.89,82.8,r+.032,.911,.237,THIRD_SERIAL);
            for(int j=0;j<4;j++)rbox(a+j*.104,r+.065,84.9,.094,.21,.14,j==1?ivory:ink);
            if(i%2==0){
                V p=polar(a+.61,r+.15,73.62);
                rbox(a+.61,r+.135,73.74,.45,2.012,.91,trim);
                rbox(a+.61,r+.39,73.72,.2,1.81,.74,ivory);
                ellipsoid(p+Y*.988,{.37,.229,.37},ivory,10,5);
                tube(p-Y*.74,p-Y*1.39,.143,iron,9,true);
            }
        }
    }
    frustum(85.57,87.76,r,2.99,ivory);
    frustum(85.57,87.76,r-.09,2.90,trim,0,0,TAU,true);
    cap(87.76,3.009,2.88,steel);
    // Equipment ring and recessed tank dome leave the stowed feet clear.
    cap(85.57,3.27,2.79,trim);
    frustum(84.116,85.57,3.1,2.779,iron,40,0.,TAU,true);
    cap(84.116,3.11,0,cinder);
    ellipsoid(Y*84.116,{2.631,.788,2.631},mylar,40,10,0.,PI*.5);
    if(detail)for(int i=0;i<24;i++){
        double a=i*TAU/24;
        V d=polar(a);
        tube(d*.624+Y*84.893,d*1.689+Y*84.741,.021,anodized,5);
        rbox(a,2.849,85.008,.213,.751,.52,i%2?iron:trim);
        tube(d*2.76+Y*85.354,d*2.76+Y*84.704,.039,copper,6);
    }
    band(87.74,2.99,.052,.071,trim);
    if(detail){
        for(int i=0;i<16;i++)tube(polar(i*TAU/16.,3.091,85.59),polar(i*TAU/16.,2.84,87.76),.056,zinc);
        for(int i=0;i<4;i++)fitting(i*PI*.5+.18,r-.212,87.,.352,ivory);
    }
}
inline void adapter(int index){
    double a=index*PI*.5;
    double start=a-PI*.25+.002;
    int n=segments/4;
    frustum(87.76,94.04,2.99,sm,ivory,n,start,PI*.5-.004);
    frustum(87.76,94.04,2.929,sm-.061,zinc.as(FILM),n,start,PI*.5-.004,true);
    for(int k=0;k<=6;k++){
        double b=start+k*(PI*.5-.004)/6.;
        tube(polar(b,k==0||k==6?2.975:2.87,87.76),polar(b,k==0||k==6?1.953:1.87,94.04),
            k==0||k==6?.039:.062,k==0||k==6?ivory:trim,5);
    }
    for(int k=0;k<3;k++)rbox(a+(k-1)*.35,2.98,87.86,.13,.16,.26,zinc);
    if(detail){
        for(int k=1;k<5;k++)frustum(87.76+k*1.2,87.82+k*1.2,2.85-k*.194,2.84-k*.194,steel,n,start,PI*.5-.01,true);
        tube(polar(a,2.914,88.4),polar(a,2.668,89.94),.061,ivory);
    }
}
inline void ullage(int i){
    V p=polar(i*PI+.96+PI*.5,3.47,73.);
    tube(p-Y*.664,p+Y*.49,.172,ivory,12,true);
    tube(p-Y*.82,p-Y*.66,.14,black,9,true);
    ellipsoid(p+Y*.49,{.17,.32,.17},ivory,10,5);
}

inline void quadThruster(V center,double a,double scale){
    V out=polar(a),across=out.cross(Y);
    V x=across*(.206*scale),y=Y*(.22*scale),z=out*(.18*scale);
    obb(center,z,y,x,group==EAGLE?tin:silver);
    if(detail){
        V q=center+z+out*.009;
        Material m(0xccc8b9,VAPOR_FILM);
        wrapped(q,y,x,m,.036,4);
        for(int j=-1;j<=1;j+=2){
            tube(q+x*j-y,q+x*j+y,.007,zinc,5);
            tube(q+y*j-x,q+y*j+x,.007,iron,5);
            tube(q+y*j-x,q+y*j-x-z*1.867,.007,bronze,5);
        }
        tube(q-z*.054,q+z*.152,.056*scale,cinder,9,true);
        tube(q+z*.132,q+z*.164,.039*scale,zinc,9,true);
    }
    for(int i=0;i<4;i++){
        V axis=(i<2?across:Y)*(i%2?1.:-1.);
        V p=center+axis*(.23*scale);
        auto prev=base;base=base.then(p,Basis::along((axis+out*.147).unit()));
        frustum(-.035*scale,.24*scale,.038*scale,.103*scale,Material(0x5e5046,STEEL),12);
        frustum(.016*scale,.24*scale,.043*scale,.098*scale,black,12,0.,TAU,true);
        cap(.016*scale,.046*scale,0.,pin,12);
        if(detail)cylinder(-.029*scale,.031*scale,.051*scale,bronze,9);
        torus(Y*(.24*scale),.10*scale,.008*scale,zinc,12,4);
        base=prev;
    }
}
} // namespace Mesh
#include "columbia.hpp"
namespace Mesh {
inline void escapeTower(){
    frustum(97.92,100.92,2.054,.752,ivory);
    frustum(100.92,101.76,.752,.535,ivory);
    cap(101.76,.536,0,ivory);
    cap(97.92,2.055,1.94,iron,0,true);
    frustum(97.92,100.92,2.036,.729,iron,0,0,TAU,true);
    band(98.14,1.91,.073,.088,ivory);
    for(int i=0;i<4;i++){
        double a=PI*.5*i+.32;
        tube(polar(a,.743,100.96),polar(a,.475,104.23),.056,ivory,8);
        tube(polar(a,1.985,98.01),polar(a,.725,100.97),.045,ivory,8);
        for(int k=0;k<3;k++){
            double h=101.68+k*.808,r=.698-k*.078;
            tube(polar(a,r,h),polar(a+PI/2,r,h),.042,ivory);
            double b=a+(k%2)*PI/2;
            tube(polar(b,r,h),polar(a+PI/2-(k%2)*PI/2,r-.078,h+.808),.04,ivory);
        }
        V p=polar(a+.785,.311,104.3);
        tube(p,p+polar(a+.785,.334,-.346),.142,black,9,true);
    }
    frustum(104.19,104.70,.713,.495,ivory);
    cylinder(104.7,109.51,.492,ivory);
    band(107.52,.492,.096,.017,trim);
    // The two outlets of the tower-jettison motor are above the
    // four large outlets of the launch escape motor.
    for(int i=0;i<2;i++){
        V d=polar(PI*i-.27);
        V nozzle=Y*108.39+d*.38;
        tube(nozzle,nozzle+d*.191-Y*.21,.129,carbon,14,true);
        torus(nozzle+d*.191-Y*.21,.129,.012,trim,16,4,(d*.191-Y*.21).unit());
    }
    band(109.47,.492,.04,.02,steel);
    frustum(109.5,110.47,.491,.098,ivory);
    cylinder(110.47,110.546,.104,steel,detail==2?56:detail?30:14);
    frustum(110.546,110.587,.104,.093,iron);
    ellipsoid(Y*110.587,{.093,.091,.093},carbon,detail==2?56:detail?28:14,detail==2?16:7,0.,PI*.5);
    if(detail){
        band(110.491,.104,.011,.003,trim);
        for(int i=0;i<8;i++){
            V d=polar(PI*i*.25,.571,.821);
            tube(Y*110.587+d*.087,Y*110.587+d*.094,.0056,black,6,true);
        }
    }
    if(detail){
        for(int i=0;i<4;i++)rbox(.64+i*PI/2,.50,108.03,.046,.39,.129,ink);
        tube(polar(.27,.514,104.6),polar(.27,.502,108.95),.041,ivory);
    }
}
} // namespace Mesh
#include "eagle.hpp"
namespace Mesh {
inline void buildVehicle(){
    for(int k=2;k>=0;k--){
        begin(FIRST,k);stageOne();finish();
        begin(SECOND,k);stageTwo();finish();
        begin(RING,k);interstage();finish();
        begin(THIRD,k);stageThree();finish();
        begin(TOWER,k);escapeTower();finish();
        begin(COLUMBIA,k);spacecraft();finish();
        begin(HGA_ARM,k);antennaArm();finish();
        begin(HGA_ARRAY,k);highGain();finish();
        begin(PROBE,k);captureProbe();finish();
        begin(EAGLE,k);lunar();finish();
        for(int i=0;i<4;i++){begin(PETAL0+i,k);adapter(i);finish();}
        for(int i=0;i<2;i++){begin(ULLAGE0+i,k);ullage(i);finish();}
    }
}
} // namespace Mesh
