#pragma once
#include "metalwork.hpp"

// Exterior of the upper stages. The characteristic flared bands, fine
// metal channels and asymmetric dress are reconstructed from NASA photos
// 6527579, 6757807 and Ap6-MSFC-6758331. No red ground-service covers fly.
namespace Mesh::Upper {
constexpr Material nickel(0xbab3a6,BRAZED),sill(0x887e70,STEEL),
    olive(0xaca266,PRIMER),structure(0xb8bda4,PRIMER),loom(0x645949,CABLE);

inline void line(V a,V b,double r,Material finish){
    tube(a,b,r,finish,detail==2?9:5);
    if(detail<2)return;
    V step=(b-a)*.046;
    V start=mix(a,b,.089),end=mix(a,b,.897);
    tube(start-step,start+step,r*1.19,zinc.dim(.793),8);
    tube(end-step,end+step,r*1.24,silver,8);
}
inline void bell(V center,double radius,double height){
    Pose parent=base;
    const double angle=center.x==0.&&center.z==0.?.79:atan2(center.z,center.x);
    base=parent.then(center,Basis::around(Y,-angle));
    int n=detail==2?60:detail==1?28:14;
    // Continuous tangent across the silhouette and concentric inner
    // lining. Use the same angular UV at each edge of the rolled hoops.
    constexpr double fraction[]={0,.069,.142,.248,.354,.46,.55,.634,.714,.783,.845,.904,.94,1.};
    constexpr double width[]={1.,.971,.937,.882,.82,.749,.682,.612,.536,.465,.388,.306,.241,.198};
    for(int i=0;i<13;){
        int j=detail==2?i+1:detail==1?i+2:i+3;
        if(j>13)j=13;
        double a=fraction[i]*height,b=fraction[j]*height;
        double r=width[i]*radius,s=width[j]*radius;
        frustum(a,b,r,s,nickel,n,0.,TAU,false,{},1.-fraction[i]*.49,1.-fraction[j]*.49);
        frustum(a,b,r-.028,s-.028,Material(0x6a625a,LINER),n,0,TAU,true,{},
            1.-fraction[i]*.82,1.-fraction[j]*.82);
        i=j;
    }
    cap(height,.2*radius,0,black.as(THROAT),n,true);
    cap(.0,radius+.014,radius-.031,steel,n,true);
    cylinder(height+.001,height+.376,.232,iron,n/2);
    if(detail){
        torus(Y*.013,radius,.022,steel,n,5);
        torus(Y*.083,radius*.994,.036,tin,n,6);
        for(int i=1;i<=9;i++){
            if(detail==1&&i%2==1)continue;
            double y=fraction[i]*height;
            double r=width[i]*radius;
            double a=i==9?.031:.015;
            frustum(y-a,y+a,r+.021,r+.013,i==7?sill:silver,n);
            if(detail==2){
                cap(y-a,r+.021,r+.002,i==7?steel:trim,n,true);
                frustum(y+a,y+a*1.66,r+.012,r-.012,zinc.dim(.81),n);
            }
        }
        if(detail==2)for(int i=0;i<42;i++){
            double a=TAU*i/42.;
            rbox(a,radius-.006,.024,.024,.091,.019,i%3?zinc:pin);
        }
        // A dull, pinned metallic strip catches light along the flare.
        for(int j=0;j<4;j++){
            double a=.45+j*PI*.5;
            for(int i=0;i<8;i+=2){
                V p=polar(a,radius*width[i]+.023,height*fraction[i]);
                V q=polar(a,radius*width[i+2]+.023,height*fraction[i+2]);
                tube(p,q,j%2?.009:.016,j%2?iron:tin,5);
            }
        }
        // External runs and ties. The small shapes must cast their own
        // shadows, including the two offset spherical silhouettes.
        for(int j=0;j<5;j++){
            double a=j*TAU/5.-.34;
            V p=polar(a,.634,height*.63);
            V q=polar(a+.12,.63+.061*(j%2),height*.85);
            V b=polar(a-.17,.509,height+.089);
            double k=j==2||j==4?.105:.073;
            line(p,q,k,j==3?copper:tin);
            line(q,b,k,j==2?sill:zinc);
            ellipsoid(q,{k*1.24,k*1.26,k*1.32},anodized,detail>1?10:6,4);
            if(detail==2){
                V f=polar(a,.016);
                cable(p+f,b+f,polar(a+.55,.362),.019,j==4?bronze:iron,4);
                beam(p,polar(a-.37,.748,height*.526),.027,.063,steel);
                tube(q,q*.972+Y*.377,.025,copper,6);
            }
        }
        V ball={.698,height*.878,-.19};
        ellipsoid(ball,{.284,.275,.286},sill,detail>1?18:9,detail>1?9:5);
        torus(ball,.28,.024,trim,detail>1?20:10,5,polar(1.03));
        line(ball,{.358,height+.249,-.039},.139,anodized);
        V tank={-.624,height*.729,.128};
        ellipsoid(tank,{.188,.194,.189},silver,detail>1?16:8,detail>1?8:4);
        torus(tank,.184,.014,steel,detail>1?16:8,4);
        torus(Y*(height*.643),radius*.664,.062,zinc,n/2,6);
        if(detail==2){
            // Sweep the thin external return line in a helical arc.
            constexpr int count=14;
            V prev=polar(.698,1.054,.081);
            for(int j=1;j<=count;j++){
                double u=j/double(count);
                V next=polar(.698-.708*u,1.055-.168*u-.194*u*u,
                             .079+height*.616*u);
                tube(prev,next,.018,silver,7);
                if(j%3==0)tube(mix(prev,next,.76),next,.027,iron,6);
                prev=next;
            }
            cable(prev,ball,{.09,0.,-.18},.037,zinc,6);
            cable(tank,ball,{.022,.382,-.862},.026,bronze,9);
        }
    }
    base=parent;
}

inline void cluster(double rim,double spacing,double y){
    // Recessed, octagonal thrust structure visible inside the ring.
    constexpr double lower=46.65,edge=47.548;
    constexpr Material silverPaint(0xcdcabe,PRIMER);
    cap(edge,rim,rim-.091,trim,0,true);
    frustum(lower,edge,3.747,rim-.085,structure,detail?32:16);
    cap(lower,3.75,.013,Material(0x544f47,HEAT_PANEL),0,true);
    torus(Y*lower,3.679,.081,zinc,segments,5);
    if(!detail)return;
    for(int i=0;i<16;i++){
        double a=PI*i/8+.19;
        V p=polar(a,3.755,lower);
        V q=polar(a,4.976,edge);
        V t=polar(a+PI*.5);
        beam(p,q,.067,.091,i%2?silverPaint:steel,t);
        if(i%4==0){
            V s=polar(a,3.36,lower-.2);
            V b=q+Y*.124+polar(a,.035);
            line(p,s,.115,iron);
            line(p,b,.132,tin);
            line(p+t*.18,b+t*.18,.035,anodized);
            if(detail>1)cable(q-t*.12,p-t*.14,t*.24+polar(a,.135),.031,steel,7);
            ellipsoid(s,{.189,.187,.191},ivory,10,5);
        }
        if(detail>1)for(int h=1;h<=8;h++){
            double u=h/9.;
            V l=mix(p,q,u);
            V r=polar(a+PI*.125,3.755+u*1.221,l.y);
            beam(l,r,.018,.019,h%4?steel:tin,Y);
        }
    }
    for(int j=0;j<5;j++){
        V p=polar(j*PI*.5+.78,j==4?0:spacing);
        cap(lower-.011,1.026,.684,iron,detail>1?40:18,true,p);
        torus(p+Y*(lower-.042),.954,.052,anodized,detail>1?40:16,5);
        double a=j*PI*.5+.78;
        for(int i=0;i<4;i++){
            V s=polar(a+.35+i*PI*.5);
            V top=p+s*1.04+Y*lower;
            V foot=p+s*.781+Y*(y+1.236);
            tube(foot,top,.052,zinc);
            tube(mix(foot,top,.526),top,.074,trim);
            if(detail>1){
                tube(p+s*.74+Y*(y+1.39),top-s.cross(Y)*.263,.026,steel);
                cable(foot,top,-s.cross(Y)*.206,.018,iron,5);
            }
        }
        if(j==4)continue;
        V radial=polar(a),side=radial.cross(Y);
        V outer=p+radial*.9+Y*(lower-.261);
        V crown=Y*(lower-.228)+radial*.81;
        V near=p-radial*.716+Y*(lower-.393);
        line(crown,near,.092,silver);
        line(outer,p+radial*.694+Y*(y+1.43),.107,tin);
        if(detail>1){
            for(int k=-1;k<=1;k+=2){
                V n=side*(.865*k);
                tube(near+n,outer+n,.052,zinc);
                cable(near+n,p+n*.8+Y*(lower-.618),side*(.133*k),.028,bronze,4);
                beam(outer+n,polar(a+.66*k,3.665,lower),.065,.065,tin);
            }
        }
    }
}
inline void single(double rim,double y){
    // Exposed tapered support, open central bay and longitudinal dress.
    constexpr double edge=72.288,foot=71.655,roof=73.729;
    cap(edge,rim,rim-.094,steel,0,true);
    frustum(edge,roof,rim-.094,rim-.094,Material(0x9b8c60,HEAT_PANEL),0,0,TAU,true);
    frustum(foot,roof,.752,2.37,olive);
    cap(foot,.797,.02,iron,0,true);
    cap(roof,rim-.085,2.364,Material(0x776f57,HEAT_PANEL),0,true);
    if(!detail)return;
    band(foot+.048,.752,.106,.073,zinc.dim(.869),segments/2);
    torus(Y*edge,rim-.103,.062,tin,segments,5);
    torus(Y*(roof-.173),rim-.153,.081,steel,segments/2,5);
    for(int i=0;i<32;i++){
        double a=TAU*i/32.;
        V b=polar(a,.774,foot+.046),t=polar(a,2.4,roof);
        V d=polar(a),l=d.cross(Y);
        beam(b,t,.036,.045,i%4?olive:structure,l);
        if(i%2==0){
            V p=polar(a,rim-.172,edge);
            beam(p,p+Y*(roof-edge),.074,.071,zinc.dim(.84),d);
            V mount=mix(b,t,.427)+d*.076;
            V rod=d*.692+Y*(y+1.462);
            if(i%4==0){
                tube(mount,rod,.048,steel,7);
                tube(mix(mount,rod,.54),mount,.071,silver,8);
                tube(rod,mount-l*.322,.029,zinc);
            }
        }
        if(i%8==0){
            V p=polar(a,1.097,foot+.244);
            obb(p,l*.267,Y*.19,d*.146,olive);
            obb(p+d*.136,l*.203,Y*.132,d*.029,iron);
            if(detail==2){
                for(int j=-2;j<=2;j++){
                    V t=p+d*.174+l*(.074*j);
                    tube(t-Y*.091,t+Y*.091,.026,j%2?tin:brass,6);
                }
                cable(b+Y*.031,p+l*.201,l*.315,.037,steel,5);
            }
        }
        if(i%8==3){
            V p=b+d*.135,q=t+d*.14;
            for(int k=0;k<3;k++){
                V shift=l*(.114*(k-1));
                line(p+shift,q+shift,.052,k?tin:copper);
                cable(p+shift,polar(a+.213,.46,y+1.833)+shift,d*.38,.057,steel,6);
            }
            if(detail>1)for(int k=0;k<6;k++){
                V spot=mix(p,q,.056+.171*k);
                obb(spot,l*.18,Y*.021,d*.067,iron);
                tube(spot+d*.065-l*.174,spot+d*.065+l*.174,.015,silver,6);
            }
        }
    }
    for(int k=0;k<4;k++){
        double t=.157+k*.221;
        torus(Y*lerp(foot,roof,t),lerp(.752,2.37,t),.032,structure,segments/2,4);
        V sphere=polar(k*PI*.5+.39,2.697,roof-.481);
        ellipsoid(sphere,{.348,.351,.348},khaki,detail>1?16:8,7);
        tube(sphere,sphere+Y*.49,.12,zinc);
    }
}
} // namespace Mesh::Upper
