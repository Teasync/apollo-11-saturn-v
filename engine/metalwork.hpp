#pragma once
#include "mesh.hpp"

namespace Mesh {
constexpr Material mylar(0xe3dfd4,FILM),cinder(0x242424,BLANKET),blackWrap(0x15151a,BLANKET),
    amber(0xca702d,GOLD),sunGold(0xffcb6b,GOLD),khaki(0xa99160,FILM),
    anodized(0x91938d,STEEL),tin(0xc2c3b9,ALUMINUM),satin(0xebe9da,STEEL),
    lens(0x091620,GLASS),brass(0xdca659,ALUMINUM),pin(0x222321,GRAPHITE);

// Vary the folds of every blanket. Its straight perimeter is pinned to
// the frame. Vertices inside it are free to buckle, casting real shadows.
inline void blanket(V a,V b,V c,V d,Material m,double depth=.042,int count=9){
    if(!detail){face(a,b,c,d,m);return;}
    if(m.kind==BLANKET)depth*=.426;
    int n=detail>1?2*count:5;
    V normal=(b-a).cross(d-a).unit();
    Rng noise{hash32(u32(1134+(a.x+4.)*3591.+(a.y+4.)*1307.+(a.z+4.)*17.))};
    double sx=noise.get(0.,TAU),sy=noise.get(0.,TAU);
    // Bow outwards under the webbing, with unequal gathering along
    // the two edges. Interpolated normals prevent triangular highlights.
    auto sheet=[&](double x,double y){
        V p=mix(mix(a,b,x),mix(d,c,x),y);
        double pinch=smooth(0.,.113,mn(x,1.-x))*smooth(0.,.071,mn(y,1.-y));
        double drape=sin(x*PI)*sin(y*PI);
        double stress=sin(6.*y+sx)*cos(5.24*x+sy);
        double arc=sin(9.5*x-8.*y+sx+1.67*stress);
        double fold=sin(22.*x+6.23*y+sy+2.47*stress);
        double pleat=cos(15.*y+4.*x+sy+3.24*arc);
        double h=.201+.12*drape+.084*arc+.081*fold+.061*pleat;
        return p+normal*(depth*pinch*clamp(h,.011,.493));
    };
    for(int i=0;i<=n;i++)for(int j=0;j<=n;j++){
        double u=j/double(n),v=i/double(n);
        bool free=(i>0&&i<n&&j>0&&j<n);
        if(free){u+=noise.get(-.21,.21)/n;v+=noise.get(-.21,.21)/n;}
        V x=sheet(mn(1.,u+.017),v)-sheet(mx(0.,u-.017),v);
        V y=sheet(u,mn(1.,v+.017))-sheet(u,mx(0.,v-.017));
        int k=vert(sheet(u,v),x.cross(y).unit(),m,u,v);
        if(i&&j)quad(k-n-2,k-1,k,k-n-1);
    }
}
inline void wrapped(V center,V u,V v,Material m,double depth=.033,int n=8){
    blanket(center-u-v,center+u-v,center+u+v,center-u+v,m,depth,n);
}
inline void edging(V a,V b,V c,V d,double r,Material m){
    tube(a,b,r,m,5);tube(b,c,r,m,5);tube(c,d,r,m,5);tube(d,a,r,m,5);
}
inline void plaque(V p,V u,V v,int slot,Material m=ivory){
    double w=slot==0?.331:slot==1?.093:1.;
    double h=slot==2||slot==12?.531:slot==6?.196:slot==3||slot==4||slot==5||slot>12?.385:1.;
    face(p-u+v,p+u+v,p+u-v,p-u-v,m.as(DECAL),
        (slot%4+.5-w*.5)*.25,(slot/4+.5-h*.5)*.25,(slot%4+.5+w*.5)*.25,(slot/4+.5+h*.5)*.25);
}
inline void boltRing(V center,V axis,double radius,double r,int number,Material m=zinc){
    if(detail<2)return;
    Basis b=Basis::along(axis);
    for(int i=0;i<number;i++){
        V p=center+b*polar(i*TAU/number,radius);
        tube(p,p+axis*r*.755,r,m,6,true);
    }
}
// Recessed paraboloidal reflectors. Ribs and feed shadows remain separate.
inline void dish(V point,V axis,double r,Material bowl,Material frame,double depth=.305){
    auto prev=base;base=base.then(point,Basis::along(axis));
    int n=detail==2?36:detail==1?20:12;
    int steps=detail==2?7:3;
    double h=depth*r;
    for(int i=0;i<steps;i++){
        double u=double(i)/steps,v=(i+1.)/steps;
        frustum(h*u*u,h*v*v,r*u,r*v,bowl,n,0.,TAU,true);
    }
    torus(Y*h,r,.017*r,frame,n,5);
    cylinder(-.181*r,.041*r,.182*r,frame,12);
    tube(Y*(.36*r),Y*(.623*r),.062*r,frame,9,true);
    for(int i=0;i<4;i++){
        V d=polar(i*PI*.5+PI*.25);
        tube(Y*h+d*(r*.958),Y*(.582*r),r*.013,frame,4);
        if(detail)for(int j=0;j<4;j++){
            double u=j*.25,v=u+.25;
            tube(Y*(h*u*u-r*.027)+d*(u*r),Y*(h*v*v-r*.027)+d*(v*r),.019*r,frame,4);
        }
    }
    base=prev;
}
} // namespace Mesh
