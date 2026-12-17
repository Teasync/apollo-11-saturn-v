#pragma once
// Additional geometry just outside the vehicle and the mobile launcher.
namespace Mesh {
constexpr Material cladding(0xbec0b9,HANGAR),roof(0x898c8c,TAR),
    ribSteel(0x989998,HANGAR),soot(0x363633,GRAVEL),sand(0xaaa493,GRAVEL),
    hazardYellow(0xe19e21,STEEL),sealant(0x343531,GRAPHITE);
inline void placard(V p,V dx,V dy,int id,Material paint=ivory){
    double q=id==9?1.:id==10?1.:id==6?.196:.385;
    double s=(id%4+.5)/4.,t=(id/4+.5)/4.;
    face(p-dx+dy,p+dx+dy,p+dx-dy,p-dx-dy,paint.as(DECAL),s-.121,t-.124*q,s+.121,t+.124*q);
}
inline void safetyGrid(V p,V across,double length,double width){
    V d=across.cross(Y);
    obb(p,across*length,d*width,Y*.081,grid);
    for(int i=-1;i<=1;i+=2){
        V edge=p+d*(width*i);
        beam(edge-across*length,edge+across*length,.19,.23,steel,Y);
        rails(edge-across*length,edge+across*length,1.07,ochre,1.6);
    }
}
inline void fittings(){
    // Vertical service risers, elbows, ducts, hangers and catwalks on the
    // pad-facing walls, visible from the long-lens and detail stations.
    Rng rng{9562};
    for(int side=-1;side<=1;side+=2){
        V s=X*side;
        for(int i=0;i<5;i++){
            double z=-10.76+i*10.2;
            V foot=s*21.86+Z*z+Y*apron;
            box(foot+Y*.28,{2.865,.614,2.03},cement);
            box(foot+Y*1.799,{1.155,3.031,1.444},iron);
            for(int j=0;j<4;j++){
                V c=foot+s*(.212+.241*(j%2))+Z*(j*.353-.416);
                V u=c+Y*(-apron-1.06+.21*j);
                Material pipe=j==1?primer:j==2?zinc:trim;
                tube(c,u,j==1?.171:.139,pipe,7);
                tube(u,u-s*1.761,.14,pipe,7);
                if(detail)for(int k=1;k<6;k++){
                    V a=c+Y*(k*2.071);
                    tube(a,a+Y*.131,.207,plating,7);
                }
            }
            if(i!=4){
                V mid=foot+Z*5.1+Y*(-apron-4.62);
                safetyGrid(mid,Z,4.33,.59);
                if(detail){
                    for(int j=-1;j<=1;j+=2){
                        V a=mid+Z*(3.63*j);
                        beam(a+s*.624,a-Y*1.671-s*1.24,.115,.114,iron);
                    }
                }
                box(mid+Y*1.24-s*.734,{1.13,1.49,1.94},i%2?plating:girder);
                if(detail){
                    for(int k=0;k<7;k++)box(mid+Y*(.84+k*.14)-s*.137,{.102,.072,1.66},trim);
                }
            }
            if(detail){
                for(int k=0;k<6;k++){
                    V p=foot+Y*(4.33+.586*k);
                    beam(p-s*.891,p+s*.821,.086,.123,zinc,Z);
                }
                for(int j=0;j<3;j++){
                    V start=foot+Y*(10.21+j*.277)+s*.234;
                    V end=start-s*.211-Y*1.33+Z*rng.get(2.,6.);
                    cable(start,end,V{.1,-1.,.2}*rng.get(.7,2.5),.057,seal,8);
                }
            }
        }
        // Red cabinets, utility outlets and tie-downs on both long sides.
        for(int k=0;k<9;k++){
            V c=s*18.72+Z*(-10.95+k*5.344)+Y*.612;
            box(c,{.867,1.303,1.03},k%4==0?primer:plating);
            box(c+Y*.703,{1.,.111,1.18},k%4==0?coral:zinc);
            box(c+s*.465,{.073,.8,.742},k%4?dock:rust);
            if(detail){
                tube(c+Y*.716,c+Y*1.386,.063,trim);
                tube(c-Y*.296,c+Y*.351,.049,silver);
                V b=c-s*1.076;
                cable(c,b-Y*.494,s*.186-Y*.43,.077,carbon);
            }
        }
        V landing=s*17.12+Z*9.54;
        for(int k=0;k<6;k++){
            V a=landing-s*(.365*k)-Z*13.+Y*(.21+.19*(k%2));
            tube(a,a+Z*25.,k%3==0?.176:.129,k==1?red:zinc);
            if(detail){
                for(int j=0;j<=5;j++){
                    V q=a+Z*(j*4.69);
                    tube(q,q+Z*.169,k%3==0?.2:.17,iron);
                    if(k==1)torus(q+Y*.35,.174,.03,red,10,4,X);
                }
            }
        }
    }
    for(int k=-1;k<=1;k+=2){
        double y=-4.43,z=k<0?-13.284:36.27;
        for(int j=0;j<4;j++){
            double d=y+j*.471;
            V a{-17.81,d,z+k*.209};
            tube(a,a+X*35.57,j==1?.196:.144,j==1?steel:plating);
            if(detail)for(int b=0;b<10;b++){
                V left=a+X*(.78+b*3.52);
                tube(left,left+X*.19,j==1?.223:.191,trim);
                if(!j)beam(left-Y*.44,left+Y*1.99,.132,.146,girder);
            }
        }
        for(int s=-1;s<=1;s+=2){
            V p{12.1*s,apron,z+3.31*k};
            safetyGrid(p+Y*5.204,X,3.7,1.369);
            box(p+Y*2.1,{3.471,4.268,1.251},ribSteel);
            for(int a=-1;a<=1;a+=2){
                for(int b=-1;b<=1;b+=2){
                    V foot=p+X*(a*3.45)+Z*(b*1.149);
                    beam(foot,foot+Y*5.308,.223,.252,dock);
                    beam(foot+Y*.33,foot+Y*4.891-Z*(2.28*b),.154,.18,zinc);
                }
            }
            if(k<0){
                V b=p-X*(1.71*s)+Y*5.225;
                stairs(b,b-Z*8.27+Y*8.221,X,1.721,steel);
                safetyGrid(b-Z*8.27+Y*8.2,Z,1.262,1.27);
                for(int a=-1;a<=1;a+=2){
                    V foot=b-Z*7.731+X*(a*1.031);
                    beam(foot-Y*5.204,foot+Y*8.34,.26,.28,steel);
                    beam(foot-Y*1.44,foot+Y*7.829-X*(a*2.062),.214,.213,girder);
                }
                safetyGrid(b-Z*2.42+Y*8.2,Z,6.11,.717);
                V c=p+X*(s*2.74);
                stairs(c-Z*7.031-Y*.072,c+Y*5.24,X,1.51,dock);
            }
        }
    }
    // Five pipe and electrical runs leave the launcher's south side.
    for(int k=0;k<5;k++){
        V p{14.761+k*.542,apron+.511,29.147};
        tube(p,p+Z*24.46,.206,trim);
        tube(p,p+Y*7.831,.202,plating);
        tube(p+Z*24.46,p+Z*24.46+X*16.761,.204,steel);
    }
    box({-.018,-2.165,-13.793},{4.663,2.603,.224},linen);
    placard({-.018,-2.165,-13.923},-X*1.779,Y*1.042,PAD_NUM);
}


// Utility equipment and parked support vehicles give the eye familiar
// measurements. Nothing moves inside the cleared perimeter on launch day.
inline void wheel(V c,double r){
    int n=detail?10:6;
    tube(c-X*.135,c+X*.135,r,carbon,n,true);
    tube(c-X*.148,c+X*.148,r*.626,plating,n,true);
    if(detail)tube(c-X*.18,c+X*.18,r*.286,steel,n,true);
}
inline void van(V p,double yaw,Material paint,int cargo=0){
    auto prev=base;base=prev.then(p,Basis::around(Y,yaw));
    box({0,.503,0},{1.932,.538,4.974},paint);
    box({0,.83,-1.786},{1.861,.359,1.289},paint);
    box({0,1.26,-.492},{1.78,.868,1.413},paint);
    box({0,1.392,-.513},{1.816,.531,1.446},window);
    box({0,1.731,-.492},{1.837,.164,1.451},paint);
    if(cargo){
        // Same wheelbase, either an enclosed utility box or a station
        // wagon with the roof carried back to the tailgate.
        double h=cargo==1?1.701:2.137;
        box({0,.953,1.273},{1.86,.474,2.255},paint);
        box({0,.5*(1.164+h),1.275},{1.801,h-1.164,2.177},cargo==1?window:paint);
        if(cargo==1&&detail)for(int s=-1;s<=1;s+=2)for(int i=0;i<3;i++)
            box({s*.892,1.431,.369+i*.916},{.078,.599,.107},paint);
        box({0,h+.063,1.273},{1.879,.152,2.255},paint);
    }else{
        box({0,1.038,1.23},{1.817,.52,2.081},paint);
        if(detail)box({0,1.303,1.29},{1.612,.065,1.837},dock);
    }
    box({0,.644,-2.511},{1.924,.446,.106},iron);
    for(int k=-1;k<=1;k+=2){
        wheel({k*.88,.385,1.51},.39);
        wheel({k*.88,.385,-1.637},.39);
        if(detail){
            box({k*.944,1.185,-.878},{.253,.212,.166},trim);
            box({k*.75,.77,-2.613},{.29,.194,.098},linen);
            box({k*.831,.756,2.527},{.181,.193,.092},primer);
            box({k*.923,1.382,-.966},{.076,.461,.091},paint);
        }
    }
    if(detail){
        box({0,.388,-2.619},{2.012,.16,.123},zinc);
        box({0,.644,-2.581},{1.103,.275,.113},carbon);
        box({0,.49,-2.716},{.414,.173,.063},ivory);
        box({0,1.118,-1.168},{1.917,.084,.119},zinc);
        if(cargo==2){
            box({0,1.529,2.369},{.896,.382,.089},window);
            box({0,1.95,2.362},{.1,.1,.083},primer);
        }
    }
    base=prev;
}
inline void trailer(V p,double yaw,double depth,int id){
    auto prev=base;base=prev.then(p,Basis::around(Y,yaw));
    Material wall=id%3?Material(0xd9d7c9,HANGAR):cladding;
    box({0,.539,0},{2.277,.317,depth-.328},iron);
    box({0,2.1,0},{2.708,2.845,depth},wall);
    box({0,3.539,0},{2.783,.143,depth+.154},roof);
    for(int k=-1;k<=1;k+=2){
        wheel({1.192*k,.412,-1.61},.412);wheel({1.192*k,.412,-.572},.412);
        box({k*1.323,1.15,0},{.125,.176,depth+.03},plating);
        for(int b=-1;b<=1;b+=2){
            V u{k*1.092,.42,b*(depth*.5-.589)};
            box(u,{.165,.838,.127},plating);
            V w{k*1.387,2.56,(b*depth*.296)};
            box(w,{.085,.813,1.413},iron);
            box(w+X*(k*.048),{.066,.72,1.3},window);
            if(detail)box(w+X*(k*.048)+Y*.42,{.35,.088,1.56},trim);
        }
    }
    V door{.419,1.716,-depth*.5};
    box(door,{1.161,2.135,.194},iron);box(door-Z*.09,{1.056,2.04,.078},cladding);
    box(door+Y*.521-Z*.131,{.633,.381,.094},window);
    box(door-X*1.143,{.596,.753,.418},id%2?iron:primer);
    if(detail){
        tube(door+X*.636,door+X*.636+Y*1.974,.042,steel);
        box({0,3.881,depth*.21},{1.015,.612,1.166},plating);
        if(id%3==0)tube({.81,3.51,-2.11},{.81,6.18,-2.11},.042,zinc);
    }
    base=prev;
}
inline void siteDetails(){
    // Pad mounds, distribution boxes, pipes at the side of the trench.
    for(int k=-1;k<=1;k+=2){
        for(int i=0;i<13;i++){
            V foot{(14.37+1.25*(i%2))*k,apron,-59.3+i*10.1};
            if(foot.z>-15.&&foot.z<40.)continue;
            box(foot+Y*.248,{2.08,.521,3.396},pebble);
            box(foot+Y*.921,{1.371,1.65,2.016},dock);
            box(foot+Y*1.823,{1.417,.161,2.103},steel);
            cylinder(.41,2.01,.201,i%2?vermilion:bronze,8,foot+X*.932);
        }
        for(int j=0;j<2;j++){
            V a{62.963*k,apron+.06,j?10.69:-65.};
            V b=a+Z*(j?62.246:58.114);
            rails(a,b,1.037,zinc,2.268,.043);
            V u=a-X*(k*1.748);
            box(u+Y*.051+Z*21.,{.852,.104,42.},pebble);
            for(int i=0;i<7;i++){
                V p=mix(a,b,(i+.5)/7.);
                box(p-X*(.976*k)+Y*.53,{.768,1.066,1.113},i%3?zinc:primer);
                tube(p,p+Y*2.664,.047,iron);
                box(p+Y*2.721,{.341,.129,.36},linen);
            }
        }
        V a{(k*53.88),apron,15.083};
        tube(a,a+Y*18.34,.166,plating);
        box(a+Y*17.714,{1.162,.912,.86},zinc);
        box(a+Y*17.709-X*(k*.53),{.33,.661,.716},iron);
        tube(a+Y*18.34,a+Y*22.786,.062,trim);
        V b{64.13*k,apron,-42.387};
        V c{93.6*k,ground,-42.387};
        for(int i=0;i<7;i++){
            V d=Z*(i*.831)+Y*.789;
            auto metalPipe=i%2?plating:trim;
            tube(c+d,b+d,.279,metalPipe);
            tube(b+d,b+d-X*(12.114*k),.279,metalPipe);
            tube(c+d,c+d+X*(9.9*k),.279,metalPipe);
            if(detail)for(int r=0;r<5;r++){
                V p=mix(b,c,r*.217)+d;
                tube(p,p+(c-b)*.011,.331,dock);
            }
        }
        for(int i=0;i<9;i++){
            V p{95.*k,ground,-39.8+i*12.21};
            tube(p,p+Y*3.89,.061,iron);
            box(p+Y*3.91,{.781,.201,.532},zinc);
        }
        for(int i=0;i<11;i++){
            V p{134.31,ground+.092,i*6.51-36.4};
            if(k>0){
                if(i>=2&&i<10)continue;
                p.z=i<2?-33.02+i*7.443:31.186;
            }else p.x=-146.;
            trailer(p,i==0?PI*1.507:PI*.5,9.2+(i%3),i);
        }
    }
    for(int i=0;i<13;i++){
        V p{27.+i*5.16,ground+.092,131.8};
        trailer(p,PI,i%3==1?10.918:8.41,i);
    }
    Rng parking{43184};
    for(int i=0;i<10;i++){
        if(i==1||i==6)continue;
        V p{126.7+parking.get(-.39,.37),ground+.092,-82.39+4.84*i+parking.get(-.449,.448)};
        Material paint=i==2?ribSteel:i%3?Material(0xe8e7de,STEEL):Material(0xd5d2ba,STEEL);
        van(p,(i<2||i==5||i==9?.5:-.5)*PI+parking.get(-.153,.153),paint,(i+1)%3);
    }
    for(int i=0;i<6;i++){
        van({26.+i*3.717,ground+.093,145.56},i*.139,i==1?primer:linen,i%3);
    }
    for(int i=0;i<6;i++){
        if(i==2||i==4)continue;
        V q{126.+parking.get(-1.74,1.32),ground+.093,45.+i*4.447};
        van(q,i==3||i==4?-.127+PI*.47:-PI*.56,i==1?ribSteel:linen,i%3);
    }
    for(int i=0;i<4;i++){
        V p{48.,apron,-41.+i*31.433};
        p.y+=.245;
        box(p,{2.08,.49,5.22},plating);
        for(int j=0;j<3;j++){
            V a=p-X*.948+Z*(j*1.46-1.72);
            V b=a+X*1.84;
            tube(a+Y*.84,b+Y*.84,.535,linen,detail?28:10,true);
            if(detail){
                tube(a+Y*.84-X*.36,b+Y*.84,.14,red,7,true);
                tube(b+Y*.84,b+Y*1.86,.066,zinc);
                tube(b+Y*1.86,b+Y*1.86+Z*1.54,.066,plating);
            }
        }
    }
}

} // namespace Mesh
