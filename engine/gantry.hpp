#pragma once
// Moving end platforms, separate from the main trusses. Positive Z points
// toward the service tower, so the carrier plates slide outward before the
// arms begin to move. The flexible connections enter the line trays.
namespace Mesh {
inline bool feeds(int i){return i!=2&&i!=8;}
inline void carrier(int i){
    if(!feeds(i))return;
    double mx0=armMount(i).x;
    double side=mx0<0.?1.:-1.;
    V end{0,0,-armSpan(i)};
    V c=end+X*(side*.46)-Z*.418;
    box(c,{1.279,1.393,.274},iron);
    box(c-Z*.151,{1.18,1.267,.071},cover);
    for(int j=-1;j<=1;j+=2){
        V out=c+X*(.592*j);
        box(out+Z*.801,{.192,1.37,1.574},primer);
        box(out-Y*.632,{.282,.162,.436},steel);
        if(detail){
            tube(out+Y*.531-Z*.131,out+Y*.531+Z*1.923,.105,trim,8,true);
            tube(out-Y*.47-Z*.131,out-Y*.47+Z*1.611,.089,trim,8,true);
        }
    }
    // Each plug lands at its own tangent to the curved shell.
    int cols=i==7?2:3;
    for(int k=0;k<cols;k++){
        double x=c.x+side*((k-(cols-1)*.5)*.39);
        double r=skinRadius[i];
        double z=root(mx(.01,r*r-sq(mx0+x)));
        V n=V{mx0+x,.0,z}.unit();
        for(int j=-1;j<=1;j+=2){
            double a=(i==3||i==5||i==0)&&k==0?.166:j==1?.114:.081;
            V face{ x,.317*j,z-armMount(i).z };
            V p{x,.317*j,c.z+.356};
            V plug=face+n*.298;
            tube(p,plug,a,j<0?iron:steel,detail?12:6,true);
            tube(plug,face+n*.014,a,j<0?iron:steel,detail?12:6,true);
            if(!detail)continue;
            tube(face+n*.186,face+n*.058,a+.033,cableBlack,10);
            tube(face+n*.058,face+n*.011,a+.071,trim,10,true);
            tube(p,p+Z*.064,a+.027,seal,9);
            V q=p+Z*1.04;
            cable(p,q,X*(-.29*side)+Y*(.273*j),a*.59,seal,5);
        }
    }
}
inline void delugeFitting(int no){
    DelugePort a=delugePort(no);
    V stem=a.point;
    bool arm=a.arm>=0;
    double reach=arm?.169:.486;
    double r=arm?.057:.086;
    V b=stem-a.direction*.186;
    tube(b-Y*reach,b,r,dock,7);
    tube(b,stem,r,steel,7);
    tube(stem-a.direction*.093,stem,r*1.38,steel,8,true);
    tube(stem,stem+a.direction*.012,r*.78,gunmetal,8,true);
    if(!arm){
        cylinder(-.55,-.386,.193,steel,8,b);
        tube(b-Y*.26,b-Y*.317,.137,rust,7);
    }
}
inline void serviceDetail(int i,double w,V end){
    double side=i%2?1.:-1.;
    double span=-end.z;
    if(!detail)return;
    if(i>=3&&i<=7)for(int k=0;k<4;k++)delugeFitting((i-3)*4+k);
    Material coat=i==2?iron:i==8?enclosure:primer;
    for(int k=-1;k<=1;k+=2){
        V s=X*k;
        // Two covered tracks, including an inspection walk on top.
        V rail=s*(w+.063)+Y*.787;
        box(rail+Z*(end.z*.49),{.137,.134,span*.972},faded);
        V tray=s*(w-.057)+Y*.16;
        beam(tray,tray+Z*end.z,.181,.16,coat,Y);
        tube(rail+Y*.242,rail+Y*.242+Z*end.z,.061,k>0?steel:iron,6);
        V turn=s*(w+.041)+Y*.06;
        box(turn+Z*(.5*end.z),{.07,.088,span},dock);
        tube(turn+Y*.168,turn+Y*.168+Z*end.z,.048,steel,5);
        for(int j=0;j<6;j++){
            V brace=rail+Z*(end.z*(.5+j)/6.);
            box(brace-Y*.064,{.236,.47,.201},primer);
            box(brace-Y*1.594,{.241,.419,.227},faded);
            if(detail==2){
                V pin=brace-s*.137;
                tube(pin,pin+s*.27,.048,trim,6,true);
                tube(pin-Y*1.612,pin-Y*1.612+s*.27,.048,zinc,6,true);
            }
        }
    }
    // Couplers and service cabinets interrupt the otherwise even truss.
    V main=X*(side*(w-.331));
    V pivot=main+Y*1.29-Z*(2.56+.433*(i%3));
    box(pivot,{.66,.641,1.034},gunmetal);
    box(pivot+Y*.332,{.72,.086,1.12},primer);
    box(pivot+X*(side*.341),{.037,.509,.829},cover);
    for(int k=0;k<3;k++){
        double r=1.131+k*.191;
        cylinder(.958,1.43,.087,zinc,7,{-.622*side,.0,-r});
    }
    // A hydraulic ram and paired pivots connect each swing arm to
    // the tower. Use separate rails and vertical channels at the heel.
    cylinder(-1.58,-1.37,.571,iron,12);
    cylinder(1.216,1.388,.557,iron,12);
    for(int j=-1;j<=1;j+=2){
        V contact{side*.94,.734*j,.08};
        tube(contact,contact+Z*.39,.164,dock,9,true);
        tube(contact,contact-Z*2.27,.113,plating,8);
        tube(contact-Z*2.19,contact-Z*3.821,.068,silver,8);
        beam(contact-Z*3.826,contact-Z*3.361-Y*(.453*j),.182,.106,rust);
    }
    if(i==8)return;
    if(i==2)return;
    // Thermal covers, swivels, and the loose external service loops
    // visible above the end of each arm on the launch photographs.
    V leading=end+X*(w*side);
    V boxPos=leading+Z*1.134+Y*.311;
    box(boxPos,{.26,1.098,1.437},aluminized);
    box(boxPos+X*(side*.147),{.113,.418,.696},rust);
    box(boxPos+X*(side*.205),{.043,.34,.633},linen);
    V marker=boxPos+X*(side*.231);
    {
        double u=(1+(i%3+.5)/3.)*.25,v=(2+(i/3+.5)/3.)*.25;
        V dx=-Z*(.176*side),dy=Y*.155;
        face(marker-dx+dy,marker+dx+dy,marker+dx-dy,marker-dx-dy,
            linen.as(DECAL),u-.041,v-.041,u+.041,v+.041);
    }
    for(int j=0;j<4;j++){
        double d=.16+.342*j;
        V x=X*(side*(-.511+.271*j));
        V a=end+Z*(.248+d*.369)+x+Y*.717,b=end+Z*(2.433+d)+x*.856+Y*.921;
        Material hose=(i==4||i==5||j==3)?enclosure:j==1?gunmetal:steel;
        double r=j==0?.122:j==3?.154:.071;
        V slack=Y*(.643+.319*(j%3)+.173*double(i%2))+X*(.09*side);
        cable(a,b,slack,r,hose,detail>1?12:7,7);
        if(detail>1){
            for(int k=0;k<3;k++){
                double u=.161+.308*k;
                V p=mix(a,b,u)+slack*(4.*u*(1.-u));
                V dir=(b-a+slack*(4.-8.*u)).unit();
                tube(p-dir*.042,p+dir*.042,r+.028,seal,7);
            }
        }
        tube(b-Y*.287,b+Y*.142,r+.042,plating,7);
    }
    for(int j=-1;j<=1;j+=2){
        V a=end+X*(w*j)+Y*.188+Z*.271;
        V b=a+Z*1.744+Y*.534;
        beam(a,b,.129,.147,primer);
        cable(a,b,X*(.217*j)-Y*(.521+.157*(i%3)),.082,seal,8);
        tube(b-Y*.341,b+Y*.13,.124,steel,7);
        if(detail>1){
            for(int k=0;k<3;k++){
                V start=end+X*(w*j)+Z*(2.211+.27*k)+Y*.099;
                cable(start,start+Z*(2.278+.264*k)+Y*.179,X*(.215*j)-Y*(.288+.147*k),.043,k==1?trim:gunmetal,7);
            }
        }
    }
}
} // namespace Mesh
