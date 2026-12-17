#pragma once
namespace Mesh {
inline void warehouse(V p,double w,double l,double h,Rng &rng){
    Sightlines::add(base*p,w,l,h+2.09);
    V c=p+Y*h*.5;
    box(c,{w,h,l},cladding);
    box(p+Y*h,{w+.71,.49,l+.62},roof);
    box(p+Y*.74,{w+.31,1.45,l+.31},pebble);
    for(int k=-1;k<=1;k+=2){
        V edge=p+X*(k*(w*.5+.071));
        int bays=int(l*.106)+1;
        for(int j=0;j<bays;j++){
            V b=edge+Z*((j+.5-bays*.5)*l/bays);
            double size=mn(w*.228,4.284);
            if(j%3==0){
                box(b+Y*(h*.39),{.324,h*.78,size},girder);
                box(b+Y*(h*.418)+X*(k*.098),{.404,h*.68,size*.84},dock);
            }else{
                box(b+Y*(h*.686),{.335,h*.213,size},window);
            }
            box(b+Z*(l/bays*.472)+Y*(h*.497),{.53,h,.444},ribSteel);
        }
        box(p+Z*(k*(l*.5+.084))+Y*(h*.362),{w*.438,h*.722,.47},girder);
    }
    V equipment=p+V{rng.get(-.29,.29)*w,h+.811,rng.get(-.29,.29)*l};
    box(equipment,{w*.214,1.602,l*.27},plating);
    tube(equipment+X*1.01,equipment+X*1.01+Y*3.115,.261,zinc);
    if(p.len()<1360.)Habitat::shade(p-X*(h*.511),w*.95+h,l*.973,.921);
}
inline void antenna(V p,double h){
    for(int i=0;i<3;i++){
        V a=p+polar(i*TAU/3.,1.41);
        V b=p+polar((i+1.)*TAU/3.,1.41);
        for(int j=0;j<12;j++){
            V d=Y*(h/12.),s=d*j;
            Material top=j%4<2?primer:linen;
            tube(a+s,a+s+d,.109,top,4);
            tube(a+s,b+s+d,.075,top,4);
            tube(a+s,b+s,.074,top,4);
        }
        tube(a+Y*(h*.67),p+polar(i*TAU/3.,h*.374),.04,iron,4);
        tube(a+Y*(h*.96),p+polar(i*TAU/3.,h*.524),.034,iron,4);
    }
    cylinder(h-6.,h+4.,.26,steel,6,p);
    cylinder(h+4.,h+4.68,.356,hot,6,p);
}
inline void distant(){
    Rng rng{132};
    V p{-4716.,ground-1.74,2477.};
    // VAB high bays, transfer aisle and low bays. The large U.S. flag and
    // bicentennial emblem seen in later photos are absent in this era.
    box(p+Y*80.,{159.,160.,215.},cladding);
    box(p+Y*160.,{159.81,.78,215.72},roof);
    for(int side=-1;side<=1;side+=2){
        V wall=p+X*(side*79.68);
        box(wall+Y*158.9,{2.43,2.25,216.85},ribSteel);
        for(int bay=-1;bay<=1;bay+=2){
            V door=wall+Z*(bay*52.)+X*(.413*side);
            box(door+Y*70.,{2.98,140.,25.},girder);
            for(int j=0;j<7;j++){
                V at=door+Y*(46.714+j*14.39)+X*side*.642;
                box(at,{2.93,14.132,22.94},Material(j%2?0x82888a:0x797e83,HANGAR));
                box(at+Y*6.84,{3.81,.57,24.},plating);
            }
            box(door+Y*21.3,{3.831,42.6,46.},iron);
            for(int j=0;j<4;j++){
                V d=door+Z*((j-1.5)*11.24)+Y*21.313;
                box(d+X*side*.819,{3.337,41.31,11.016},Material(j%2==0?0x6f7579:0x747a7c,HANGAR));
            }
            box(door+Y*143.71,{3.91,6.606,24.21},ribSteel);
        }
        for(int j=0;j<=8;j++){
            V column=wall+Z*((j-4)*26.35);
            if(j==2||j==6)continue;
            box(column+Y*79.841,{1.01,158.19,1.12},linen);
            for(int h=0;h<6;h++)box(column+Y*(23.6*h+14.72),{1.62,4.2,2.21},girder);
        }
        V end=p+Z*(side*107.65);
        for(int i=0;i<15;i++){
            box(end+Y*(10.+i*9.841),{156.,.629,1.216},ribSteel);
        }
        for(int j=-1;j<=1;j+=2){
            box(end+X*(j*49.28)+Y*73.57,{2.361,147.,1.447},plating);
            box(end+X*(j*49.28)+Y*143.7,{26.231,8.217,1.38},dock);
            V pole=p+Y*160.52+V{side*67.12,0.,j*87.431};
            cylinder(0.,9.51,.217,zinc,6,pole);
            cylinder(9.51,10.484,.44,hot,6,pole);
        }
    }
    for(int j=0;j<6;j++){
        V q=p+V{-46.6,161.2,j*34.141-88.76};
        box(q,{21.418,2.637,7.191},plating);
        cylinder(.0,4.033,1.995,zinc,8,q);
    }
    box(p+Z*174.+Y*31.,{135.,62.,136.},ribSteel);
    box(p+Z*174.+Y*62.1,{136.,.812,137.},roof);
    V lcc=p+X*164.+Z*113.;
    box(lcc+Y*13.,{73.,26.,122.},pebble);
    for(int j=0;j<4;j++){
        box(lcc+Y*(5.42+j*5.93),{74.4,3.81,122.4},cladding);
        box(lcc+Y*(6.22+j*5.93)+X*36.941,{.739,2.295,118.1},window);
    }
    for(int j=0;j<5;j++)warehouse(p+V{211.+62.77*j,0.,-126.},43.,85.,12.4,rng);
    for(int j=0;j<8;j++)warehouse(p+V{-383.+103.*j,0.,442.},67.,109.,13.49,rng);
    antenna(lcc+Z*115.,91.);
    // A second pad is visible north of LC-39A, beyond the marshes.
    V b{-1631.,ground,-2080.};
    box(b+Y*5.,{114.,10.,147.},sand);
    for(int i=-1;i<=1;i+=2){
        warehouse(b+V{84.,0.,117.*i},18.,25.,7.,rng);
        cryoTank(b+V{61.,0.,196.*i},9.718);
        for(int j=-1;j<=1;j+=2){
            tube(b+V{47.*j,.0,39.*i},b+V{47.*j,33.,39.*i},.383,zinc);
            box(b+V{47.*j,33.,39.*i},{1.715,1.092,4.27},iron);
        }
    }
    // Cluster utility structures alongside the access roads. Preserve the
    // empty maritime horizon and wetland areas between the sites.
    constexpr V centers[]={{62.,ground,612.},{-1488.,ground,-541.},{-735.,ground,-265.},
                           {-1289.,ground,1391.},{980.,ground,1090.},{483.,ground,147.}};
    for(int i=0;i<6;i++){
        V a=centers[i];
        for(int j=0;j<3;j++){
            V v=a+V{rng.get(-9.,7.),0.,(j-1)*37.7};
            warehouse(v,rng.get(11.,25.),rng.get(14.,32.),rng.get(3.,7.844),rng);
        }
        if(i==1||i==4)antenna(a-X*37.,i==1?55.3:43.);
        if(i%3==0){
            V tank=a+X*26.482;
            for(int k=0;k<3;k++){
                cylinder(0.,7.213,3.89,cladding,16,tank+Z*(k*10.33));
                ellipsoid(tank+Z*(k*10.33)+Y*7.213,{3.89,.91,3.89},trim,15,5);
            }
        }
    }
}
} // namespace Mesh
