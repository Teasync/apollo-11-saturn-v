#pragma once
#include "flight.hpp"

// Directional wave spectra evaluated at absolute mission time. Each
// logarithmic band is another patch of the same sea. Wavelengths span
// several hundred metres down to the shortest gravity-capillary waves.
namespace Ocean {
using namespace Flight;
constexpr int N=128, cells=N*N, oceanBands=4, lagoonBands=3, count=oceanBands+lagoonBands;
struct Band{
    double length,peak,minLambda,maxLambda,direction,spread,rms,vertical,depth=0.;
};
constexpr Band band[count]={
    {927.41,81.,20.,330.,2.64,10.,.032,1.77},
    {113.27,16.,2.88,23.1,-1.144,3.5,.074,.571},
    {15.73,3.5,.401,3.32,-1.44,2.,.078,.078},
    {2.114,.58,.0534,.481,-1.19,1.21,.072,.012},
    // Short, fetch-limited waves for the southeast remote camera. Assume
    // a shallow basin with a southerly breeze. Depth and wind exposure
    // are reconstructed, not a survey of this particular pond in 1969.
    {31.35,3.41,.79,9.6,-1.505,6.83,.026,.041,1.68},
    {5.76,.748,.134,.854,-1.31,3.53,.037,.011,1.68},
    {.936,.151,.023,.169,-1.65,1.74,.024,.00162,1.68}
};
struct Complex {
    float r=0,i=0;
    Complex operator+(Complex b)const{return {r+b.r,i+b.i};}
    Complex operator-(Complex b)const{return {r-b.r,i-b.i};}
    Complex operator*(Complex b)const{return {r*b.r-i*b.i,r*b.i+i*b.r};}
    Complex operator*(float b)const{return {r*b,i*b};}
    Complex conjugate()const{return {r,-i};}
};
struct Pair{Complex h,gradient;};
struct Mode {float kx,kz,omega,phase,amplitude;int index;};
static Mode spectrum[count][cells];
static int live[count],reverse[N];
static Complex twiddle[N/2],positive[cells];
static Pair field[cells];
static u8 texture[count][cells][4];
inline int flip(int k){return ((N-k%N)%N)+((N-k/N)%N)*N;}
inline void init(){
    for(int j=0;j<N;j++){
        int x=j,y=0;for(int k=1;k<N;k*=2){y=(y<<1)|(x&1);x>>=1;}
        reverse[j]=y;
        if(j<N/2)twiddle[j]={float(cos(TAU*j/N)),float(sin(TAU*j/N))};
    }
    for(int a=0;a<count;a++){
        auto d=band[a];
        Rng rng{unsigned(191+4997*a)};
        double variance=0.;
        live[a]=0;
        double dk=TAU/d.length,peak=TAU/d.peak;
        for(int j=-N/2+1;j<N/2;j++)for(int i=-N/2+1;i<N/2;i++){
            if(!i&&!j)continue;
            double x=dk*i,z=dk*j,k=root(x*x+z*z);
            double wavelength=TAU/k;
            if(wavelength<d.minLambda||wavelength>d.maxLambda)continue;
            // The deep-water f^-5 spectrum in a two-dimensional wave-
            // number domain. Directional spreading is narrower in swell.
            double dir=(x*cos(d.direction)+z*sin(d.direction))/k;
            double focus=pow(mx(.0,dir),d.spread)+.037;
            double peakRatio=peak/k;
            double psd=exp(-1.25*peakRatio*peakRatio)*focus*sq(dk/(k*k));
            double amplitude=root(-2.*log(mx(1.e-9,rng.get()))*psd);
            variance+=.5*amplitude*amplitude*k*k;
            // tanh(kh) in the dispersion relation. Use a nonpositive
            // exponent so the capillary range cannot overflow in Wasm.
            double decay=d.depth>0.?exp(-2.*d.depth*k):0.;
            double omega=root((9.80665*k+.000072*k*k*k)*(1.-decay)/(1.+decay));
            int index=(j+N)%N*N+(i+N)%N;
            spectrum[a][live[a]++]={float(x),float(z),float(omega),float(rng.get(0.,TAU)),float(amplitude),index};
        }
        // The prescribed rms slopes represent a light onshore swell and
        // a local breeze. They are not measurements of the launch sea.
        for(int i=0;i<live[a];i++)spectrum[a][i].amplitude*=float(d.rms/root(variance));
    }
}
// Two packed complex inverse FFTs give the surface elevation, curvature,
// and both horizontal derivatives. Inputs are in bit-reversed order.
inline void transform(int first,int step){
    for(int half=1;half<N;half*=2){
        for(int k=0;k<half;k++){
            Complex phase=twiddle[k*N/(half*2)];
            for(int j=k;j<N;j+=2*half){
                auto &left=field[first+j*step],&right=field[first+(j+half)*step];
                Complex h=right.h*phase,g=right.gradient*phase;
                right={left.h-h,left.gradient-g};left={left.h+h,left.gradient+g};
            }
        }
    }
}
inline u8 encode(float a){return u8(clamp(128.5+127.*a,.0,255.));}
inline void solve(int a,double t){
    for(int j=0;j<cells;j++){positive[j]={};field[j]={};}
    for(int j=0;j<live[a];j++){
        auto v=spectrum[a][j];
        double arg=v.phase-v.omega*t;
        positive[v.index]=Complex{float(cos(arg)),float(sin(arg))}*v.amplitude;
    }
    for(int j=0;j<live[a];j++){
        auto v=spectrum[a][j];
        int k=v.index,index=reverse[k%N]+N*reverse[k/N];
        Complex h=(positive[k]+positive[flip(k)].conjugate())*.5f;
        float k2=v.kx*v.kx+v.kz*v.kz;
        // Normalize before packing elevation and curvature together.
        // Otherwise the high-frequency Laplacian loses height precision.
        field[index]={h*Complex{float(1./band[a].vertical),float(.08*band[a].peak)*k2},h*Complex{-v.kz,v.kx}};
    }
    for(int i=0;i<N;i++)transform(i*N,1);
    for(int i=0;i<N;i++)transform(i,N);
    for(int k=0;k<cells;k++){
        auto &v=field[k];
        auto p=texture[a][k];
        float gain=a<oceanBands?2.68f:7.6f;
        p[0]=encode(v.gradient.r*gain);p[1]=encode(v.gradient.i*gain);
        p[2]=encode(v.h.r);p[3]=encode(v.h.i);
        v.h.r*=float(band[a].vertical);v.h.i/=float(.08*band[a].peak);
    }
}
inline u8* sample(double t,int levels){
    for(int j=0;j<levels;j++)solve(j,t);
    return texture[0][0];
}
// Export the same discrete spectrum for the web player's GPU transform.
// Reuse FFT scratch. Calls are synchronous and the next transform
// rebuilds every coefficient, including the zero and Nyquist rows.
inline Pair* spectralAtlas(int a){
    static_assert(sizeof(Pair)==4*sizeof(float));
    if(a<0||a>=count)return nullptr;
    for(int k=0;k<cells;k++)field[k]={};
    for(int j=0;j<live[a];j++){
        auto v=spectrum[a][j];
        field[v.index]={{v.amplitude,v.phase},{v.omega,0.f}};
    }
    return field;
}
inline float* spectralInfo(){
    static float params[count][4];
    for(int i=0;i<count;i++){
        params[i][0]=float(TAU/band[i].length);
        params[i][1]=float(1./band[i].vertical);
        params[i][2]=float(.08*band[i].peak);
        params[i][3]=i<oceanBands?2.68f:7.6f;
    }
    return params[0];
}
inline u8* sheltered(double t){
    for(int j=oceanBands;j<count;j++)solve(j,t);
    return texture[oceanBands][0];
}
} // namespace Ocean
