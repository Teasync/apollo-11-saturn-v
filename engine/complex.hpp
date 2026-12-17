#pragma once
#include "vehicle.hpp"
#include "umbilicals.hpp"
#include "habitat.hpp"
#include "sightlines.hpp"

namespace Mesh {
constexpr double ground=-Flight::deck,apron=ground+12.8016;
constexpr Material primer(0xaf3e27,STEEL),vermilion(0xd54828,STEEL),rust(0x873927,STEEL),
    coral(0xdd5631,STEEL),girder(0x555c60,STEEL),dock(0x5a656e,STEEL),
    deckPaint(0x414953,DECK),ochre(0xeaa337,PAINT),cement(0xb4aa97,CONCRETE),
    pebble(0x8b8c82,CONCRETE),plating(0x7a746a,STEEL),dirt(0x7a6e55,SOIL),
    asphalt(0x575757,GRAVEL),linen(0xd9dbd6,STEEL),grid(0x595957,GRATE);

inline void rails(V a,V b,double h=1.,Material m=vermilion,double spacing=1.82,double r=.033){
    V u=Y*h;int n=int((b-a).len()/spacing)+1;
    tube(a+u,b+u,r,m,5);
    if(detail>0){
        tube(a+u*.48,b+u*.48,r*.74,m,4);
        for(int i=0;i<=n;i++)tube(mix(a,b,double(i)/n),mix(a,b,double(i)/n)+u,r,m,4);
    }
}
inline void crossBraces(V a,V b,V c,V d,double w,Material m,bool both=true){
    beam(a,c,w,w,m);if(both)beam(b,d,w,w,m);
}
inline void iBeam(V a,V b,double w,double h,Material m,V normal=Z){
    if(detail<2){beam(a,b,w,h,m,normal);return;}
    V z=normal;
    if(mag((a-b).unit().dot(z))>.95)z=X;
    z=(z-(b-a).unit()*(b-a).unit().dot(z)).unit();
    beam(a,b,.204*w,.93*h,m.dim(.79),z);
    for(int k=-1;k<=1;k+=2)beam(a+z*(h*k*.46),b+z*(h*k*.46),w,h*.116,m,z);
}
inline void stairs(V start,V end,V cross,double width,Material c){
    V l=cross*(width*.5);
    for(int i=-1;i<=1;i+=2){
        V a=start+l*i,b=end+l*i;
        beam(a,b,.134,.235,c,cross);
        rails(a,b,.97,c,1.83);
    }
    int n=int((end-start).len()/.34);
    if(detail)for(int i=0;i<n;i++){
        V p=mix(start,end,i/double(n));beam(p-l,p+l,.26,.063,zinc,Y);
    }else beam(start,end,width,.187,iron,Y);
}
inline void flood(V p,double h,double w,double yaw){
    tube(p,p+Y*h,.189,steel,10);
    tube(p,p+Y*(h*.18),.298,zinc,8);
    V dir=polar(yaw),s=dir.cross(Y),c=p+Y*h;
    obb(c,dir*.35,Y*.78,s*w,dock);
    for(int i=0;i<6;i++){
        V a=c+s*((i/2-1)*w*.61)+Y*((i%2-.5)*.72);
        tube(a,a+dir*.511,.336,iron,8,true);
        tube(a+dir*.517,a+dir*.573,.277,trim,8,true);
    }
    tube(c,c+Y*1.48,.041,zinc);
    ellipsoid(c+Y*1.49,{.105,.135,.105},hot,6,4);
}
inline void launchPlatform(){
    // 160 by 135 ft launcher with a through-opening above the flame trench.
    for(int i=-1;i<=1;i+=2){
        box({13.73*i,-4.,11.5},{13.4,7.74,48.76},dock);
        box({13.73*i,-.197,11.5},{13.43,.31,48.8},deckPaint);
        box({21.*i,-1.,11.5},{1.24,.22,48.76},zinc);
        rails({21.47*i,-.98,-12.88},{21.47*i,-.98,35.88},1.,zinc);
        box({7.*i,-4.51,0},{.29,8.78,14.26},black);
        for(int j=0;j<=14;j++){
            V c{20.53*i,-4.,-12.88+3.482*j};
            box(c,{.32,7.71,.22},iron);
            box(c+Y*3.8,{.5,.39,.47},zinc);
            if(j%2){
                box(c+Z*1.61+X*(.07*i),{.207,4.23,2.31},girder);
                box(c+Z*1.61+X*(.139*i),{.18,2.03,1.91},dock);
            }
        }
        for(int j=0;j<5;j++){
            constexpr double dh=(-7.8-apron)*.5;
            V c{15.43*i,(apron-7.8)*.5,-9.3+10.1*j};
            cylinder(-dh,dh,1.017,plating,10,c);
            box(c-Y*(dh-.396),{3.01,.84,3.01},cement);
            box(c+Y*(dh-.248),{3.26,.54,3.26},iron);
            if(j<4){
                beam(c-Y*(dh-.35),c+Y*(dh-.23)+Z*10.,.23,.23,girder);
                beam(c+Y*(dh-.35),c-Y*(dh-.23)+Z*10.,.23,.23,girder);
            }
        }
        for(int j=0;j<6;j++){
            V p{(20.52+j*.101)*i,-7.56+.268*j,-12.93};
            tube(p,p+Z*48.81,.089,zinc);
        }
        for(int j=0;j<2;j++){
            V p{21.07*i,-7.36+j*3.4,30.4};
            box(p,{3.51,.23,5.86},zinc);
            stairs(p-X*(i*.26)-Z*2.71,p+Y*3.4+Z*2.71,X,1.361,zinc);
        }
    }
    box({0,-4.0,-9.94},{14.17,7.8,5.88},girder);
    box({0,-4.0,21.45},{14.17,7.8,28.89},girder);
    for(int j=0;j<2;j++){
        double z=j?35.99:-13.01;
        for(int i=-5;i<=5;i++){
            box({i*3.72,-4.,z},{.224,7.92,.245},iron);
            if(i%3==0)box({i*3.72+1.77,-4.,z},{2.57,5.28,.227},steel);
        }
        rails({-20,0,z},{20,0,z},1.058,zinc);
        box({0,-7.58,z},{41.3,.41,.471},iron);
        box({0,-.23,z},{41.24,.43,.61},zinc);
    }
    if(detail){
        for(int j=0;j<7;j++){
            V p{-13.6+j*.422,-13.33,-10.86};
            tube(p,p+Y*13.74,.148,zinc,8);
            tube(p+Y*13.74,p+Y*13.74+Z*26,.148,trim,8);
        }
        for(int k=0;k<9;k++){
            double r=.09+.033*(k%3);
            V p{8.47+k*.418,.31,5.61};
            tube(p,p+Z*16.8,r,zinc);
            tube(p,p-X*(1.+k*.4),r,zinc);
        }
    }
}
} // namespace Mesh
#include "launch_hardware.hpp"
#include "gantry.hpp"
#include "umbilical_detail.hpp"
namespace Mesh {
constexpr double levels[]={.18,9.2,18.3,25.92,32.,38.14,44.2,50.31,56.4,62.5,
   68.61,74.68,80.79,86.89,92.99,99.12,105.2,111.3,115.82};
inline double halfwidth(double y){return 6.974+mx(0.,(25.93-y)*.183);}
inline void lut(){
    // Open trusswork above level 85, heavier flared legs below.
    for(int i=0;i<19;i++){
        double y=levels[i],r=halfwidth(y);
        gallery(i,y);
        box({0,y-.227,towerZ},{13.78,.41,13.93},i<3?dock:rust);
        box({0,y+.013,towerZ},{13.63,.052,13.66},deckPaint);
        for(int j=0;j<4;j++){
            V out=polar(j*PI/2),lat=out.cross(Y);
            V a=out*r-lat*r+Y*y+Z*towerZ,b=out*r+lat*r+Y*y+Z*towerZ;
            iBeam(a,b,.588,.682,i<3?iron:primer,out);
            if(i>=3){
                rails(a-Y*.02,b-Y*.02,1.16,coral,1.866,.037);
                if(detail){
                    for(int k=1;k<=7;k++)box(mix(a,b,k/8.),{.206,.537,.205},primer);
                    if(j==0||j==2)
                        levelBoard({out.x*7.151,y+.83,towerZ+(j==2?2.84:.026)},out,i-3);
                }
            }
            if(i<18){
                double y1=levels[i+1],r1=halfwidth(y1);
                V d=out*r1-lat*r1+Y*y1+Z*towerZ,
                  c=out*r1+lat*r1+Y*y1+Z*towerZ;
                iBeam(a,d,i<3?.849:.564,i<3?.813:.566,i<3?rust:vermilion,out);
                if(i<3||i>=17){
                    crossBraces(a,b,c,d,i<3?.35:.196,i<3?rust:primer);
                }else{
                    V top=(c+d)*.5;
                    beam(a,top-lat*1.249,.249,.28,primer,out);
                    beam(b,top+lat*1.249,.249,.28,primer,out);
                    for(int k=-1;k<=1;k+=2){
                        V shift=lat*(1.26*k);
                        beam((a+b)*.5+shift,top+shift,.146,.16,vermilion,out);
                    }
                    if(detail){
                        for(int k=0;k<2;k++){
                            V x=mix(a,b,.25+k*.5),z=mix(d,c,.25+k*.5);
                            beam(x,z,.093,.109,rust,out);
                        }
                    }
                }
                if(detail){
                    box(a,{.855,.807,.841},i<3?iron:vermilion);
                    if(i>=3){
                        V ledge=out*5.7+Y*y+Z*towerZ;
                        if((j+i)%3==1)obb(ledge+Y*1.21+lat*2.97,out*.883,Y*1.21,lat*1.779,
                           (i+j)%2==1?dock:iron);
                        for(int k=-1;k<=1;k+=2)
                            beam(ledge+lat*(k*2.912),ledge+lat*(k*2.912)+Y*(y1-y),.142,.142,steel);
                    }
                }
            }
        }
    }
    box({-1.43,58.36,towerZ+1.3},{4.77,115.74,5.677},rust);
    box({1.53,58.36,towerZ+1.91},{2.32,115.74,3.077},plating);
    for(int i=3;i<=17;i++){
        double y=levels[i],z=towerZ+5.51;
        for(int j=0;j<3;j++){
            box({2.98+j*.99,y+1.03,z},{.91,2.012,1.598},(i+j)%3?steel:rust);
        }
        if(detail==2){
            V s{-5.021,y+.187,towerZ-4.713};
            turnPlatform(s);
            stairs(s,s+Z*4.299+Y*3.045,X,1.427,ochre);
            stairs(s+X*1.48+Z*4.29+Y*3.045,s+X*1.48+Y*6.099,X,1.427,ochre);
        }
    }
    // Gantry elevator and protective windscreen on the service side.
    for(int i=0;i<6;i++){
        V p{6.687,0,towerZ+2.4+.624*i};
        tube(p+Y*8.,p+Y*114,.168,primer);
        box(p+Y*60.-X*.382,{.403,107.7,.644},i%2?girder:plating);
    }
    for(int j=0;j<2;j++){
        double y=j?102.98:30.84;
        box({7.36,y,towerZ+2.93},{.141,4.61,3.741},linen);
        for(int i=0;i<3;i++)box({7.452,y+i*.261,towerZ+2.877},{.062,.119,2.53},rust);
    }
}

inline void gantryPipes(){
    Rng rng{871};
    for(int k=0;k<19;k++){
        double x=-5.78+.633*k;
        double r=rng.get(.089,.282);
        double z=towerZ-6.17+rng.get(-.38,1.28);
        double y=levels[9+k%9]-.79;
        V p{x,.212,z};
        Material m=k%5==0?rust:k%3==0?iron:k%4==0?trim:steel;
        tube(p,p+Y*y,r,m,8);
        V top=p+Y*y;
        V spout=top-Z*(k%3?1.096:1.866);
        tube(top,spout,r,m,8);
        if(detail){
            tube(spout,spout-Y*.513,r,m,8);
            tube(spout-Y*.486,spout-Y*.594,r+.036,iron,8,true);
            tube(spout-Y*.596,spout-Y*.604,r*.82,gunmetal,8,true);
            ellipsoid(top,{r,r,r},m,9,4);
            ellipsoid(spout,{r,r,r},m,9,4);
            tube(top-Z*.497,top-Z*.497+Y*.568,.047,steel,5);
        }
        if(detail){
            for(int j=0;j<12+k%9;j++){
                double h=2.13+j*4.86;
                if(h>y)break;
                tube(p+Y*h,p+Y*(h+.14),r+.051,zinc,8);
            }
        }
    }
    for(int i=0;i<9;i++){
        double z=towerZ-5.86+1.455*i;
        double x=5.609+((i%3)-1)*.421;
        V start{x,1.13,z},end{x,113.96,z};
        double r=i%4==1?.31:i%3==1?.208:.147;
        tube(start,end,r,i%2==1?rust:trim,9);
        V top=end+X*(i%2?-.731:.492);
        tube(end,top,r,i%2?rust:trim,8,true);
        tube(top,top+Y*1.749,r,i%2?rust:trim,8,true);
        if(detail)for(int j=1;j<=15;j++){
            V p=mix(start,end,j/16.);
            tube(p,p+Y*.159,r+.051,seal,7);
            tube(p,p+X*.97,.1,rust,5);
        }
    }
    // Exposed risers turn out of the flared legs and follow the outer face.
    for(int i=0;i<11;i++){
        double z=towerZ+2.311+.351*i;
        V a{12.21,.0,z},b{7.73,25.915,z},c{7.73,114.481,z};
        Material m=i%3?linen:primer;
        tube(a,b,.146,m,7);tube(b,c,.146,m,7);
        tube(c,c-X*1.55,.145,m,7);tube(c-X*1.551,c-X*1.551+Y*.832,.145,m,7,true);
        if(detail==2)ellipsoid(c,{.154,.154,.154},m,8,4);
        if(detail)for(int j=0;j<14;j++){
            V x=mix(b,c,(j+.5)/14.);
            tube(x,x+Y*.196,.189,steel,6);
        }
    }
    for(int i=0;i<12;i++){
        V p{5.41,1.78+i*.213,towerZ+6.76};
        tube(p,p+Z*6.239,.122,trim);
    }
}
inline void crane(){
    // Hammerhead crane in its launch position, rotated clear of the stack.
    V p{0,115.81,towerZ};
    cylinder(0,1.21,3.406,girder,32,p);
    cylinder(1.19,1.88,3.03,primer,32,p);
    auto prev=base;base=prev.then(p+Y*1.728,Basis::around(Y,PI));
    box({-10.864,.319,0},{43.297,.638,3.24},primer);
    box({6.82,1.611,0},{10.428,3.152,4.274},primer);
    box({8.021,1.677,.01},{7.922,2.644,4.41},vermilion);
    box({10.84,1.822,.0},{1.164,3.218,3.864},vermilion);
    box({1.21,-.492,-2.301},{2.752,2.588,1.83},primer);
    box({1.21,-.196,-2.384},{2.807,1.471,1.862},window);
    for(int i=-1;i<=1;i+=2){
        V a{-32.331,.624,i*1.421},b{2.41,.624,i*1.421};
        tube(a,b,.15,primer);
        rails(a,b,.873,coral);
        for(int j=0;j<14;j++){
            double u=j/14.,v=(j+1)/14.;
            V left=mix(a,b,u),right=mix(a,b,v);
            V l=left+Y*(1.48+1.31*u),r=right+Y*(1.48+1.31*v);
            beam(l,r,.19,.196,primer);
            beam(l,left,.141,.156,vermilion);
            beam(j%2?l:left,j%2?right:r,.103,.124,vermilion);
            if(i==-1)beam(l,l+Z*2.85,.11,.099,primer);
        }
        tube(b+Y*3.,b-Y*1.+X*8.68,.102,iron);
        for(int k=0;k<4;k++)tube({-29.+k*.184,.46,i*.304},{-29.+k*.184,-4.998,i*.304},.03,iron);
    }
    box({-28.73,-5.01,0},{.916,.85,.693},ochre);
    torus({-28.73,-5.693,0},.349,.103,iron,12,6,Z);
    tube({-2.,3.,.01},{-2.,6.85,.01},.092,zinc);
    tube({9.,3.,0},{9.,5.12,.01},.074,silver);
    ellipsoid({-2.,6.87,.01},{.162,.211,.162},hot);
    for(int i=0;i<5;i++)box({3.+i*1.46,1.86,-2.249},{.117,2.49,.121},rust);
    base=prev;
    for(int k=0;k<3;k++){
        V a{-1.+k*1.51,117.52,towerZ+6.2};
        cable(a,{-506.+26*k,ground,197.+k*18.},-Y*18.,.029,carbon,20);
    }
}
inline void arm(int i){
    double span=armSpan(i);
    V end{0,0,-span};
    double w=i==8?1.497:1.137;
    box({0,-.92,-span*.5},{w*2.,.231,span+.19},rust);
    armRoof(i,span,w);
    for(int j=-1;j<=1;j+=2){
        V a{w*j,-.918,0},b=end+a+Z*.467;
        for(int k=0;k<6;k++){
            V p=mix(a,b,k/6.),q=mix(a,b,(k+1)/6.);
            V u=Y*1.831;
            beam(p,p+u,.096,.117,vermilion);
            beam(q,p,.187,.207,primer);
            beam(p+u,q+u,.138,.143,primer);
            beam((k%2)?p+u:p,(k%2)?q:q+u,.117,.118,coral);
        }
        tube(a,b,.144,primer);
        rails(a+Y*1.831,b+Y*1.831,1.04,vermilion,1.57);
        tube(a+Y*1.45,a+Z*.891+Y*3.12,.103,steel);
    }
    if(feeds(i))for(int j=0;j<7;j++){
        double x=(j-3)*.267;
        V a{x,-.54+.584*(j%2),.762};
        V b=a+end+Z*.147;
        tube(a,b,j%2?.092:.132,j%3==0?iron:trim,7);
        if(detail){
            cable(b,b-Z*.93,Y*(j%2?.44:-.31),.091,j%2?iron:steel,5);
            for(int k=1;k<5;k++){
                V p=mix(a,b,k*.2);
                tube(p,p+Z*.092,.177,steel);
            }
        }
    }
    serviceDetail(i,w,end);
    if(i!=2)box(end+Z*.477,{w*2.03,1.684,.814},i==8?linen:steel);
    box(end+Z*.779-Y*.966,{w*2.08,.343,1.873},rust);
    box(end+Z*.628+Y*.831,{w*2.11,.319,1.622},vermilion);
    if(i==8)whiteRoom(end);
    cylinder(-1.623,1.632,.462,vermilion,14);
    tube({0,0,0},{0,1.04,2.449},.188,steel);
}

// HAER FL-8-11-F pp. 22–23, six open cells seen from the ocean side.
// Cut out the sloped concrete facing so these bays also read edge-on.
inline void eastBays(V b,V c,V g,V f){
    constexpr double span=110.*.3048,depth=56.*.3048,h=32.*.3048,mid=-3.46;
    constexpr double lo=mid-span*.5,hi=mid+span*.5,front=92.,back=front-depth;
    V t0{b.x,b.y,lo},t1{b.x,b.y,hi},b0{f.x,f.y,lo},b1{f.x,f.y,hi};
    face(b,t0,b0,f,cement);
    face(t1,c,g,b1,cement);
    double rise=(h+.427)/(apron-ground);
    V cap0=mix(b0,t0,rise),cap1=mix(b1,t1,rise);
    face(t0,t1,cap1,cap0,cement);
    box({(cap0.x+front)*.5,ground+h+.21,mid},{front-cap0.x,.434,span+.44},cement);
    box({(front+back)*.5,ground+.111,mid},{depth,.219,span},pebble);
    box({back,ground+h*.5,mid},{.37,h,span},dock);
    for(int k=0;k<=6;k++){
        double z=lo+k*span/6.;
        box({front-depth*.5,ground+h*.5,z},{depth,h,.473},cement);
        box({front-.236,ground+h*.5,z},{.64,h,.821},linen);
        if(k==6)break;
        V edge{front,ground+.233,z+span/12.};
        for(int row=0;row<(k==3||k==4?2:1);row++){
            double s=row||k==1||k==5?-1.:1.;
            for(int i=0;i<(detail?9:4);i++){
                V p=edge-X*(1.314+i*(detail?1.73:3.886))+Z*(s*1.663);
                cylinder(0.,.426,.704,iron,7,p);
                cylinder(.375,7.415,.62,plating,detail?14:7,p);
                cylinder(7.412,7.867,.418,zinc,8,p);
                if(detail){
                    tube(p+Y*7.83,p+Y*8.537,.085,steel,7);
                    for(int j=0;j<3;j++)cylinder(.66+2.82*j,.857+2.82*j,.669,iron,9,p);
                }
            }
            tube(edge+Z*(s*1.663)+Y*8.53,edge-X*depth+Z*(s*1.663)+Y*8.53,.135,vermilion,8);
        }
        box(edge+Y*9.103-X*.19,{.54,.161,4.84},plating);
        if(detail)for(int s=-1;s<=1;s+=2){
            V p=edge+X*.661+Z*(s*1.81);
            cylinder(-.171,.96,.098,ochre,7,p);
            cylinder(.62,.836,.103,black,7,p);
        }
    }
}
inline void mound(){
    // Two sloped concrete abutments framing the north-south exhaust trench.
    for(int i=-1;i<=1;i+=2){
        V a{8.84*i,apron,-65.},b{63.*i,apron,-65.};
        V c{63.*i,apron,75.},d{8.84*i,apron,75.};
        V e{8.84*i,ground,-96.},f{92.*i,ground,-96.};
        V g{92.*i,ground,108.},h{8.84*i,ground,108.};
        face(a,d,c,b,cement);face(a,b,f,e,cement);
        if(i==1)eastBays(b,c,g,f);
        else face(b,c,g,f,cement);
        face(c,d,h,g,pebble);
        face(a,e,h,d,iron);
        for(int j=0;j<18;j++){
            double u=(j+.5)/18.;
            V p=mix(b,c,u),q=mix(f,g,u);
            if(i==1&&p.z>-21.&&p.z<14.)continue;
            tube(p,q,.052,plating,4);
            tube(p+Y*.13,p+Y*.576,.058,dock);
        }
        for(int j=0;j<8;j++){
            V p=mix(a,b,j*.125),q=mix(e,f,j*.125);
            tube(p,q,.047,zinc);
        }
        box({8.998*i,ground+6.35,0},{.315,12.7,134.12},iron);
        box({9.111*i,apron-.694,0},{.55,1.279,133.77},plating);
        for(int j=0;j<4;j++){
            tube({(9.61+j*.317)*i,apron+.19,-63},{(9.61+j*.317)*i,apron+.19,74},.147,steel);
        }
        for(int j=0;j<6;j++){
            double z=-53+j*21.54;
            V p{43.*i,apron,z};
            box(p+Y*.921,{4.944,1.84,4.133},pebble);
            box(p+Y*1.984,{5.058,.354,4.326},plating);
            tube(p+Y*2.109,p+Y*3.258,.31,steel,10,true);
        }
        for(int j=0;j<3;j++){
            if(i==1&&j==1)continue;
            double z=-47.9+j*48.31;
            stairs({90.*i,ground+.967,z},{(j==2?69.74:62.)*i,apron+.31,z},Z,2.116,linen);
        }
        // Return walls to the sloping face. The stair lands at the
        // projecting edge, with an opening in the parapet on both sides.
        box({i*65.,apron-1.569,51.54},{9.74,3.543,28.41},cement);
        box({i*65.,apron-.029,51.54},{10.04,.464,28.69},pebble);
        for(int s=-1;s<=1;s+=2){
            const double z=s==1?65.62:37.46;
            V end{i*69.74,apron+.203,z};
            V landing{i*69.74,apron+.203,48.72+s*1.12};
            rails(end,landing,1.021,zinc,1.866,.041);
            rails(end,end-X*(i*6.66),1.021,zinc,1.866,.041);
            beam(end-Y*.342,landing-Y*.342,.25,.235,linen);
            box({i*66.42,apron+.813,z-s*2.47},{1.52,1.22,2.118},dock);
            box({i*66.42,apron+1.419,z-s*2.47},{1.695,.16,2.243},trim);
        }
    }
    face({-8.835,apron-.55,0},{8.835,apron-.55,0},{8.835,ground,17.37},{-8.835,ground,17.37},iron);
    face({-8.835,apron-.55,0},{8.835,apron-.55,0},{8.835,ground,-17.37},{-8.835,ground,-17.37},carbon);
    box({0,ground+.061,-2.},{17.782,.223,263.16},pebble);
    // Refractory apron at the north end. The flared outline and the
    // service branch follow HAER FL-8-11-F figure A-2 in plan.
    for(int k=-1;k<=1;k+=2){
        V end{8.894*k,ground+.207,-95.23},tip{34.45*k,ground+.208,-160.72};
        V interior{.0,ground+.211,-160.72};
        V edge{.0,ground+.211,-95.23};
        if(k>0)face(edge,end,tip,interior,pebble);else face(interior,tip,end,edge,pebble);
        beam(end,tip,.686,.392,cement,Y);
        beam(interior,tip,.394,.102,iron,Y);
        for(int j=0;j<9;j++){
            V p=mix(end,tip,(j+.612)/9.);
            V q=p;q.x=0.;
            beam(p,q,.098,.052,dock,Y);
        }
    }
    box({0,apron-.396,57.31},{23.,.84,35.376},cement);
}
inline void plantBuilding(V origin,double w,double h,double d,Material mat){
    if(!detail)Sightlines::add(base*origin,w,d,h+1.56);
    V p=origin+Y*(h*.5);
    box(p,{w,h,d},mat);
    box(p+Y*(h*.5),{w+.38,.234,d+.31},trim);
    box(p-Y*(h*.4),{w+.135,h*.22,d+.137},pebble);
    for(int s=-1;s<=1;s+=2){
        int n=int(d/4.)+1;
        for(int i=0;i<n;i++){
            V c=p+X*(s*(w*.5+.039))+Z*((i+.5-n*.5)*(d/n));
            box(c,{.156,h,.129},girder);
            if(i%3==0)box(c-Z*.92,{.098,h*.63,1.538},dock);
            else box(c-Z*1.+Y*(h*.1),{.101,h*.21,1.32},window);
        }
        box(p+Z*(s*(d*.5+.071)),{w*.669,h*.565,.16},iron);
    }
    V ac=p+Y*(h*.5+.502);
    box(ac,{w*.261,.89,d*.161},dock);
    tube(ac+X*1.117,ac+X*1.117+Y*2.11,.152,iron,9,true);
}
inline void groundEquipment(){
    for(int j=0;j<3;j++){
        V corner{29.,apron,-37.211+j*9.11};
        plantBuilding(corner,5.75,3.44,7.2,j%2?zinc:linen);
    }
    for(int k=0;k<3;k++){
        V p{38.217+k*1.442,apron+.592,-41.72};
        tube(p,p+Z*46.481,.317,trim,12);
        tube(p,p-X*18.436,.317,silver,12);
        tube(p+Z*46.481,p+Z*46.481-X*18.774,.317,trim,12);
        for(int j=0;j<13;j++){
            V c=p+Z*(j*3.828);
            box(c-Y*.32,{1.017,.575,.37},plating);
            if(detail)tube(c,c+Z*.21,.389,zinc,10);
        }
    }
    for(int k=0;k<2;k++){
        V p{32.,apron,-17.77+k*51.};
        flood(p,16.8,1.81,k?2.94:3.26);
        flood(p-X*68,19.,1.93,k?.37:-.31);
    }
    for(int j=0;j<3;j++){
        double x=-181.+j*34.21;
        plantBuilding({x,ground,127.},19.,7.129,40.,linen);
        // Leave a clear path for the diagonal pipe rack from the depot.
        constexpr V north[]={{-181.,ground+.082,-134.},{-167.8,ground+.082,-107.7},{-111.4,ground+.082,-87.41}};
        plantBuilding(north[j],j==1?17.62:15.,j==1?4.677:6.246,j==2?18.41:24.7,j?linen:cement);
    }
}
inline void cryoTank(V p,double r){
    if(!detail)Sightlines::add(base*p,r*2.,r*2.,r*2.+4.92);
    V center=p+Y*(r+4.014);
    ellipsoid(center,{r,r,r},ivory.as(STEEL),detail?48:19,detail?24:11);
    if(detail){
        torus(center,r,.108,trim,56);
        torus(center+Y*(r*.792),r*.617,.096,steel,44);
    }
    cylinder(r-.47,r+.21,r*.311,trim,24,center);
    cylinder(r+.21,r+.68,r*.21,ivory,24,center);
    for(int i=0;i<10;i++){
        V a=polar(i*TAU/10,r*.688);
        tube(p+a,p+a+Y*(r*.54+4.23),.241,zinc);
        tube(p+a,p+a.rotate(Y,.63)+Y*(r*.55+4.23),.104,iron);
    }
    for(int i=0;i<3;i++){
        V a=p+X*(r+1.224)+Z*(i*.481);
        tube(a,a+Y*(2*r+5.025),.147,zinc);
        tube(a+Y*(2*r+5.025),a+Y*(2*r+5.025)-X*(r+1.224),.143,trim);
    }
    for(int i=0;i<3;i++){
        V a=p+X*(-r-5.217)+Z*(i*7.223);
        cylinder(0,7.56,2.74,linen,19,a);
        ellipsoid(a+Y*7.56,{2.74,.962,2.74},zinc,16,6);
    }
    for(int k=0;k<2;k++)flood(p+Z*((k?1:-1)*(r+6.84)),2*r+8.5,1.38,0.);
}
inline void pipeBridge(V start,V end,int n){
    V side=(end-start).unit().cross(Y);
    for(int i=0;i<4;i++){
        V s=side*(i*.867-1.27)+Y*(i==1?1.91:1.51);
        tube(start+s,end+s,i==1?.54:.316,i%2==1?trim:linen,10);
        if(detail)for(int j=0;j<n;j++){
            V p=mix(start,end,(j+.51)/n);
            tube(p+s,p+s+(end-start)*.0017,i==1?.599:.384,zinc,9);
        }
    }
    for(int j=0;j<=n;j++){
        V p=mix(start,end,double(j)/n);
        box(p+Y*.387,{1.228,.774,1.268},cement);
        beam(p-side*2.11+Y*.87,p+side*2.11+Y*.87,.34,.32,plating,Y);
        for(int k=-1;k<=1;k+=2){
            V c=p+side*(k*1.847);
            tube(c,c+Y*1.714,.102,iron);
        }
    }
}
} // namespace Mesh
#include "perimeter.hpp"
#include "nose_shell.hpp"
#include "support.hpp"
#include "yard.hpp"
#include "skyline.hpp"
namespace Mesh {
inline void aerialHardware(int part){
    // Keep the launcher silhouette, piping runs and structural spans.
    // At the switch distance a 0.25 m² facet projects to less than
    // 0.01 square pixel. Reuse the original normals and UV coordinates.
    const auto &src=parts[part][0];
    Batch &dest=parts[part][aerialLevel];
    dest.start=ni;
    auto point=[](u32 i){auto &v=vertices[i];return V{v.x,v.y,v.z};};
    for(int k=src.start;k<src.start+src.solid;k+=3){
        u32 a=indices[k],b=indices[k+1],c=indices[k+2];
        V x=point(b)-point(a),y=point(c)-point(a);
        if(x.cross(y).len2()>.25||mx(x.len2(),mx(y.len2(),(x-y).len2()))>100.)tri(a,b,c);
    }
    dest.solid=ni-dest.start;
    for(int k=src.start+src.solid;k<src.start+src.size;k+=3)
        tri(indices[k],indices[k+1],indices[k+2]);
    dest.size=ni-dest.start;
    reach[part][aerialLevel]=reach[part][0];
}
inline void buildGround(){
    Sightlines::count=0;
    for(int k=2;k>=0;k--){
        begin(TRENCH,k);mound();finish();
        begin(LAUNCHER,k);launchPlatform();fittings();
        if(detail)for(int i=20;i<49;i++)delugeFitting(i);
        finish();
        begin(TOWER_BASE,k);lut();finish();
        begin(TOWER_PIPES,k);gantryPipes();finish();
        begin(CRANE,k);crane();noseRetrieval();finish();
        begin(NOSE_SHELL,k);splitCover();finish();
        begin(RETRIEVAL,k);cylinder(0.,1.,.0067,linen,detail==2?8:5,{},false);finish();
        begin(TSM,k);mastBase();finish();
        begin(TAIL_CARRIER,k);tailCarrier();finish();
        begin(TAIL_VISOR,k);tailVisor();finish();
        begin(HOLD_STAND,k);holdStand();finish();
        begin(HOLD_ARM,k);holdArm();finish();
        begin(HOLD_COVER,k);holdCover();finish();
        for(int i=0;i<9;i++){
            begin(ARM0+i,k);arm(i);finish();
            begin(PLATE0+i,k);carrier(i);finish();
        }
        begin(UTILITIES,k);groundEquipment();siteDetails();yardServices();finish();
        begin(TANK_FARM,k);
        cryoTank({368.,ground,-224.},11.91);
        cryoTank({-377.,ground,-242.},11.34);
        for(int side=-1;side<=1;side+=2){
            pipeBridge({98.*side,ground,76.},{98.*side,ground,-118.},19);
            V tie=side>0?V{357.,ground,-218.}:V{-366.,ground,-237.};
            pipeBridge({98.*side,ground,-118.},tie,28);
            pipeBridge({98.*side,ground,-44.},{46.*side,ground,-44.},6);
        }
        finish();
        if(k==0){begin(PAD_GROUND,k);landscape();finish();
            begin(FAR,k);distant();causeway();finish();}
        if(k<=1){begin(VEG,k);Habitat::vegetation();finish();}
    }
    for(int part=0;part<PARTS;part++)if(aerialPart(part))aerialHardware(part);
}
} // namespace Mesh
