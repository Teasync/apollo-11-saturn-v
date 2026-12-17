#pragma once
// Included from complex.hpp after the shared tower materials.
namespace Mesh {
inline void levelBoard(V p,V out,int level){
    V side=Y.cross(out);
    obb(p,out*.051,Y*.424,side*.894,rust);
    obb(p+out*.054,out*.027,Y*.361,side*.831,ivory);
    V q=p+out*.087,dx=side*.731,dy=Y*.352;
    double u=(LEVEL%4+(level%4+.5)/4.)*.25,v=(LEVEL/4+(level/4+.5)/4.)*.25;
    face(q-dx+dy,q+dx+dy,q+dx-dy,q-dx-dy,ivory.as(DECAL),u-.03,v-.03,u+.03,v+.03);
    if(detail>1)for(int k=-1;k<=1;k+=2){
        V b=p+side*(k*.794)+out*.081;
        tube(b-out*.01,b+out*.03,.027,iron,6,true);
    }
}
inline void armRoof(int i,double span,double w){
    if(!detail||i==2){
        box({0,.921,-span*.5+.86},{w*2.,.122,span-1.71},primer);return;
    }
    // S69-38658. A numbered plank, an open lattice above the pipe runs
    // and a grated access path. Vent, cable and hose bundles follow the arm.
    const double sign=i%2?1.:-1.;
    V at{.0,.92,-.097};
    double length=span-1.126;
    V aft=at-Z*length;
    for(int k=-1;k<=1;k+=2){
        double x=w*k;
        beam(at+X*x,aft+X*x,.18,.147,vermilion,X);
        V edge=at+X*(x*.846);
        tube(edge-Y*.112,edge-Z*length-Y*.112,.068,iron,7);
    }
    double line=-sign*(w-.312);
    box({line,.831,-.146-.5*length},{.593,.094,length},grid);
    for(int k=0;k<6;k++){
        V a=mix(at,aft,k/6.),b=mix(at,aft,(k+1)/6.);
        double z=k%2?1.:-1.;
        beam(a-X*w,a+X*w,.108,.099,rust,Z);
        beam(a+X*(w*z),b-X*(w*z),.068,.092,primer,Y);
        if(detail==2){
            V p=a-X*(w*sign*.781);
            box(p,{.164,.138,.11},steel);
            p=a+X*(w*sign*.893)+Y*.055;
            tube(p,p+Y*.061,.043,iron,6,true);
        }
    }
    for(int k=0;k<7;k++){
        V a{-sign*.417+sign*k*.217,.565+.074*(k%2),-.26};
        V b=a-Z*(length-.311);
        const double r=k==0?.154:k==1?.092:k==6?.063:.042;
        Material finish=k==0||k>=4?linen:k==2?cableBlack:iron;
        tube(a,b,r,finish,detail>1?8:5);
        if(detail>1){
            for(int j=0;j<4;j++){
                V q=mix(a,b,.05+j*.289);
                tube(q-Z*.057,q+Z*.057,r+.016,j%2?steel:zinc,6);
            }
            V e=b-Z*.522+Y*(.119*k-.214);
            cable(b,e,Y*.115,r*.846,finish,4,5);
        }
    }
    V m=at-Z*(length*.632)+X*(.672*sign)+Y*.145;
    box(m,{.781,.101,.694},linen);
    V p=m+Y*.056,dx=-X*.318,dy=Z*.318;
    double u=(TOWER_NUM%4+(i%3+.5)/3.)*.25,v=(TOWER_NUM/4+(i/3+.5)/3.)*.25;
    face(p-dx+dy,p+dx+dy,p+dx-dy,p-dx-dy,linen.as(DECAL),
        u-.04,v-.04,u+.04,v+.04);
}

// White Room, LC-39A. The paired outer panels are separated by a
// flexible curtain. NASA 69-HC-717 shows the upper air duct and handrails.
inline void whiteRoom(V end){
    V m=end+Z*1.306;
    Material shell(0xe3e1d5,STEEL),edge(0xb9b9ad,ALUMINUM);
    box(m,{3.245,2.928,3.713},shell);
    box(m+Y*1.461,{3.36,.084,3.753},edge);
    box(m-Y*1.433,{3.328,.14,3.821},edge);
    V front=m-Z*1.869;
    box(front,{.544,2.927,.194},gunmetal);
    V door=front-X*.865;
    box(door,{.853,2.52,.134},trim);
    box(door-Z*.069,{.728,2.311,.049},iron);
    box(door-Z*.089,{.656,2.214,.038},linen);
    box(door-Z*.112-X*.201+Y*.787,{.161,.272,.039},window);
    V hatch=front+X*.976;
    box(hatch,{1.226,2.611,.092},edge);
    box(hatch-Z*.099-Y*.119,{1.123,1.821,.409},aluminized);
    box(hatch-Z*.311-Y*.131,{.93,1.61,.041},linen);
    if(!detail)return;
    for(int k=-1;k<=1;k+=2){
        V s=X*k;
        V wall=m+s*1.637;
        for(int j=-1;j<=1;j+=2){
            box(wall+Z*(1.752*j),{.064,2.944,.168},edge);
            box(wall+Z*(.867*j),{.034,2.906,.041},trim);
            if(j==1)box(front+s*.288+Y*.011,{.059,2.849,.208},edge);
            V p=m+Y*1.53+s*1.378+Z*(1.534*j);
            tube(p,p+Y*.227,.043,steel,7);
            tube(p+Y*.227,p+Y*.227-s*.478,.042,zinc,6);
            box(door-Z*.117-X*.322+Y*(j*.786),{.087,.178,.049},zinc);
            box(hatch-Z*.345+Y*(j*.719),{.96,.028,.03},edge);
        }
        V rail=wall+Y*1.76-s*.202;
        tube(rail-Z*1.544,rail+Z*1.544,.037,steel);
        V boxPos=wall+Z*.703-Y*.678;
        box(boxPos,{.147,.74,1.23},edge);
        for(int q=0;q<8;q++)
            box(boxPos+s*.078+Y*(q*.076-.243),{.055,.023,1.043},iron);
        if(k==1)tube(door+X*.239-Z*.19,door+X*.031-Z*.19,.026,iron,6);
        V point=m+Z*1.135+Y*1.671+s*.697;
        box(point,{1.043,.392,1.316},edge);
        box(point+Y*.207,{.881,.089,1.095},steel);
        for(int j=k==1?0:1;j<4;j++){
            V p=m+Y*1.523+X*(j*.154*k);
            cable(p-Z*1.689,p+Z*1.43,Y*(.214+.229*j),.043,iron,7);
        }
    }
    for(int j=-4;j<=4;j++){
        V p=front+X*(j*.052)-Z*.128;
        cable(p+Y*1.536,p-Y*1.436,Z*(.029*(j%2)-.019),.024,j%2?cableBlack:iron,8);
    }
    for(int j=0;j<5;j++){
        V p=m+X*(.586+j*.163)+Y*1.514;
        cable(p-Z*1.52,p+Z*.608,Y*.218,.043,j%2?steel:linen,6);
        tube(p-Z*.287,p-Z*.216,.068,zinc);
    }
    tube(door-Z*.112+X*.253,door-Z*.19+X*.253,.043,steel,7);
    V truss=m+Y*1.542-Z*.651;
    for(int k=0;k<5;k++){
        V p=truss+X*(k*.544-.851);
        tube(p,p+Y*.325,.029,edge);
        tube(p,p+X*.544+Y*.325,.027,edge);
    }
    tube(truss-X*.85+Y*.325,truss+X*1.87+Y*.325,.031,zinc);
    V a{1.288,.631,-.19},b=m+Z*2.11+X*1.261+Y*1.236;
    tube(a,b,.147,ivory,10);
    cable(b,m+Y*1.78+X*.433+Z*.496,Y*.73+X*.29,.141,coral,12,9);
    for(int j=0;j<14;j++){
        V p=mix(a,b,.036+.071*j);
        tube(p-Z*.038,p+Z*.038,.16,trim,8);
    }
}
inline void turnPlatform(V start){
    V p=start+X*.74+Y*3.011+Z*4.787;
    box(p,{3.012,.146,1.28},grid);
    for(int k=-1;k<=1;k+=2){
        V end=p+X*(k*1.489);
        V upper=end+Z*.627;
        beam(end-Z*.721,upper,.13,.168,ochre);
        rails(end-Z*.526,upper,1.144,ochre,1.66,.029);
    }
    V rail=p+Z*.627;
    rails(rail-X*1.487,rail+X*1.487,1.144,ochre,1.36,.031);
}
// Landings and utility racks stand clear of the main elevator shaft.
// The distribution of smaller fittings is inferred from 69-HC-717.
inline void gallery(int index,double y){
    if(!detail||index<3||index>17)return;
    V floor=Y*y+Z*towerZ;
    Rng r{hash32(index*9712u)};
    if(detail>1){
        for(int k=-1;k<=1;k+=2){
            V p=floor+V{5.023,3.002,k*4.86};
            tube(p-Y*2.962,p+Y*2.922,.057,primer,5);
            V boxPos=floor+V{2.62,y>96.?1.16:.947,k*4.91};
            V face=boxPos+Z*(k*.538);
            double dx=r.get(-.283,.321);
            box(boxPos+X*dx,{2.45,1.861,1.05},index%5==0?trim:index%3==1?rust:plating);
            for(int j=-1;j<=1;j+=2){
                V disk=face+X*(.58*j+dx);
                box(disk,{1.107,1.707,.051},index%3?steel:iron);
                box(disk+Y*.56,{.581,.107,.083},linen);
                tube(disk+X*.404+Z*(k*.08),disk+X*.404+Y*.269+Z*(k*.08),.036,iron,5);
            }
            for(int j=0;j<2;j++){
                V a=boxPos+V{.44+j*.239,.772,.0},b=a+V{1.871,3.716,.527};
                cable(a,b,X*.938-Y*.791,.059,j==0?cableBlack:linen,6,5);
                tube(b,b+Y*mx(.18,5.922-(b.y-y)),.062,iron,5);
            }
        }
        V w=floor+V{-3.842,1.175,.418};
        box(w,{.058,2.331,2.105},steel);
        for(int j=-1;j<=1;j+=2){
            V a=w+Z*(.497*j)-X*.057;
            box(a,{.063,2.119,.956},iron);
            box(a-X*.04+Y*.661,{.037,.388,.475},window);
            tube(a+Z*(j*.341),a+Z*(j*.341)+Y*1.03,.027,zinc,5);
        }
        // Pipe and cable hangers under the deck.
        for(int j=0;j<4;j++){
            V a=floor+V{-.771+j*.259,4.79,-6.04};
            V b=a+X*5.391;
            tube(a,b,.089,j==2?iron:primer,6);
            tube(a+X*2.984,a+X*2.984+Y*.941,.039,steel,5);
        }
    }
    if(index==6||index==10||index==13||index==16||index==17){
        V p=floor-X*5.36+Z*7.488;
        box(p,{3.496,.198,1.87},rust);
        rails(p+Z*.876-X*1.708,p+Z*.876+X*1.708,1.206,vermilion,1.14);
        for(int j=-1;j<=1;j+=2){
            V a=p+X*(j*1.71)+Z*.871;
            rails(a,a-Z*1.541,1.206,vermilion);
            beam(a,a-Z*1.445-Y*1.573,.131,.119,primer);
        }
    }
}
} // namespace Mesh
