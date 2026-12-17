#pragma once
#include "flight.hpp"
namespace Acoustics {
// Synthesize a repeatable acoustic field. Web Audio follows the retarded
// emission clock for the plume and the local clock for the atmosphere.
constexpr int frequency=24000, length=frequency*16, join=frequency/4;
constexpr int waveFrames=frequency,waterFrames=frequency*8;
constexpr int startFrames=frequency*7;
static float samples[length*4+waveFrames+waterFrames*2+startFrames];
// Trapezoidal state-variable bandpass. Both integrators use the current
// sample. Forward stepping becomes unstable for the wide spray resonance
// above 4 kHz at the 24 kHz source rate.
struct Resonance{
    double low=0,band=0,y=0,a1=0,a2=0,a3=0;
    void set(double hz,double q){
        double g=tan(PI*hz/frequency);
        a1=1./(1.+g*(g+1./q));a2=g*a1;a3=g*a2;
    }
    inline double next(double a){
        double v=a-low;
        y=a1*band+a2*v;
        double z=low+a2*band+a3*v;
        band=2.*y-band;
        low=2.*z-low;
        return y;
    }
};
inline double soft(double v){return v/root(1.+v*v);}
// A double pressure pulse with reflections in the ground layer. The
// live path triggers this waveform at a fixed observer's Mach-cone crossing.
inline void shockWave(float* out){
    Rng rng{874927};
    Resonance head,tail,refl;
    head.set(74.3,1.34);tail.set(22.1,1.87);refl.set(174.,.88);
    double bass=.0;
    for(int i=0;i<waveFrames;i++){
        const double t=i/double(frequency);
        double air=rng.get(-1.,1.);
        auto pulseN=[](double t){
            double a=t/.126;
            return a>0.&&a<1.?(1.-2.*a)*smooth(.0,.0014,t)*smooth(.126,.121,t):0.;
        };
        double n=pulseN(t)+.294*pulseN(t-.038)+.127*pulseN(t-.097);
        double blast=exp(-8.*t)+.96*exp(-10.5*mag(t-.126));
        double b=head.next(n+.314*air*blast)+tail.next(n+.623*air*blast)*1.37;
        double diffuse=refl.next(air*blast);
        bass+=.008*(n-bass);
        out[i]=float(soft((n-bass)*1.07+.848*b+2.87*diffuse+.019*air*blast));
    }
}
// The high-speed impact pushes a widening front across the water.
// A second wash comes from the falling curtain. The bubble resonances
// and fine spray are decorrelated across the stereo channels.
inline void water(float *out,int channel){
    Rng rng{u32(193781+374*channel)},common{532788};
    Resonance whump,hull,wake,foam,bubbles,air;
    whump.set(31.4,1.12);hull.set(74.,1.5);wake.set(185.,.963);
    foam.set(1190.,.647);bubbles.set(493.,.891);air.set(4830.,.52);
    double bubble=0.,slow=0.;
    for(int i=0;i<waterFrames;i++){
        double t=i/double(frequency),n=rng.get(-1.,1.),b=common.get(-1.,1.);
        double ledge=smooth(.0,.042,t)*exp(-2.04*t);
        double plunge=smooth(.0,.196,t)*exp(-1.156*t);
        double swell=pulse(.156,.697,.775,2.41,t)*.53+pulse(1.,2.66,2.97,6.17,t)*.34;
        double falls=pulse(1.386,2.59,3.13,7.61,t);
        if(rng.get()<.0037){
            bubbles.set(rng.get(391.,2761.),rng.get(1.86,5.7));
            bubble=rng.get(.24,1.);
        }
        bubble*=.974;
        slow+=.00046*(n-slow);
        double body=whump.next(b)*10.915+hull.next(b*.76+.38*n)*6.743;
        double contact=exp(-7.*t)*sin((87.-19.*t)*TAU*t);
        double mass=ledge*(body+.692*contact)+wake.next(n)*3.04*(plunge+swell*.91);
        double splash=foam.next(n)*1.736*(plunge+.647*swell)+air.next(n)*.559*(ledge+.381*falls);
        splash+=bubbles.next(n*bubble)*.714*(.739*falls+.321*swell);
        out[i]=float(soft(mass+splash*clamp(.91+slow*13.,.46,1.71))*smooth(8.,6.,t));
    }
}
// Propagate a periodic pressure record through a finite amount of
// nonlinear steepening. In retarded time x a compression arrives earlier
// than the surrounding air. For u = -p the lossless equation becomes
// u_z + u u_x = 0. The Hopf-Lax solution integrates u once, builds the
// lower envelope of parabolas, then differences the potential to get
// cell-averaged pressure. Intersecting characteristics merge into shocks.
//
// z is the advance in samples at one RMS of source pressure. The two
// calibrated paths describe the distributed plume, not an SPL meter.
inline void propagate(const float* in,float* out,double z,double dry){
    constexpr int block=2048,pad=384;
    struct Arc{double phi,left;int j;};
    Arc hull[block+2*pad+1];
    // Input is bounded to 5 RMS, so a ray can move at most 5*z. Include
    // the same apron at a block boundary and at the circular record seam.
    for(int base=0;base<length;base+=block){
        const int count=int(mn(block,length-base));
        int n=0;
        double phi=0.;
        for(int j=-pad;j<=count+pad;j++){
            double left=-1e30;
            while(n){
                const Arc &q=hull[n-1];
                left=.5*(j+q.j)+z*(phi-q.phi)/(j-q.j);
                if(left>q.left)break;
                --n;
            }
            hull[n]={phi,n?left:-1e30,j};++n;
            phi-=in[(base+j+length)%length];
        }
        int k=0;
        double previous=0.;
        for(int i=0;i<=count;i++){
            while(k+1<n&&hull[k+1].left<=i)++k;
            const double u=hull[k].phi+.5*sq(i-hull[k].j)/z;
            if(i){
                int h=base+i-1;
                double p=lerp(previous-u,in[h],dry);
                out[h]=float(soft(.242*p));
            }
            previous=u;
        }
    }
}

// The five slow jet cores fluctuate independently. Smaller turbulent
// structures share a modulated envelope. The positive tail of the
// pressure distribution is stronger than the rarefactions.
inline void engines(){
    float* input=samples+2*length; // reuse the ambient channel as scratch
    Rng rng{78951},motion{44619};
    Resonance jet[5],buffet[5],heave,burst,body,roll,roar,grit,spray,treble;
    constexpr double f[]={8.78,11.92,15.38,17.1,23.3};
    for(int j=0;j<5;j++){
        jet[j].set(f[j],1.192);
        buffet[j].set(2.183+j*.718,.83);
    }
    heave.set(.889,.78);burst.set(13.03,.737);
    body.set(51.2,1.024);roll.set(93.,.896);roar.set(177.,.791);
    grit.set(412.,.74);spray.set(1241.,.721);treble.set(3920.,.66);
    for(int i=-frequency;i<length+join;i++){
        const double swell=clamp(1.+heave.next(motion.get(-1.,1.))*52.,.36,2.12);
        double large=0.;
        for(int j=0;j<5;j++){
            const double power=clamp(.96+buffet[j].next(motion.get(-1.,1.))*33.,.21,2.2);
            large+=jet[j].next(rng.get(-1.,1.))*power;
        }
        double mass=large*19.1+body.next(rng.get(-1.,1.))*6.22;
        double mid=roll.next(rng.get(-1.,1.))*5.19+roar.next(rng.get(-1.,1.))*3.4;
        // Fine noise gathers in packets on the pressure crests, with a
        // separate, faster modulation from jet mixing.
        const double packet=clamp(.80+burst.next(motion.get(-1.,1.))*41.3+.36*mass,.056,3.205);
        double fine=grit.next(rng.get(-1.,1.))*1.743+spray.next(rng.get(-1.,1.))*.62
                   +treble.next(rng.get(-1.,1.))*.221;
        double v=swell*(mass+mid*(.38+.62*packet)+fine*packet);
        v+=.094*(v*v-1.);
        if(i<0)continue;
        const int k=i%length;
        if(i>=length){
            const double blend=ease(double(k)/join);
            v=(1.-blend)*v+blend*input[k];
        }
        input[k]=float(v);
    }
    double mean=0.,power=0.;
    for(int i=0;i<length;i++){mean+=input[i];power+=sq(input[i]);}
    mean/=length;
    double gain=1./root(power/length-mean*mean);
    for(int i=0;i<length;i++)input[i]=float(clamp((input[i]-mean)*gain,-5.,5.));
}

// Seven seconds from the first start solenoid. Valve flow precedes
// chamber lighting. A compression and a slower returning wave follow
// each separate pressure rise. Flight and sound share f1Power().
struct Startup {
    Rng rng{490123};
    Resonance gas,spin,duct,slab;
    double opening[5]={},pressure[5]={},rotor=0.,average=0.,pulseTail=0.,valveFlow=0.;
    void initialize(){
        gas.set(541.,.61);spin.set(130.,.83);duct.set(61.32,1.91);slab.set(18.71,1.53);
    }
    void render(float* out,int begin,int end){
        constexpr double heat[]={.953,.884,.886,.926,1.};
        for(int i=begin;i<end;i++){
            const double t=i/double(frequency)+Flight::f1Start[4];
            double pop=0.,feed=0.,light=0.,rpm=0.,mechanical=0.;
            for(int j=0;j<5;j++){
                const double age=t-Flight::f1Start[j];
                double drive=Flight::f1Power(t,j);
                double filling=smooth(.0,.19,drive);
                if(!opening[j]&&drive>.071)opening[j]=t;
                // The rapid rise in chamber pressure couples to the ducts.
                double slope=mx(0.,drive-pressure[j])*frequency;
                pressure[j]=drive;
                if(age<0.)continue;
                mechanical+=pulse(.0,.013,.031,.245,age);
                feed+=smooth(.05,.523,age)*(.82+.71*smooth(1.2,3.1,age))*(1.-smooth(.01,.617,drive));
                rpm+=smooth(.54,3.8,age)*.2;
                light+=.17*slope+filling*(1.-drive);
                if(opening[j]){
                    double u=t-opening[j];
                    pop+=heat[j]*(smooth(0.,.0027,u)*exp(-25.*u)-.761*smooth(.007,.025,u)*exp(-12.1*u));
                }
            }
            rotor+=(49.+41.6*rpm)/frequency;
            double a=rng.get(-1.,1.),b=rng.get(-1.,1.);
            valveFlow+=.0021*(feed-valveFlow);
            pulseTail=mx(light,pulseTail*.99987);
            double valve=valveFlow*(gas.next(a)*.021+spin.next(b)*.114+
                .00146*(sin(TAU*rotor*3.78)+sin(TAU*rotor*9.81)));
            double surge=duct.next(.273*pop+b*(.619*pulseTail+.144*mechanical));
            double response=slab.next(.146*pop+a*(.924*pulseTail+.354*mechanical));
            double x=.814*pop+.91*surge+1.24*response+.428*valve+.0048*b*mechanical
                     +.0037*a*light+.067*gas.y*pulseTail;
            average+=.0034*(x-average);
            out[i]=float(soft(x-average)*smooth(.51,-.24,t));
        }
    }
};

inline void atmosphere(){
    Rng r{601827};
    Resonance gust,air,wind,vent;
    gust.set(.833,.61);air.set(181.,.833);wind.set(74.,.752);vent.set(2157.,.59);
    for(int i=0;i<length+join;i++){
        double envelope=clamp(.937+gust.next(r.get(-1.,1.))*45.,.25,1.97);
        const double a=r.get(-1.,1.),b=r.get(-1.,1.);
        double out[2]={soft((wind.next(a)*2.18+air.next(a)*1.22+.061*a)*envelope),
                       soft(vent.next(b)*1.14+b*.086)};
        int k=i%length;
        for(int j=0;j<2;j++){
            float &dst=samples[k+(j+2)*length];
            dst=float(i<length?out[j]:lerp(out[j],dst,ease(double(k)/join)));
        }
    }
}
// Work in order during shader compilation. The two propagation passes
// consume the scratch channel before atmosphere() fills it with wind.
constexpr int ignitionSteps=startFrames/frequency;
constexpr int steps=2+ignitionSteps+4;
inline float* preparePart(int step){
    static Startup startup;
    float* effects=samples+4*length;
    if(step==0){
        startup={};startup.initialize();
        shockWave(effects);water(effects+waveFrames,0);
    }else if(step==1){
        water(effects+waveFrames+waterFrames,1);
    }else if(step>=2&&step<2+ignitionSteps){
        // Preserve valve timing and resonator states across timer yields.
        startup.render(effects+waveFrames+waterFrames*2,(step-2)*frequency,(step-1)*frequency);
    }else switch(step-2-ignitionSteps){
    case 0: engines();break;
    case 1: propagate(samples+2*length,samples,3.05,.271);break;
    case 2: propagate(samples+2*length,samples+length,24.36,.034);break;
    case 3: atmosphere();return samples;
    }
    return nullptr;
}
inline void build(){
    for(int i=0;i<steps;i++)preparePart(i);
}
}
