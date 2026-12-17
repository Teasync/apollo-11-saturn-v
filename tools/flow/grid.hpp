#pragma once
// Offline grid for the two scales of the launch. All distances are metres,
// velocities m/s, and time seconds. Clang or GCC vector arithmetic keeps
// all three velocity components and the transported aerosol together.
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <functional>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif
namespace Flow {
using std::max;
using std::min;
using std::clamp;
using Q=float __attribute__((vector_size(16)));
inline Q vec(float a=0,float b=0,float c=0,float d=0){return Q{a,b,c,d};}
inline Q mix(Q a,Q b,float t){return a+(b-a)*t;}
inline Q small(Q a,Q b){return a<b?a:b;}
inline Q big(Q a,Q b){return a>b?a:b;}
inline Q cross(Q a,Q b){
    return vec(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]);
}
inline float norm(Q q){return sqrtf(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);}
inline float window(float a,float b,float t){
    float u=clamp((t-a)/(b-a),0.f,1.f);
    return u*u*(3-2*u);
}
inline float pulse(float a,float b,float c,float d,float t){
    return window(a,b,t)*window(d,c,t);
}
inline float sq(float x){return x*x;}
inline float rand01(unsigned seed){
    unsigned h=seed;
    h^=h>>16;h*=0x7feb352dU;h^=h>>15;h*=0x846ca68bU;h^=h>>16;
    return float(h>>8)/16777216.f;
}
template<typename F> inline void parallel(int count,F fn){
#ifdef __APPLE__
    dispatch_apply_f(count,dispatch_get_global_queue(QOS_CLASS_UTILITY,0),&fn,[](void* ptr,size_t i){
        (*static_cast<F*>(ptr))(int(i));
    });
#else
    #pragma omp parallel for schedule(static)
    for(int i=0;i<count;++i)fn(i);
#endif
}
template<int X,int Y,int Z,bool repeat=false> struct Grid {
    static constexpr int row=X+2,plane=row*(Y+2),cells=plane*(Z+2);
    static constexpr int nx=X,ny=Y,nz=Z;
    static int at(int x,int y,int z){return x+y*row+z*plane;}
    static constexpr int stride[3]={1,row,plane};
    static constexpr int count[3]={X,Y,Z};
    // q.w stores the optically active fraction. The extra tracers carry
    // enthalpy, steam, hot exhaust products and their residence times.
    std::vector<Q> q,predict,curl,tracer,tracerTemp,tracerNew;
    std::vector<float> divergence,pressure,scratch,open,source;
    float dx;
    Q ambient=vec();
    Grid(float h):q(cells),predict(cells),curl(cells),tracer(cells),
        tracerTemp(cells),tracerNew(cells),divergence(cells),pressure(cells),
        scratch(cells),open(cells,1.f),source(cells),dx(h){}
    template<typename F> void each(F fn){
        parallel(Z,[&](int z){
            ++z;
            for(int y=1;y<=Y;y++){
                int k=at(1,y,z);
                for(int x=1;x<=X;x++,k++)fn(k,x,y,z);
            }
        });
    }
    // Ghost faces implement periodic conditions for the eddy field. On the
    // pad use a free-slip floor and open, zero-normal-gradient outflow.
    template<typename T,typename F> void faces(std::vector<T>& v,F fn){
        for(int axis=0;axis<3;axis++){
            int a=(axis+1)%3,b=(axis+2)%3;
            int sa=stride[a],sb=stride[b],s=stride[axis],n=count[axis];
            for(int j=0;j<=count[b]+1;j++)for(int i=0;i<=count[a]+1;i++){
                int k=i*sa+j*sb,l=k+(n+1)*s;
                if constexpr(repeat){v[k]=v[l-s];v[l]=v[k+s];}
                else {
                    v[k]=fn(v[k+s],axis,-1);
                    v[l]=fn(v[l-s],axis,1);
                }
            }
        }
    }
    void bounds(std::vector<Q>& v,std::vector<Q>& b){
        faces(v,[&](Q a,int axis,int sign){
            if(axis==1&&sign<0){a[1]=-a[1];return a;}
            return a[axis]*sign<0?ambient:a;
        });
        faces(b,[](Q a,int axis,int sign){return a;});
    }
    struct Sample {
        int k;float u,v,w;
        inline Q read(const Q* data)const{
            auto line=[&](int a){return mix(data[k+a],data[k+a+1],u);};
            return mix(mix(line(0),line(row),v),mix(line(plane),line(plane+row),v),w);
        }
        inline Q limit(const Q* data,Q desired)const{
            Q hi=data[k],lo=hi;
            for(int a:{1,row,row+1,plane,plane+1,plane+row,plane+row+1}){
                hi=big(hi,data[k+a]);lo=small(lo,data[k+a]);
            }
            return small(big(desired,lo),hi);
        }
    };
    inline static Sample locate(float x,float y,float z){
        auto wrap=[](float a,int n){
            if constexpr(repeat){
                if(a<.5f)a+=n;
                if(a>n+.5f)a-=n;
            }
            return clamp(a,.0001f,n+.9999f);
        };
        x=wrap(x,X);y=wrap(y,Y);z=wrap(z,Z);
        return {at(int(x),int(y),int(z)),x-int(x),y-int(y),z-int(z)};
    }
    template<bool fixedStencil=false> void advect(float dt,float growth=0.f){
        static_assert(!fixedStencil||repeat);
        float step=dt/dx;
        // For a growing volume integrate relative to the motion of the
        // grid. The velocity and transported scalars stay in world units.
        // Keep the fixed periodic stencil independent of the dilation
        // calculation. Reassociation during inlining can otherwise change
        // which side of a quantization boundary a shear sample lands on.
        auto departure=[&](int k,int x,int y,int z){
            Q v=q[k]*step;
            if constexpr(!repeat){
                if(growth!=0.f)v-=vec(x-.5f-X*.5f,y-.5f,z-.5f-Z*.5f)*growth;
            }
            return v;
        };
        bounds(q,tracer);
        each([&](int k,int x,int y,int z){
            if(open[k]<=0.f){predict[k]=tracerTemp[k]=vec();return;}
            Q d=fixedStencil?q[k]*step:departure(k,x,y,z);
            Sample s=locate(x-d[0],y-d[1],z-d[2]);
            predict[k]=s.read(q.data());
            tracerTemp[k]=s.read(tracer.data());
        });
        bounds(predict,tracerTemp);
        // Unconditionally stable semi-Lagrangian transport with a reverse
        // pass. The MacCormack limiter prevents negative concentrations and
        // preserves the folded interface between clear air and exhaust.
        each([&](int k,int x,int y,int z){
            if(open[k]<=0.f){curl[k]=tracerNew[k]=vec();return;}
            Q d=fixedStencil?q[k]*step:departure(k,x,y,z);
            Q reverse=fixedStencil?d:d/(1.f+growth);
            Sample back=locate(x+reverse[0],y+reverse[1],z+reverse[2]);
            Sample from=locate(x-d[0],y-d[1],z-d[2]);
            curl[k]=from.limit(q.data(),predict[k]+.472f*(q[k]-back.read(predict.data())));
            tracerNew[k]=from.limit(tracer.data(),tracerTemp[k]+.482f*(tracer[k]-back.read(tracerTemp.data())));
        });
        if constexpr(!repeat){
            if(growth>0)conserve(step,growth);
        }
        q.swap(curl);tracer.swap(tracerNew);
    }
    // Semi-Lagrangian interpolation transports *concentrations*. On a
    // dilating mesh even a tiny interpolation bias at every step builds up
    // into a spurious source of heat and smoke after the engines have left.
    // Balance each extensive scalar in world volume before the next source
    // and dissipation pass. The prescribed divergence represents additional
    // gas introduced per unit volume per second. Account for that inflow
    // and any flux through the open faces of the moving domain.
    void conserve(float step,float growth){
        struct Balance{Q before,after;};
        Balance totals[Z];
        parallel(Z,[&](int slice){
            int z=slice+1;
            Q before=vec(),after=vec();
            for(int y=1;y<=Y;y++){
                Q oldLine=vec(),newLine=vec();
                int i=at(1,y,z);
                for(int x=1;x<=X;x++,i++){
                    Q a=tracer[i],b=tracerNew[i];
                    a[3]=q[i][3]; b[3]=curl[i][3];
                    // Fraction of a cell crossing its moving exterior face.
                    float out=0;
                    if(x==1||x==X)out+=max(0.f,q[i][0]*(x==1?-step:step)-X*.5f*growth);
                    if(z==1||z==Z)out+=max(0.f,q[i][2]*(z==1?-step:step)-Z*.5f*growth);
                    if(y==Y)out+=max(0.f,q[i][1]*step-Y*growth);
                    oldLine+=a*(max(0.f,1.f-out)+step*dx*source[i]);newLine+=b;
                }
                before+=oldLine;after+=newLine;
            }
            totals[slice]={before,after};
        });
        Q factor=vec(1,1,1,1);
        for(int j=0;j<4;j++){
            double a=0,b=0;
            for(auto v:totals){a+=v.before[j];b+=v.after[j];}
            double ratio=1.+growth;
            if(b>1.e-4)factor[j]=float(clamp(a/(b*ratio*ratio*ratio),.993,1.007));
        }
        // Preserve velocity and age (these are intensive quantities).
        float density=factor[3];factor[3]=1.f;
        each([&](int k,int,int,int){
            curl[k][3]*=density;
            tracerNew[k]*=factor;
        });
    }
    void confine(float dt,float intensity){
        bounds(q,tracer);
        each([&](int k,int,int,int){
            Q u=q[k+1]-q[k-1],v=q[k+row]-q[k-row],w=q[k+plane]-q[k-plane];
            Q spin=vec(v[2]-w[1],w[0]-u[2],u[1]-v[0])*.5f;
            spin[3]=norm(spin);curl[k]=spin;
        });
        faces(curl,[](Q q,int,int){return q;});
        each([&](int k,int,int,int){
            Q g=vec(curl[k+1][3]-curl[k-1][3],curl[k+row][3]-curl[k-row][3],
                     curl[k+plane][3]-curl[k-plane][3]);
            float l=norm(g);
            q[k]+=cross(g,curl[k])*(open[k]*intensity*dt/(l+.0001f));
        });
    }
    void project(int iterations){
        bounds(q,tracer);
        each([&](int k,int,int,int){
            float div=(q[k+1][0]-q[k-1][0]+q[k+row][1]-q[k-row][1]
                     +q[k+plane][2]-q[k-plane][2])*.5f;
            divergence[k]=(div-source[k]*dx)*open[k];
            pressure[k]*=.834f;
        });
        // Discrete Poisson projection with Neumann walls at the deck and
        // deflector. A small volumetric source term accommodates injected gas.
        for(int n=0;n<iterations;n++){
            faces(pressure,[](float p,int axis,int sign){return axis==1&&sign<0?p:0.f;});
            parallel(Z,[&](int z){
                float* __restrict a=pressure.data(),* __restrict b=scratch.data();
                const float* __restrict d=divergence.data();
                const float* __restrict face=open.data();
                for(int y=1;y<=Y;y++){
                    int line=at(1,y,z+1);
                    for(int k=line;k<line+X;++k){
                        float p=a[k];
                        float change=0;
                        for(int i:{1,-1,row,-row,plane,-plane}){
                            if constexpr(repeat)change+=a[k+i]-p;
                            else change+=(a[k+i]-p)*face[k+i];
                        }
                        b[k]=p+(change-d[k])*(.916f/6.f);
                    }
                }
            });
            pressure.swap(scratch);
        }
        faces(pressure,[](float p,int axis,int sign){return axis==1&&sign<0?p:0.f;});
        each([&](int k,int,int y,int){
            if(open[k]<=0.f){q[k]=vec();return;}
            Q a=q[k];
            for(int i=0;i<3;i++){
                int h=stride[i];
                float g=(pressure[k+h]-pressure[k])*open[k+h]+(pressure[k]-pressure[k-h])*open[k-h];
                a[i]-=.5f*g;
                if(!repeat&&(open[k-h]*open[k+h]<.5f||(y==1&&i==1)))a[i]=0.f;
            }
            q[k]=a;
        });
    }
};
} // namespace Flow
