#pragma once
#include "mesh.hpp"

// Cut the level road network in plan, once when the pad is built. Two
// rectangular strips laid through the same crossing used to leave two
// different track patterns at exactly the same depth.
namespace Mesh::Pavement {
struct Strip {
    V center,along,side;
    double length,width; // half extents
    Material surface;

    double edge(V p,int i)const{
        V d=p-center;
        double t=d.dot(i<2?along:side);
        return (i&1?t:-t)-(i<2?length:width);
    }
};
constexpr int capacity=384;
static Strip strips[capacity];
static int count;

inline void add(V a,V b,double width,Material m,double height){
    V axis=(b-a).unit();
    Strip s{(a+b)*.5+Y*(height+.0645),axis,axis.cross(Y),(b-a).len()*.5+.47,width*.5,m};
    if(count>=capacity)__builtin_trap();
    // The wider through road owns the junction. For equal widths use
    // the order of the surveyed segments, including at rounded corners.
    int j=count++;
    while(j&&strips[j-1].width<s.width){strips[j]=strips[j-1];--j;}
    strips[j]=s;
}

struct Polygon{
    V p[16];
    int n=0;
    void append(V q){
        if(n&&(p[n-1]-q).len2()<1.e-16)return;
        if(n>=16)__builtin_trap();
        p[n++]=q;
    }
    void close(){
        if(n>1&&(p[n-1]-p[0]).len2()<1.e-16)--n;
    }
};

inline void pave(int index,Polygon poly,int from){
    const Strip& road=strips[index];
    // Subtract the footprint of each preceding strip at this elevation.
    // Each outside piece is convex and can proceed to the next crossing.
    // The inside piece is discarded after all four clipping planes.
    for(int j=from;j<index;j++){
        const Strip& b=strips[j];
        if(road.center.y!=b.center.y)continue;
        V d=b.center-road.center;
        double c=mag(b.along.dot(road.along)),s=mag(b.along.dot(road.side));
        if(mag(d.dot(road.along))>=road.length+c*b.length+s*b.width||
           mag(d.dot(road.side))>=road.width+c*b.width+s*b.length||
           mag(d.dot(b.along))>=b.length+c*road.length+s*road.width||
           mag(d.dot(b.side))>=b.width+c*road.width+s*road.length)continue;
        for(int edge=0;edge<4;edge++){
            Polygon inside,outside;
            V a=poly.p[poly.n-1];
            double da=b.edge(a,edge);
            for(int k=0;k<poly.n;k++){
                V p=poly.p[k];
                double dp=b.edge(p,edge);
                if((da>0.)!=(dp>0.)){
                    V cut=mix(a,p,da/(da-dp));
                    outside.append(cut);inside.append(cut);
                }
                (dp>0.?outside:inside).append(p);
                a=p;da=dp;
            }
            outside.close();inside.close();
            if(outside.n>=3)pave(index,outside,j+1);
            if(inside.n<3)return;
            poly=inside;
        }
        return;
    }
    Material m=road.surface;
    if(m.kind==GRAVEL&&road.width>1.05)m=m.as(ROADBED);
    int first=nv;
    for(int i=0;i<poly.n;i++){
        V p=poly.p[i];
        vert(p,Y,m,(p-road.center).dot(road.side),road.width);
        if(i>=2)tri(first,first+i-1,first+i);
    }
    // Leave the join itself open. Only original edges have a curb.
    for(int i=0;i<poly.n;i++){
        V a=poly.p[i],b=poly.p[(i+1)%poly.n];
        if((b-a).len2()<1.e-10)continue;
        for(int side=0;side<4;side++){
            if(mag(road.edge(a,side))+mag(road.edge(b,side))>1.e-7)continue;
            face(a,a-Y*.129,b-Y*.129,b,road.surface);
            break;
        }
    }
}

inline void build(){
    for(int i=0;i<count;i++){
        const Strip& s=strips[i];
        V p=s.center,l=s.along*s.length,w=s.side*s.width;
        pave(i,{{p-l-w,p-l+w,p+l+w,p+l-w},4},0);
    }
    count=0;
}
} // namespace Mesh::Pavement
