#pragma once
#include "metalwork.hpp"

namespace Mesh {
// The flight hardware carried segmented metal-faced insulation. The bare
// ribbed engines commonly seen in museums give a different silhouette.
// Coordinates in this file describe the visible envelope in metres.
constexpr Material jacket(0x898482,INCONEL),lagging(0x9a9692,INCONEL),
    quiltEdge(0x625e59,STEEL),shield(0x605d57,HEAT_PANEL);
inline void insulatedBell(V center,double radius,int n){
    const bool gimbal=center.len2()>1.;
    const double yaw=gimbal?atan2(center.z,center.x):.38;
    const int id=int((yaw+PI)*49.)+1041;
    // The thinner lower panels overlap a broad toroidal manifold. Sections
    // grow into the irregular boot around the plumbing above the manifold.
    struct Station{double h,r,ao;};
    constexpr Station shape[]={
        {.002,1.858,.70},{.042,1.881,.86},{.144,1.861,1.},{.438,1.758,.99},
        {.683,1.674,.95},{.908,1.574,.77},{1.017,1.642,.82},{1.117,1.683,.94},
        {1.229,1.646,.92},{1.304,1.521,.83},{1.377,1.478,.89},{1.671,1.387,1.},
        {1.929,1.269,.92},{2.156,1.213,.84},{2.28,1.262,.8},{2.55,1.208,.76},
        {2.897,1.204,.71},{3.214,1.181,.68},{3.49,1.313,.47}};
    int sides=detail==2?72:detail?36:12;
    int stride=sides+1;
    int rows=int(sizeof(shape)/sizeof(Station));
    for(int k=0;k<rows;k++){
        auto [h,r,ao]=shape[k];
        auto last=shape[k?k-1:k],next=shape[k+1<rows?k+1:k];
        double slope=(last.r-next.r)/(next.h-last.h);
        for(int j=0;j<=sides;j++){
            const double u=j/double(sides),a=TAU*u;
            V out=polar(a),tan=polar(a+PI*.5);
            Rng rng{hash32(u32(id*913+(j%sides)*139+k*8171))};
            bool lap=j%(sides/12)==0;
            double folds=detail?(lap?-.009:rng.get(-.007,.011)):0.;
            double overlap=(k==0||k==1||k+1==rows)?0.:folds;
            double phase=a-yaw;
            double swell=smooth(1.29,2.386,h)*(.062*cos(phase*4.+.76)+.056*sin(7.*phase-.19)+.062);
            V point=out*(r+swell+overlap)+Y*(h+overlap*.82);
            V normal=(out+Y*(slope+folds*4.16)+tan*(folds*4.8+.17*swell)).unit();
            Material shell=(k<6?jacket:k>9?lagging:Material(0x8b847a,INCONEL)).dim(ao*(lap?.86:1.));
            int l=vert(point,normal,shell,u,h);
            if(j&&k)quad(l-stride-1,l-1,l,l-stride);
        }
    }
    cap(.003,radius+.01,radius-.039,quiltEdge,n,true);
    if(!detail)return;
    // Binding strips, folded ends, panel seams and rows of attachment studs.
    constexpr int rims[]={1,5,9,13,17}, studs[]={2,4,7,11};
    for(int k:rims){
        auto p=shape[k];
        torus(Y*p.h,p.r+.006,k==9?.036:.017,k==13?iron:steel,n,5);
    }
    for(int j=0;j<12;j++){
        double a=j*TAU/12.;
        V side=polar(a);
        auto loc=[&](int k){return side*(shape[k].r+.006)+Y*shape[k].h;};
        for(int k=1;k<=12;k++){
            if(k==5||k==9||k==1||k==11)continue;
            tube(loc(k-1),loc(k),.013,quiltEdge,5);
        }
        if(detail==2)for(int k:studs){
            V p=loc(k);
            tube(p-side*.026,p+side*.028,.024,tin,6,true);
            tube(p+side*.028,p+side*.037,.013,iron,6,true);
        }
    }
    // A curved, insulated return duct intersects the annular housing.
    // The actuator pivots span the gap from the boot up to the base shield.
    V side=polar(yaw-1.08),cross=Y.cross(side);
    V low=side*1.471+Y*1.131,high=side*1.35+Y*2.901-cross*.19;
    cable(low,high,side*.249+cross*.166,.204,jacket,10,12);
    for(int i=0;i<=5;i++){
        double t=.12+.149*i;
        V a=mix(low,high,t)+(side*.249+cross*.166)*(4*t*(1.-t));
        torus(a,.206,.019,steel,16,5,(high-low+(side*.249+cross*.166)*(4.-8*t)).unit());
    }
    if(!gimbal)return;
    for(int k=-1;k<=1;k+=2){
        double a=yaw+k*2.38;
        V anchor=polar(a,1.32,2.01),head=polar(a,1.916,3.414);
        V v=(head-anchor).unit();
        V axis=polar(a+PI*.5);
        V knuckle=mix(anchor,head,.41);
        tube(anchor,head,.081,silver,10);
        tube(knuckle,head,.149,steel,14);
        for(int i=0;i<=2;i++){
            V p=mix(knuckle,head,.07+i*.42);
            torus(p,.154,.022,zinc,12,5,v);
        }
        tube(anchor-axis*.219,anchor+axis*.219,.166,jacket,10,true);
        tube(head-axis*.228,head+axis*.228,.179,iron,10,true);
        if(detail==2)for(int l=-1;l<=1;l+=2){
            double s=l*.09;
            V a1=knuckle+axis*s-Y*.035;
            cable(a1,head+axis*(s*2.8),polar(a,.257)+axis*s,.029,seal,8);
            torus(anchor+axis*(s*2.4),.126,.022,steel,12,5,axis);
        }
    }
}

inline void baseShield(double r,double spacing){
    cap(3.49,r,0,shield.dim(.66),0,true);
    if(!detail)return;
    torus(Y*3.422,1.519,.121,quiltEdge,48,8);
    torus(Y*3.389,1.616,.032,steel,48,5);
    for(int i=0;i<4;i++){
        double theta=i*PI*.5;
        auto saved=base;
        base=base.then({},Basis::around(Y,-theta));
        // Attach the outboard boots to the projecting lobes of the base.
        cap(3.477,1.82,1.084,shield.dim(.6),36,true,{spacing,0,0});
        torus({spacing,3.413,0},1.58,.091,quiltEdge,36,6);
        torus({spacing,3.371,0},1.661,.041,steel,36,6);
        for(int j=-1;j<=1;j+=2){
            V a=polar(.488*j,1.54,3.456),b=polar(.664*j,4.91,3.457);
            beam(a,b,.081,.094,steel,Y);
            V t=polar(.721*j,2.207,3.419),u=polar(.732*j,4.72,3.41);
            tube(t,u,.073,seal,8);
            int n=detail==2?9:3;
            for(int l=0;l<=n;l++){
                V p=mix(a,b,l/double(n));
                tube(p-Y*.081,p-Y*.046,.034,zinc,6,true);
                if(l%3==0)tube(mix(t,u,l/double(n)),mix(t,u,l/double(n))+X*.07,.092,quiltEdge,8);
            }
        }
        constexpr double a=PI*.25;
        // Inset circular covers and the scalloped outer heat shield.
        V p=polar(a,3.599,3.418);
        cylinder(-.076,.067,.409,lagging.dim(.84),20,p);
        torus(p-Y*.08,.407,.032,steel,24,5);
        cylinder(-.126,-.071,.29,quiltEdge,16,p);
        if(detail==2){
            for(int j=0;j<16;j++){
                V a=p+polar(j*TAU/16.,.357,-.074);
                tube(a,a-Y*.033,.02,tin,6,true);
            }
            V u=polar(a,1.58,3.422),v=polar(a,3.148,3.422);
            cable(u,v,Y*(-.17),.047,iron);
            cable(u+Z*.13,v+Z*.13,Y*(-.158),.033,steel);
        }
        base=saved;
    }
}
inline void heatCurtain(){
    // Dark, rib-stiffened skirts below the white outboard fairings.
    int n=detail==2?44:detail?22:12;
    V c={4.753,0,0};
    double end=1.616;
    frustum(1.926,3.478,1.997,1.835,Material(0x58504e,HEAT_PANEL),n,-end,2.*end,false,c);
    if(!detail)return;
    frustum(1.934,3.478,1.949,1.796,iron.dim(.4),n,-end,2.*end,true,c);
    frustum(1.878,1.948,2.012,2.004,quiltEdge,n,-end,2.*end,false,c);
    frustum(3.394,3.478,1.858,1.859,steel,n,-end,2.*end,false,c);
    for(int j=0;j<=22;j++){
        double a=end*(j/11.-1.);
        V p=c+polar(a,1.996,1.898),q=c+polar(a,1.836,3.471);
        beam(p,q,.049,.057,quiltEdge,polar(a));
        if(detail==2)for(int i=0;i<5;i++){
            V pt=mix(p,q,(i+.5)/5.);
            tube(pt+polar(a,.024),pt+polar(a,.046),.014,steel,5,true);
        }
    }
}
} // namespace Mesh
