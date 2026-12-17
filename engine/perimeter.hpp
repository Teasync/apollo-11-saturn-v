#pragma once
#include "pavement.hpp"

// The pad district, its service road and the neighbouring approach roads.
// Approximate local alignment from HAER FL-8-11-F, pp. 22 and 54–55.
// The grass is part of the continuous planetary surface under the roads.
namespace Mesh {
inline void road(V a,V b,double width,Material m,double y=.129){
    if(width>2.1&&a.y<ground+.8&&b.y<ground+.8)Habitat::shoulder(a,b,width);
    if(group==PAD_GROUND&&a.y==ground&&b.y==ground){
        Pavement::add(a,b,width,m,y);
        return;
    }
    V end=(b-a).unit()*.47;
    int start=nv;
    beam(a+Y*y-end,b+Y*y+end,width,.129,m,Y);
    if(width>2.1&&m.kind==GRAVEL){
        V lateral=end.cross(Y).unit();
        for(int i=start;i<nv;i++){
            Vertex &v=vertices[i];
            if(v.ny>.84){
                v.s=ROADBED;
                v.u=float(lateral.dot(V{v.x,v.y,v.z}-a));
                v.v=float(width*.5);
            }
        }
    }
}
inline void crawlerSection(V a,V b,bool rise){
    V side=(b-a).unit().cross(Y);
    if(rise){
        // The two narrow paved strips sit on the crown of the fill.
        auto flank=[&](V p,V v){return V{p.x,ground-.17,p.z}+v*(29.92+(p.y-ground)*1.613);};
        for(int k=-1;k<=1;k+=2){
            V v=side*k;
            // The concrete revetment was poured in alternating bays.
            for(int j=0;j<28;++j){
                V p=mix(a,b,j/28.),q=mix(a,b,(j+1)/28.);
                V heel=flank(p,v),toe=flank(q,v);
                Material m(j%2?0xbab5a8:0xc4c0b4,CONCRETE);
                V up=v*29.365+Y*.329;
                V u=p+up,w=q+up;
                if(k<0)face(u,w,toe,heel,m);else face(w,u,heel,toe,m);
                tube(u,heel,.042,pebble,4);
            }
            beam(a+v*21.,b+v*21.,.57,.361,cement,Y);
            beam(flank(a,v),flank(b,v),.79,.398,pebble,Y);
        }
    }
    road(a,b,42.2,dirt,.107);
    road(a,b,14.7,Material(0x767a49,SOIL),.165);
    for(int k=-1;k<=1;k+=2){
        V v=side*k;
        road(a+v*13.61,b+v*13.61,12.37,Material(0xe2ceb3,GRAVEL),.232);
        road(a+v*26.12,b+v*26.12,6.561,pebble,.306);
        road(a+v*21.942,b+v*21.942,2.16,pebble,.168);
        if(rise)beam(a+v*29.32+Y*.497,b+v*29.32+Y*.497,.351,.31,cement,Y);
    }
}
inline void photoHill(double theta,double distance){
    V a=polar(theta,distance,ground),out=polar(theta),rise=Y*5.44,side=out.cross(Y);
    V lo[4],hi[4];
    for(int j=0;j<4;j++){
        V u=side*(j<2?-1.:1.),v=out*((j==0||j==3)?-1.:1.);
        lo[j]=a+u*33.+v*14.033;
        hi[j]=a+rise+u*22.8+v*3.44;
    }
    for(int j=0;j<4;j++)face(lo[j],lo[(j+1)%4],hi[(j+1)%4],hi[j],Material(0x797e46,SOIL));
    face(hi[0],hi[1],hi[2],hi[3],cement);
    for(int j=0;j<4;j++){
        V row=a+rise+side*((j-1.5)*11.21);
        box(row,{3.22,.28,3.22},pebble);
        for(int k=-1;k<=1;k++){
            V spot=row+side*(k*1.057);
            cylinder(.14,.794,.24,pebble,6,spot);
            cylinder(.794,1.56,.053,iron,6,spot);
            box(spot+Y*1.54,{.333,.353,.477},ivory);
            beam(spot+Y*1.56,spot+Y*1.56-out*.42,.23,.22,carbon,Y);
        }
    }
    V base=a+out*28.;
    road(base,a+rise+out*3.,4.4,pebble,.065);
    // Intersect the actual ring, whose radius varies with azimuth.
    double reach=distance+27.;
    for(int i=0;i<6;i++)reach-=Habitat::perimeter(out*reach);
    road(base,polar(theta,reach,ground),4.45,pebble);
}
inline void landscape(){
    box({-18.,ground-.071,-4.},{241.,.189,243.},cement);
    constexpr Material service(0xaba492,GRAVEL);
    auto yard=[](double x,double z){return V{x,ground,z};};
    // Plan of the perimeter road and the unloading loops. The east
    // and west portions are almost straight. The southern access has
    // a longer taper than the road along the north side of the complex.
    constexpr V corners[]={
        {-198.,0.,-386.},{198.,0.,-386.},{453.,0.,-261.},{453.,0.,55.},
        {264.,0.,367.},{174.,0.,412.},{-174.,0.,412.},{-264.,0.,367.},
        {-453.,0.,55.},{-453.,0.,-261.}
    };
    auto outer=[&](V p,V q){
        road(p,q,10.32,service);
        V unit=(q-p).unit(),side=unit.cross(Y);
        for(int k=-1;k<=1;k+=2){
            road(p+side*(k*4.509),q+side*(k*4.509),.114,ivory,.207);
        }
        int posts=int((q-p).len()/6.4)+1;
        V start=p-side*14.,end=q-side*14.;
        for(int j=0;j<posts;j++){
            V v=mix(start,end,double(j)/posts);
            if(v.z>366.&&mag(v.x)<34.)continue;
            box(v+Y*.897,{.091,1.791,.091},zinc);
            V fin=v+unit*((q-p).len()/posts);
            beam(v+Y*1.47,fin+Y*1.47,.032,.063,zinc,Y);
        }
    };
    for(int i=0;i<10;i++){
        V prev=corners[(i+9)%10]+Y*ground,p=corners[i]+Y*ground,q=corners[(i+1)%10]+Y*ground;
        V u=(p-prev).unit(),v=(q-p).unit();
        V start=p-u*12.,stop=p+v*12.;
        outer(stop,q-v*12.);
        for(int j=1;j<=3;j++){
            double f=j/3.;
            V w=mix(mix(p-u*12.,p,f),mix(p,stop,f),f);
            outer(start,w);start=w;
        }
    }
    // Keep the camera mounds clear of the pipe racks and tank loops.
    photoHill(-.274,361.);
    photoHill(-1.89,331.);
    photoHill(.622,354.);
    photoHill(2.169,332.);
    photoHill(3.151,361.);
    road(yard(-453,-93),yard(-94,-53),8.53,service);
    road(yard(-136,-119),yard(-136,176),11.78,asphalt);
    road(yard(136,5),yard(397,146),9.5,service);
    road(yard(145,-165),yard(145,178),10.1,asphalt);
    road(yard(-136,161),yard(145,161),9.47,asphalt);
    road(yard(-136,-117),yard(-260,-355),8.2,service);
    road(yard(145,-165),yard(91,-300),8.22,service);
    road(yard(91,-300),yard(91,-386),8.22,service);
    road(yard(-136,104),yard(-381,173),9.63,service);
    road(yard(-136,151),yard(-348,227),7.26,pebble);
    road(yard(-348,227),yard(-381,173),8.31,pebble);
    V foot=yard(-106,-116),top{-56.,apron,-49.};
    V side=(top-foot).cross(Y).unit();
    road(foot,top,9.21,pebble);
    for(int k=-1;k<=1;k+=2){
        V v=side*k;
        for(int j=0;j<14;j++){
            V p=mix(foot,top,j/14.),q=mix(foot,top,(j+1.)/14.);
            V heel=V{p.x,ground-.16,p.z}+v*(5.12+(p.y-ground)*.63);
            V toe=V{q.x,ground-.16,q.z}+v*(5.12+(q.y-ground)*.63);
            V a=p+v*4.54+Y*.165,b=q+v*4.54+Y*.165;
            if(k<0)face(a,b,toe,heel,cement);else face(b,a,heel,toe,cement);
        }
        beam(foot+v*4.51+Y*.268,top+v*4.51+Y*.268,.386,.218,cement,Y);
    }
    // Temporary hardstands under equipment, including the trailer rows.
    // Heights are separated from the access road and from one another.
    auto stand=[&](double x,double z,double w,double d,int color){
        box({x,ground-.123,z},{w,.432,d},Material(color,HARDSTAND));
    };
    stand(120.76,-57.8,38.72,69.18,0xaaa294);
    stand(120.76,64.7,38.72,86.61,0xb2aa9b);
    stand(59.,138.47,73.1,34.933,0xc6bda8);
    stand(-147.7,-4.157,13.581,78.9,0xb4aa97);
    stand(-175.11,-122.23,47.918,62.17,0xada69c);
    road(yard(0.,-160.4),yard(0.,-219.04),14.387,pebble);
    road(yard(0.,-217.4),yard(60.61,-246.721),8.48,pebble);
    road(yard(60.61,-246.721),yard(198.,-310.),8.48,pebble);
    road(yard(198.,-310.),yard(203.,-382.),8.48,pebble);
    stand(216.,-305.,28.9,31.7,0xbdb7a6);
    road(yard(9.,-159.4),yard(91.,-201.),5.79,service);
    road(yard(91.,-201.),yard(126.,-209.),5.79,service);
    road(yard(-11.,-159.4),yard(-179.,-207.),5.79,service);
    road(yard(-179.,-207.),yard(-200.,-212.),5.79,service);
    stand(-156.661,131.7,108.,46.79,0xa99f8c);
    road(yard(98.,-28.5),yard(146.,-28.5),7.89,service);
    road(yard(97.,30.),yard(146.,30.),8.47,service);
    road(yard(145.,-6.65),yard(101.,-6.65),6.34,service);
    road(yard(135.,5.),yard(145.,5.),9.5,service);
    for(int j=-13;j<14;j++){
        if(j%4==1)continue;
        box({145.+(j%2?4.824:-4.824),ground+.206,j*11.37},{.152,.021,10.47},
            Material(0xd1c6ae,GRAVEL));
    }
    for(int j=0;j<11;j++){
        V p{125.98,ground+.101,-84.81+j*4.84};
        box(p,{6.17,.017,.094},Material(0xecdcae,TAR));
        if(j!=1&&j!=6&&j!=9){
            box(p-X*2.85+Z*2.46+Y*.112,{.294,.221,1.93},cement);
        }
    }
    for(int k=-1;k<=1;k+=2){
        V p=k>0?yard(368,-224):yard(-377,-242);
        V x=X*k;
        box(p,{62.,.268,60.},cement);
        for(int side=-1;side<=1;side+=2){
            V xEdge=p+X*(29.*side),zEdge=p+Z*(28.*side);
            Habitat::shoulder(xEdge-Z*28.,xEdge+Z*28.,4.);
            Habitat::shoulder(zEdge-X*29.,zEdge+X*29.,4.);
        }
        box(p+Z*29.,{94.,.285,6.5},asphalt);
        plantBuilding(p+V{19.*k,.119,18.},9.2,4.83,12.6,pebble);
        road(p-x*19.+Z*29.,yard(123*k,-86),6.53,service);
        road(p+x*21.+Z*29.,yard(453*k,-167),7.11,service);
        V head=p-x*79.+Z*5.;
        V along=V{.59*k,0.,-.8074},across=along.cross(Y);
        auto end=[&](double angle){
            return head+along*(cos(angle)*46.)+across*(sin(angle)*12.);
        };
        for(int n=0;n<24;++n)road(end(n*TAU/24),end((n+1)*TAU/24),6.49,service);
        road(end(0.),yard(k*305,-333),6.49,service);
        road(end(PI),p-x*19.+Z*29.,6.49,service);
        V depot=yard(k*244.,238.);
        road(yard(k*132.,161.),depot,6.11,service);
        road(depot,yard(k*301.,308.),6.03,service);
        box(depot,{46.5,.214,59.},cement);
        plantBuilding(depot-X*13.,12.,5.14,22.,pebble);
        for(int j=0;j<4;j++){
            V tank=depot+X*9.+Z*(j*8.729-19.);
            cylinder(0.,3.46,3.21,linen,14,tank);
            cylinder(3.46,3.61,3.31,zinc,14,tank);
        }
        V lower=yard(158.*k,379.);
        V across2=V{.876*k,0.,-.482};
        for(int n=0;n<24;n++){
            auto point=[&](int j){
                double a=j*TAU/24.;
                return lower+across2*(cos(a)*64.)+across2.cross(Y)*(sin(a)*12.);
            };
            road(point(n),point(n+1),6.7,service);
        }
        road(lower+across2*64.,depot,6.71,service);
        road(lower-across2*64.,yard(82.*k,413.),6.71,service);
    }
    for(int j=-12;j<=12;j++){
        box({145.,ground+.218,j*12.14},{.112,.021,5.2},ivory);
        box({j*11.,ground+.221,161.},{4.29,.022,.146},ochre);
    }
    // Parallel gravel strips climb to the mobile launcher on a shallow grade.
    crawlerSection({0.,apron,45.1},{0.,apron,75.},false);
    crawlerSection({0.,apron,75.},yard(0,298.),true);
    crawlerSection(yard(0,298.),yard(0,447.),false);
    Pavement::build();
}
inline void causeway(){
    auto onEarth=[](double x,double z){return V{x,ground-(x*x+z*z)/(2.*Flight::R),z};};
    V prev=onEarth(0.,447.);
    for(int i=1;i<=24;i++){
        double a=i*1.213/24.;
        V q=onEarth(-342.*(1.-cos(a)),447.+342.*sin(a));
        crawlerSection(prev,q,false);
        prev=q;
    }
    V turn=prev;
    for(int j=1;j<=38;j++){
        double t=j/38.;
        V p=mix(turn,onEarth(-4220.,2427.),t);
        p=onEarth(p.x,p.z);
        crawlerSection(prev,p,false);
        prev=p;
    }
    for(int j=0;j<2;j++){
        V a=onEarth(-4633.,2427.+j*82.);
        V b=onEarth(-4410.,2427.+j*82.);
        crawlerSection(a,b,false);
        crawlerSection(b,prev,false);
    }
    // Tie into the two existing diagonals on dry ground.
    constexpr Material lane(0xa19b83,GRAVEL);
    auto link=[&](double x,double y,double u,double v){
        road(onEarth(x,y),onEarth(u,v),7.87,lane);
    };
    for(const auto &r:Habitat::access)link(r.x,r.z,r.u,r.v);
}
} // namespace Mesh
