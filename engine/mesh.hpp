#pragma once
#include "bodies.hpp"

namespace Mesh {
using namespace Flight;

// Surface selects a microstructure. Diffuse albedo is specified in sRGB.
// The last two floats carry continuous material coordinates and the style ID.
enum Surface {
    MATTE, PAINT, RIB, ALUMINUM, CHROME, GRAPHITE, GOLD, GLASS, DECK, BEACON,
    STEEL, CONCRETE, GRASS, SOIL, SHINGLE, GRATE, CABLE, NOZZLE, RADIATOR,
    FOLIAGE, STONE, STRIP, DECAL, METALRIB, FILM, WINDOW, WATER, GRAVEL, GLOBE,
    SCRUB, HANGAR, TAR, MASONRY, DRAIN, RUNWAY, TAPE, BLANKET, INCONEL, LINER, HEAT_PANEL,
    SHIELD, POLISHED, VAPOR_FILM, SILICA, BRAZED, PRIMER, THROAT, KAPTON, FOAM, HARDSTAND,
    ROADBED
};
enum Part {
    STAGE1=FIRST, STAGE2=SECOND, INTERSTAGE=RING, LES=TOWER, SIVB=THIRD,
    CSM=COLUMBIA, LM=EAGLE, SLA0=PETAL0, ULLAGE=ULLAGE0,
    TRENCH=COUNT, LAUNCHER, TOWER_BASE, TOWER_PIPES, CRANE, TSM, ARM0,
    UTILITIES=ARM0+9, TANK_FARM, LIGHTS, BUILDINGS, BACKGROUND, VEG, ROAD,
    PAD_GROUND, FAR, SKYLINE, HGA_ARM, HGA_ARRAY, PROBE,
    TAIL_CARRIER, TAIL_VISOR, HOLD_STAND, HOLD_ARM, HOLD_COVER, PLATE0, NOSE_SHELL=PLATE0+9, RETRIEVAL, PARTS
};
struct Material{
    u32 rgb;
    int kind;
    double ao;
    constexpr Material(u32 c=0xffffff,int k=MATTE,double ao=1):rgb(c),kind(k),ao(ao){}
    constexpr Material dim(double a)const{return {rgb,kind,ao*a};}
    constexpr Material as(int k)const{return {rgb,k,ao};}
};
constexpr Material ivory(0xf3f2e9,PAINT), ink(0x191d20,PAINT), trim(0xb1b6b6,ALUMINUM),
    frost(0xeef2ef,PAINT),carbon(0x373a3e,GRAPHITE),silver(0xc3c6c4,CHROME),
    steel(0x878b8a,ALUMINUM),iron(0x43494e,STEEL),zinc(0xa5acae,STEEL),
    black(0x151718,GRAPHITE),copper(0xb27d56,ALUMINUM),bronze(0x806447,ALUMINUM),
    red(0xc43d24,PAINT),foil(0xffb549,GOLD),window(0x172a35,GLASS),
    seal(0x5a5c5b,GRAPHITE),hot(0xff4618,BEACON),light(0xffecc3,BEACON);

struct Vertex{
    float x,y,z,nx,ny,nz;
    u8 r,g,b,ao;
    float u,v,s;
};
static_assert(sizeof(Vertex)==40);
struct Batch{int start,size,solid;};
constexpr int MAX_V=1750000, MAX_I=4300000;
static Vertex vertices[MAX_V];
static u32 indices[MAX_I];
// The additional pad level shares the same vertices as the coarsest mesh.
constexpr int aerialLevel=3;
constexpr bool aerialPart(int part){
    return (part>=TRENCH&&part<=TANK_FARM)||(part>=TAIL_CARRIER&&part<NOSE_SHELL);
}
static Batch parts[PARTS][aerialLevel+1];
static double reach[PARTS][aerialLevel+1];
static int nv,ni,detail,group,segments;
static int firstVertex;
static Pose base;

inline void begin(int g,int lod){
    group=g; detail=lod; segments=lod==2?112:lod==1?56:24;
    firstVertex=nv;parts[g][lod].start=ni; base={};
}
inline void finish(){
    // Keep material cutouts in a separate, stable range. On tile GPUs this
    // allows the rest of the mesh to reject occluded fragments before PBR.
    Batch &batch=parts[group][detail];
    int front=batch.start,tail=MAX_I;
    for(int i=front;i<ni;i+=3){
        float style=vertices[indices[i]].s;
        if(style==float(SCRUB)||style==float(DECAL)){
            if(tail<ni+3)__builtin_trap();
            for(int k=0;k<3;k++)indices[--tail]=indices[i+k];
        }else{
            for(int k=0;k<3;k++)indices[front++]=indices[i+k];
        }
    }
    batch.solid=front-batch.start;
    while(tail<MAX_I)indices[front++]=indices[tail++];
    batch.size=ni-batch.start;
    // A conservative local sphere around the pose origin for rejecting
    // geometry outside either shadow camera. Include every mesh level.
    double radius2=0.;
    for(int i=firstVertex;i<nv;i++){
        auto &p=vertices[i];
        radius2=mx(radius2,V{p.x,p.y,p.z}.len2());
    }
    reach[group][detail]=root(radius2)+.1;
}
inline int vert(V p,V n,Material c,double u=0,double v=0){
    if(nv>=MAX_V)__builtin_trap();
    p=base*p;n=base.r*n;
    vertices[nv]={float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),
        u8(c.rgb>>16),u8(c.rgb>>8),u8(c.rgb),u8(255*clamp(c.ao)),float(u),float(v),float(c.kind)};
    return nv++;
}
inline void tri(int a,int b,int c){
    if(ni+3>MAX_I)__builtin_trap();
    indices[ni++]=a;indices[ni++]=b;indices[ni++]=c;
}
inline void quad(int a,int b,int c,int d){tri(a,b,c);tri(a,c,d);}
inline void face(V a,V b,V c,V d,Material m,double u=0,double v=0,double u1=1,double v1=1){
    V n=(b-a).cross(d-a).unit();
    int k=vert(a,n,m,u,v);vert(b,n,m,u1,v);vert(c,n,m,u1,v1);vert(d,n,m,u,v1);
    quad(k,k+1,k+2,k+3);
}
inline void triangle(V a,V b,V c,Material m){
    V n=(b-a).cross(c-a).unit();
    int k=vert(a,n,m);vert(b,n,m,1,0);vert(c,n,m,1,1);tri(k,k+1,k+2);
}
inline void panel(V p,V u,V v,Material m){
    face(p-u-v,p+u-v,p+u+v,p-u+v,m,0.,0.,u.len()*2.,v.len()*2.);
}
inline void obb(V center,V x,V y,V z,Material m){
    panel(center+x,y,z,m);panel(center-x,z,y,m);
    panel(center+y,z,x,m);panel(center-y,x,z,m.dim(.81));
    panel(center+z,x,y,m);panel(center-z,y,x,m);
}
inline void box(V p,V size,Material m){obb(p,X*(size.x*.5),Y*(size.y*.5),Z*(size.z*.5),m);}
inline void beam(V a,V b,double width,double depth,Material m,V normal=Z){
    V dir=(b-a).unit();
    if(mag(dir.dot(normal))>.998)normal=X;
    V x=dir.cross(normal).unit(),z=x.cross(dir);
    obb((a+b)*.5,x*(width*.5),(b-a)*.5,z*(depth*.5),m);
}
// Frusta and sweeps can have an open angular interval. Analytic normals stay
// circular, even when the mesh is replaced by the far-field tessellation.
inline void frustum(double y0,double y1,double r0,double r1,Material m,
                    int count=0,double start=0.,double arc=TAU,bool inner=false,
                    V center={},double ao0=1.,double ao1=1.){
    int n=count?count:segments;
    double slope=(r0-r1)/(y1-y0),scale=(inner?-1.:1.)/root(1+slope*slope);
    int k=nv;
    V radial=polar(start);
    double delta=arc/n,c=cos(delta),s=sin(delta);
    for(int i=0;i<=n;i++){
        V normal=(radial+Y*slope)*scale;
        double u=double(i)/n;
        vert(center+radial*r0+Y*y0,normal,m.dim(ao0),u,y0);
        vert(center+radial*r1+Y*y1,normal,m.dim(ao1),u,y1);
        if(i){
            if(inner)quad(k,k+2,k+3,k+1);else quad(k,k+1,k+3,k+2);
            k+=2;
        }
        radial={radial.x*c-radial.z*s,0,radial.x*s+radial.z*c};
    }
}
inline void cap(double y,double ro,double ri,Material m,int count=0,bool down=false,V center={}){
    int n=count?count:segments;
    int k=nv;V normal=down?-Y:Y;
    for(int i=0;i<=n;i++){
        V a=polar(TAU*i/n);
        vert(center+Y*y+a*ro,normal,m,a.x*ro,a.z*ro);
        vert(center+Y*y+a*ri,normal,m,a.x*ri,a.z*ri);
        if(i){
            if(down)quad(k,k+2,k+3,k+1);else quad(k,k+1,k+3,k+2);
            k+=2;
        }
    }
}
inline void cylinder(double y0,double y1,double r,Material m,int n=0,V p={},bool closed=true){
    frustum(y0,y1,r,r,m,n,0,TAU,false,p);
    if(closed){cap(y0,r,0,m,n,true,p);cap(y1,r,0,m,n,false,p);}
}
inline void tube(V a,V b,double r,Material m,int count=6,bool closed=false){
    Pose prev=base;
    V d=b-a; double l=d.len(); if(l<.00001)return;
    base=prev.then(a,Basis::along(d));
    cylinder(0,l,r,m,count,{},closed);
    base=prev;
}
inline void ellipsoid(V p,V size,Material mat,int n=12,int rings=6,
                   double lo=-PI/2.,double hi=PI/2.){
    int stride=n+1;
    for(int i=0;i<=rings;i++){
        double t=double(i)/rings,a=lerp(lo,hi,t),s=sin(a),c=cos(a);
        for(int j=0;j<=n;j++){
            V d=polar(j*TAU/n,c,s);
            V norm=V{d.x/size.x,d.y/size.y,d.z/size.z}.unit();
            int k=vert(p+d*size,norm,mat.dim(.83+.17*t),double(j)/n,t);
            if(j&&i)quad(k-stride-1,k-1,k,k-stride);
        }
    }
}
inline void torus(V p,double radius,double pipe,Material mat,int n=24,int sides=5,V axis=Y){
    Basis b=Basis::along(axis);
    for(int i=0;i<=n;i++){
        V a=b*polar(i*TAU/n);
        for(int j=0;j<=sides;j++){
            double angle=j*TAU/sides;
            V norm=a*cos(angle)+b.y*sin(angle);
            int k=vert(p+a*radius+norm*pipe,norm,mat,double(i)/n,double(j)/sides);
            if(i&&j)quad(k-sides-2,k-sides-1,k,k-1);
        }
    }
}
inline void band(double y,double r,double h,double add,Material c,int count=0){
    frustum(y-h*.5,y+h*.5,r+add,r+add,c,count);
    if(detail>0){
        cap(y+h*.5,r+add,r-.004,c,count);cap(y-h*.5,r+add,r-.004,c.dim(.65),count,true);
    }
}
inline void rbox(double angle,double r,double y,double d,double h,double w,Material mat){
    V dir=polar(angle);
    obb(dir*r+Y*y,dir*(d*.5),Y*(h*.5),dir.cross(Y)*(w*.5),mat);
}
inline void decal(double angle,double y,double radius,double wid,double height,int slot,Material c=ivory){
    // A calibrated atlas of stencils wraps each run around the cylinder.
    int n=detail?14:5;
    double w=slot==0?.331:slot==1?.093:1.;
    double h=slot==2||slot==12?.531:slot==6?.196:slot==3||slot==4||slot==5||slot==7||slot>12?.385:1.;
    int k=nv;
    for(int i=0;i<=n;i++){
        double u=double(i)/n;
        V dir=polar(angle+(.5-u)*wid/radius);
        for(int j=0;j<2;j++)vert(dir*radius+Y*(y+(.5-j)*height),dir,c.as(DECAL),
          ((slot%4)+.5+w*(u-.5))/4.,((slot/4)+.5+h*(j-.5))/4.);
        if(i){quad(k,k+1,k+3,k+2);k+=2;}
    }
}
inline void cable(V a,V b,V sag,double width,Material m,int count=9,int sides=5){
    V prev=a;
    for(int j=1;j<=count;j++){
        double t=double(j)/count;
        V next=mix(a,b,t)+sag*(4*t*(1-t));
        tube(prev,next,width,m,sides);prev=next;
    }
}
} // namespace Mesh
