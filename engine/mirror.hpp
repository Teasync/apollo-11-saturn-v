#pragma once
// Local-space, threaded binary hierarchies for secondary rays. All poses
// are evaluated by the same Scene used in the raster and shadow passes.
// Only the roots and instance transforms change with mission time.
#include "renderer.hpp"
namespace Mirror {
using namespace Mesh;
constexpr int width=1024,rows=1024,capacity=width*rows;
constexpr int maxFaces=100000,leaf=5,bins=10;
constexpr int target[]={CSM,LM,SIVB,PROBE,HGA_ARM,HGA_ARRAY,SLA0,SLA0+1,SLA0+2,SLA0+3,LES,INTERSTAGE,STAGE2};
constexpr int instances=sizeof(target)/sizeof(*target);
static F4 store[capacity];
static F4 poses[instances*4];
static int used=0,roots[PARTS],tails[PARTS];
struct Box{
    V lo{1.e6,1.e6,1.e6},hi{-1.e6,-1.e6,-1.e6};
    void add(V p){
        lo={mn(lo.x,p.x),mn(lo.y,p.y),mn(lo.z,p.z)};
        hi={mx(hi.x,p.x),mx(hi.y,p.y),mx(hi.z,p.z)};
    }
    void extend(Box b){add(b.lo);add(b.hi);}
    double area()const{V d=hi-lo;return d.x*d.y+(d.x+d.y)*d.z;}
};
struct Entry{
    int first;
    float center[3],lo[3],hi[3];
    Box box()const{return {{lo[0],lo[1],lo[2]},{hi[0],hi[1],hi[2]}};}
};
static Entry list[maxFaces];
inline int reserve(int n){
    int begin=used;used+=n;
    if(used>capacity)__builtin_trap();
    return begin;
}
inline V position(Vertex a){return {a.x,a.y,a.z};}
// Three 24-bit integers in the unused w lanes of a triangle contain
// its sRGB base colour, surface number and three interpolated normals.
inline int encode(Vertex v,int channel,int part){
    V n={v.nx,v.ny,v.nz};
    n=n/mx(.000001,mag(n.x)+mag(n.y)+mag(n.z));
    double x=n.x,y=n.y;
    if(n.z<0.){
        x=(1.-mag(n.y))*(n.x<0.?-1.:1.);
        y=(1.-mag(n.x))*(n.y<0.?-1.:1.);
    }
    return (channel<<16)|(((int(v.s)>>(part*2))&3)<<14)|
      (int(clamp(x*.5+.5)*127.+.5)<<7)|int(clamp(y*.5+.5)*127.+.5);
}
inline void writeTriangle(int i){
    int a=list[i].first;
    Vertex p=vertices[indices[a]],q=vertices[indices[a+1]],r=vertices[indices[a+2]];
    V origin=position(p);
    int j=reserve(3);
    store[j].set(origin,encode(p,p.r,0));
    store[j+1].set(position(q)-origin,encode(q,p.g,1));
    store[j+2].set(position(r)-origin,encode(r,p.b,2));
}
struct Bin{
    Box box;
    int faces=0;
    void take(Bin b){if(b.faces){box.extend(b.box);faces+=b.faces;}}
    double cost()const{return faces?faces*box.area():0.;}
};
inline void buildNode(int first,int end,int depth){
    int here=reserve(2);
    int count=end-first;
    Box b;
    for(int i=first;i<end;i++)b.extend(list[i].box());
    // Child ranges are contiguous. The escape index in a missed node
    // jumps past the entire subtree, removing the GPU traversal stack.
    store[here].set(b.lo-white*.000067);
    store[here+1].set(b.hi+white*.000067);
    if(count<=leaf){
        store[here+1].w=float(count);
        for(int i=first;i<end;i++)writeTriangle(i);
    }else{
        int axis=-1;
        double best=1.e100,plane=0;
        if(depth<28)for(int j=0;j<3;j++){
            float a=1.e6,b=-1.e6;
            for(int i=first;i<end;i++){
                float v=list[i].center[j];if(v<a)a=v;if(v>b)b=v;
            }
            if(b-a<.000032)continue;
            Bin bucket[bins]{},prefix{},suffix{};
            double inv=bins/(b-a);
            for(int i=first;i<end;i++){
                int k=int(mn(bins-1,(list[i].center[j]-a)*inv));
                bucket[k].faces++;bucket[k].box.extend(list[i].box());
            }
            double right[bins];
            for(int i=bins-1;i>0;i--){suffix.take(bucket[i]);right[i]=suffix.cost();}
            for(int i=0;i<bins-1;i++){
                prefix.take(bucket[i]);
                if(!prefix.faces||prefix.faces>=count)continue;
                double score=prefix.cost()+right[i+1];
                if(score<best){best=score;axis=j;plane=a+(i+1.)/inv;}
            }
        }
        int cut=first;
        if(axis>=0)for(int i=first;i<end;i++){
            if(list[i].center[axis]>=plane)continue;
            if(i!=cut){
                auto tmp=list[cut];list[cut]=list[i];list[i]=tmp;
            }
            cut++;
        }
        if(cut==first||cut==end)cut=(first+end)/2;
        buildNode(first,cut,depth+1);
        buildNode(cut,end,depth+1);
    }
    store[here].w=float(used);
}
inline void append(int part){
    auto b=parts[part][2];
    int count=0;
    for(int j=b.start;j<b.start+b.solid;j+=3){
        V a=position(vertices[indices[j]]),q=position(vertices[indices[j+1]]),
          r=position(vertices[indices[j+2]]);
        if((q-a).cross(r-a).len2()<1.e-17)continue;
        if(count>=maxFaces)__builtin_trap();
        Box box;box.add(a);box.add(q);box.add(r);
        V c=(a+q+r)/3.;
        list[count++]={j,{float(c.x),float(c.y),float(c.z)},
            {float(box.lo.x),float(box.lo.y),float(box.lo.z)},
            {float(box.hi.x),float(box.hi.y),float(box.hi.z)}};
    }
    roots[part]=used;
    if(count)buildNode(0,count,0);
    tails[part]=used;
}
inline int build(){
    if(!used)for(int part:target)append(part);
    return (used+width-1)/width;
}
inline F4* update(const Scene& s,V eye){
    int i=0;
    for(int part:target){
        bool body=part<COUNT;
        if(body&&!exists(part,s.t))continue;
        if(s.t<separate&&(part==LM||part==HGA_ARM||part==HGA_ARRAY))continue;
        if(s.t<escape&&part==PROBE)continue;
        Pose p=s.body[COLUMBIA];
        if(body)p=s.hardware(part);
        else if(part==PROBE)p=probePose(p,s.t);
        else if(part==HGA_ARM)p=boomPose(p,s.t);
        else if(part==HGA_ARRAY)p=arrayPose(boomPose(p,s.t),s.t);
        if((p.p-eye).len2()>sq(4800.))continue;
        poses[i++].set(p.r.x,roots[part]);
        poses[i++].set(p.r.y,tails[part]);
        poses[i++].set(p.r.z,part);
        poses[i++].set(p.p-eye,1.);
    }
    if(i<instances*4)poses[i].set(0.,0.,0.,-1.);
    return poses;
}
} // namespace Mirror
