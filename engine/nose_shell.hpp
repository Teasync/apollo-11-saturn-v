#pragma once
#include "cover.hpp"

namespace Mesh {
inline void splitCover(){
    const int n=detail==2?48:detail?20:8,steps=detail==2?22:detail?10:4;
    const double lo=-.161,r=.184,d=.156,capY=.031;
    const Material foam(0xd6d2ba,FOAM),outside(0xf5cc72,FOAM),clampBand(0x383131,GRAPHITE);
    Pose prior=base;base=prior.then(-X*Cover::shift);
    const double left=-PI*.5+.003,arc=PI-.006;
    // Spherical normals remain continuous through the crown and join
    // the straight wall tangentially. The cut faces have separate normals.
    for(int inner=0;inner<2;++inner){
        double radius=inner?d:r;
        Material m=inner?foam.dim(.71):outside;
        frustum(lo,capY,radius,radius,m,n,left,arc,inner);
        int start=nv;
        for(int j=0;j<steps;j++){
            double t=j*PI*.5/steps,rad=cos(t),h=sin(t);
            for(int i=0;i<=n;i++){
                V unit=polar(left+i*arc/n,rad,h);
                int k=vert(Y*capY+unit*radius,inner?-unit:unit,m);
                if(i&&j){
                    int a=k-n-2;
                    if(inner)quad(a,a+1,k,k-1);else quad(a,k-1,k,a+1);
                }
            }
        }
        int pole=vert(Y*(capY+radius),inner?-Y:Y,m);
        for(int i=0;i<n;i++){
            int a=start+(steps-1)*(n+1)+i;
            if(inner)tri(a,a+1,pole);else tri(a,pole,a+1);
        }
    }
    for(int i=0;i<2;i++){
        V side=polar(left+i*arc);
        V p=side*r+Y*lo,t=side*d+Y*lo;
        for(int j=0;j<=steps;j++){
            double a=j*PI*.5/steps;
            V unit=side*cos(a)+Y*sin(a);
            V q=unit*r+Y*capY,s=unit*d+Y*capY;
            if(i)face(p,q,s,t,foam);else face(t,s,q,p,foam);
            p=q;t=s;
        }
    }
    for(int i=0;i<n;i++){
        V a=polar(left+i*arc/n),b=polar(left+(i+1)*arc/n),p=Y*lo;
        face(p+a*r,p+b*r,p+b*d,p+a*d,foam);
    }
    frustum(-.009,.012,r+.002,r+.002,clampBand,n,left,arc);
    frustum(-.128,-.121,r+.001,r+.001,trim,n,left,arc);
    if(detail){
        box({.183,.034,0},{.012,.091,.048},zinc);
        for(int i=-1;i<=1;i+=2){
            box({.024,.003,.185*i},{.037,.029,.006},copper);
            tube({.169,.044,.017*i},{.20,.074,.0},.0047,steel);
            for(int k=0;k<4;k++){
                double a=i*(.124+k*.407);
                tube(polar(a,.176,.005),polar(a,.192,.005),.0048,tin,7,true);
            }
        }
        torus({.2,.074,0},.011,.0031,iron,12,5,Z);
    }
    base=prior;
}
inline void noseRetrieval(){
    for(int k=0;k<2;k++){
        V p=Cover::sheave(k);
        beam(p+Z*1.87,p,.122,.157,primer,Y);
        tube(p+Z*.14,p+Z*1.986-Y*1.45,.043,vermilion);
        tube(p,p+Z*.55+X*(k?.3:-.3),.049,iron);
        torus(p,.143,.024,iron,20,5,X);
        tube(p-X*.117,p+X*.117,.063,zinc,10,true);
        cable(p+Y*.142,p+V{.0,-1.,6.03},-Y*.079,.0085,linen);
    }
}
} // namespace Mesh
