// Validate GPU records against the authoritative flight geometry.
// No graphics driver or third-party dependency is required.
#include "../engine/mirror.hpp"
#include <cstdio>
#include <cstdlib>
using namespace Mirror;
static int queries=0,maxVisits=0,hits=0;
static V xyz(F4 p){return {p.x,p.y,p.z};}
static double intersect(V p,V d,V a,V e,V f){
    V h=d.cross(f),v=p-a,w=v.cross(e);
    double det=e.dot(h);
    if(mag(det)<1.e-13)return 1.e9;
    double b=v.dot(h)/det,c=d.dot(w)/det,t=f.dot(w)/det;
    return b>=0.&&c>=0.&&b+c<=1.&&t>1.e-4?t:1.e9;
}
static bool slab(V p,V d,double high,F4 min,F4 max){
    double low=0.;
    auto test=[&](double x,double v,double a,double b){
        double t=(a-x)/v,u=(b-x)/v;
        low=mx(low,mn(t,u));high=mn(high,mx(t,u));
    };
    test(p.x,d.x,min.x,max.x);test(p.y,d.y,min.y,max.y);test(p.z,d.z,min.z,max.z);
    return low<=high;
}
static double trace(int part,V p,V ray){
    double t=140.;
    int j=roots[part],visits=0;
    while(j<tails[part]){
        F4 a=store[j],b=store[j+1];
        visits++;
        if(a.w<=j||a.w>tails[part]||b.w<0||b.w>leaf)std::abort();
        if(!slab(p,ray,t,a,b)){j=int(a.w);continue;}
        j+=2;
        for(int i=0;i<b.w;i++,j+=3)
            t=mn(t,intersect(p,ray,xyz(store[j]),xyz(store[j+1]),xyz(store[j+2])));
    }
    if(j!=tails[part])std::abort();
    if(visits>maxVisits)maxVisits=visits;
    return t;
}
static double direct(int part,V p,V d){
    auto b=parts[part][2];
    double t=140.;
    for(int i=b.start;i<b.start+b.solid;i+=3){
        V a=position(vertices[indices[i]]),q=position(vertices[indices[i+1]]),r=position(vertices[indices[i+2]]);
        t=mn(t,intersect(p,d,a,q-a,r-a));
    }
    return t;
}

int main(){
    initBodies();
    buildVehicle();
    int height=build();
    Rng rng{198746};
    auto point=[&](){return V{rng.get(-1.,1.),rng.get(-1.,1.),rng.get(-1.,1.)};};
    for(int part:target){
        V center=(xyz(store[roots[part]])+xyz(store[roots[part]+1]))*.5;
        V span=xyz(store[roots[part]+1])-center;
        for(int i=0;i<272;i++){
            V p=center+point().unit()*(span.len()*(i%4==1?.7:1.19));
            V d=(center+span*point()*.726-p).unit();
            double a=trace(part,p,d),b=direct(part,p,d);
            queries++;hits+=a<140.;
            if(mag(a-b)>.00011){
                std::fprintf(stderr,"part %d query %d distance %.9f vs %.9f\n",part,i,a,b);
                return 1;
            }
        }
    }
    std::printf("%d rays checked against full-resolution meshes, %d hits, max %d node visits, %d texture rows\n",queries,hits,maxVisits,height);
    return (maxVisits>640||height>=rows||hits<1000)?1:0;
}
