#pragma once
// The Wasm target is freestanding. The only imported functions are real-valued
// elementary functions provided by the host. Geometry never crosses the ABI
// in a JavaScript object.
#ifdef __wasm__
#define API(name) extern "C" __attribute__((export_name(#name)))
extern "C" {
    double sin(double); double cos(double); double atan2(double,double);
    double asin(double); double acos(double); double exp(double);
    double pow(double, double); double log(double); double tan(double);
    void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) {
        return __builtin_memcpy(d,s,n);
    }
    void *memset(void *d, int c, __SIZE_TYPE__ n) {
        return __builtin_memset(d,c,n);
    }
}
#else
#include <cmath>
#include <cstdio>
#define API(name) extern "C"
#endif

using u32 = unsigned;
using u8 = unsigned char;
constexpr double PI=3.14159265358979323846, TAU=PI*2., rad=PI/180.;
inline double sq(double x) {return x*x;}
inline double root(double x){return __builtin_sqrt(x);}
inline double flr(double x){return __builtin_floor(x);}
inline double mag(double x){return __builtin_fabs(x);}
inline double mn(double a,double b){return a<b?a:b;}
inline double mx(double a,double b){return a>b?a:b;}
inline double clamp(double v,double lo=0.,double hi=1.){return mn(hi,mx(lo,v));}
inline double fraction(double x){return x-flr(x);}
inline double ramp(double a,double b,double t){return clamp((t-a)/(b-a));}
inline double ease(double t){return t*t*(3.-2.*t);}
inline double smooth(double a,double b,double t){return ease(ramp(a,b,t));}
inline double pulse(double a,double b,double c,double d,double t){return smooth(a,b,t)*smooth(d,c,t);}
inline double lerp(double a,double b,double t){return a+(b-a)*t;}
inline double herm(double t,double start,double end,double a,double b,double va,double vb){
    double u=ramp(start,end,t);
    return lerp(a,b,ease(u))+u*(1-u)*(end-start)*(va*(1-u)-vb*u);
}
inline u32 hash32(u32 a) {
    a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU;
    return a^(a>>16);
}
struct Rng{
    u32 n;
    double get(){return (hash32(++n)>>8)*(1./16777216.);}
    double get(double a,double b){return lerp(a,b,get());}
};

struct V {
    double x=0,y=0,z=0;
    constexpr V operator-() const{return {-x,-y,-z};}
    constexpr V operator+(V b) const{return {x+b.x,y+b.y,z+b.z};}
    constexpr V operator-(V b) const{return {x-b.x,y-b.y,z-b.z};}
    constexpr V operator*(V b) const{return {x*b.x,y*b.y,z*b.z};}
    constexpr V operator*(double k) const{return {x*k,y*k,z*k};}
    constexpr V operator/(double k) const{return {x/k,y/k,z/k};}
    V &operator+=(V b){return *this=*this+b;}
    V &operator-=(V b){return *this=*this-b;}
    V &operator*=(double k){return *this=*this*k;}
    constexpr double dot(V v)const{return x*v.x+y*v.y+z*v.z;}
    constexpr V cross(V v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    constexpr double len2()const{return dot(*this);}
    double len()const{return root(len2());}
    V unit()const{return *this/mx(1.e-16,len());}
    V rotate(V axis,double angle)const{
        double c=cos(angle),s=sin(angle);
        return *this*c+axis.cross(*this)*s+axis*((1-c)*axis.dot(*this));
    }
};
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1},white{1,1,1};
inline V mix(V a,V b,double t){return a+(b-a)*t;}
inline V polar(double angle,double r=1,double y=0){return {r*cos(angle),y,r*sin(angle)};}
inline V perp(V v){return (mag(v.x)<.86?X:Z).cross(v).unit();}

struct Basis{
    V x=X,y=Y,z=Z;
    V operator*(V p)const{return x*p.x+y*p.y+z*p.z;}
    Basis operator*(Basis b)const{return {*this*b.x,*this*b.y,*this*b.z};}
    V inverse(V p)const{return {x.dot(p),y.dot(p),z.dot(p)};}
    Basis turn(V axis,double a)const{
        return {x.rotate(axis,a),y.rotate(axis,a),z.rotate(axis,a)};
    }
    static Basis around(V axis,double a){return Basis{}.turn(axis,a);}
    static Basis along(V axis){
        V y=axis.unit(),x=perp(y);
        return {x,y,x.cross(y)};
    }
};
struct Pose {
    V p;
    Basis r;
    V operator*(V q)const{return p+r*q;}
    Pose then(V q,Basis b={})const{return {*this*q,r*b};}
    Pose about(V pivot,V axis,double a)const{
        Basis b=Basis::around(axis,a);
        return then(pivot-b*pivot,b);
    }
};
struct F4{
    float x,y,z,w;
    void set(V p,double a=0){x=p.x;y=p.y;z=p.z;w=a;}
    void set(double a=0,double b=0,double c=0,double d=0){x=a;y=b;z=c;w=d;}
};

