// Dilute one-way phase transport on the time-dependent Euler solution.
// Store a small manifold of parcel histories. Interpolating between
// histories in the shader allows heterogeneous incoming humidity without
// having to re-run nucleation for every ray or assume a fixed cone.
#include "grid.hpp"
#include "../../engine/flight.hpp"
using namespace Flow;
static float saturation(float kelvin){
    return 610.94f*expf(17.625f*(kelvin-273.15f)/(kelvin-30.11f));
}
constexpr int W=96,H=240,frames=113;
static uint8_t channel(float f){return uint8_t(clamp(f*255.f+.5f,0.f,255.f));}
int main(int argc,char**argv){
    if(argc<3)return 1;
    Flight::init();
    FILE *f=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");
    int nx,nr;
    if(!f||!out||fread(&nx,4,1,f)!=1||fread(&nr,4,1,f)!=1)return 1;
    float dr=48.f/nr,dx=128.f/nx;
    std::vector<float> radius(nx);
    std::vector<Q> flow(nx*nr),source(nx*nr),condensed(nx*nr),activated(nx*nr);
    if(fread(radius.data(),4,nx,f)!=size_t(nx))return 1;
    std::vector<uint8_t> result(W*(H+H/2)*4);
    for(int i=0;i<frames;i++){
        float t;
        if(fread(&t,4,1,f)!=1||fread(flow.data(),sizeof(Q),flow.size(),f)!=flow.size())return 1;
        auto air=Flight::sounding(Flight::path(t).p.len()-Flight::R);
        float T=air.temperature;
        float mach=Flight::airMach(t);
        float pv0=air.humidity*saturation(T);
        auto sample=[&](const std::vector<Q>& field,int x,float r){
            float j=clamp((r-radius[x])/dr-.5f,0.f,nr-1.0001f);
            int k=x+int(j)*nx;
            return mix(field[k],field[k+nx],j-int(j));
        };
        float peak=0,maxRadius=0,maxWet=0,lagMax=0;
        for(int x=0;x<nx;x++)for(int r=0;r<nr;r++){
            int k=x+r*nx;Q s=flow[k];
            float distance=radius[x]+dr*(r+.5f);
            float p=1.4f*s[3],temperature=T*p/s[0];
            float rho=air.p*s[0]/(287.05f*T);
            float speed=max(s[1],.137f);
            float lag=dx/(speed*air.sound());
            float from=distance-dx*s[2]/speed;
            Q old=x?sample(condensed,x-1,from):vec();
            Q active=x?sample(activated,x-1,from):vec();
            Q position=x?sample(source,x-1,from):vec();
            // Backtrace a passive scalar to the undisturbed inflow. Remove
            // uniform transport before storing, preserving centimetre
            // precision near the shoulder. The second channel is the extra
            // distance the incoming atmosphere swept during this delay.
            source[k]=position+vec(distance-from,dx*(mach/speed-1.f));
            Q a=vec(),mass=vec();
            for(int layer=0;layer<3;layer++){
                float scale=layer==1?.675f:(layer==2?1.325f:1.f);
                float pv=min(scale*pv0,.996f*saturation(T));
                float equilibriumMass=0.f;
                for(int step=0;step<4;step++){
                    float kt=temperature+equilibriumMass*2492.f/rho;
                    float equilibrium=max(.0f,p*pv-saturation(kt))/(461.5f*kt);
                    equilibriumMass+=.716f*(equilibrium-equilibriumMass);
                }
                // A parcel can cross the expansion in milliseconds. The
                // log-saturation barrier is an effective aerosol model.
                float ratio=p*pv/saturation(temperature);
                float barrier=logf(max(1.001f,ratio));
                float activation=4400.f*expf(-6.87f/(barrier*barrier));
                float evaporate=window(1.f,.47f,ratio);
                float changed=1.f-(1.f-active[layer])*expf(-lag*activation);
                a[layer]=changed*expf(-lag*evaporate/.0047f);
                float available=equilibriumMass*.5f*(active[layer]+a[layer]);
                float response=available>old[layer]?.0043f:.00486f;
                mass[layer]=available+(old[layer]-available)*expf(-lag/response);
            }
            if(!(mass[0]>=mass[1]-.0000001f&&mass[0]<=mass[2]+.0000001f&&mass[2]<.0011f))
                return fprintf(stderr,"inconsistent tracer history at t=%.3f station %d row %d (%.5g %.5g %.5g)\n",t,x,r,mass[1],mass[0],mass[2]),2;
            activated[k]=a;mass[3]=s[0];condensed[k]=mass;
            peak=max(peak,mass[0]);maxWet=max(maxWet,mass[2]);
            if(mass[0]>.000032f){
                maxRadius=max(maxRadius,distance);
                lagMax=max(lagMax,fabsf(source[k][1]));
            }
        }
        auto lookup=[&](const std::vector<Q>& field,float station,float a){
            float x=(128.f-station)/dx-.5f;
            int m=clamp(int(x),0,nx-2);
            return mix(sample(field,m,a),sample(field,m+1,a),clamp(x-m,0.f,1.f));
        };
        for(int y=0;y<H;y++)for(int r=0;r<W;r++){
            float a=(r+.5f)*.4f;
            Q v=lookup(condensed,(y+.5f)*.5f,a);
            float fade=window(38.4f,35.2f,a)*window(56.f,57.5f,t)*window(84.f,82.f,t);
            uint8_t* b=result.data()+4*(r+y*W);
            b[0]=channel(sqrtf(v[0]/.0011f)*fade);
            b[1]=channel(.5f+(v[3]-1.f)*.821f*fade);
            b[2]=channel(sqrtf(v[1]/.0011f)*fade);
            b[3]=channel(sqrtf(v[2]/.0011f)*fade);
        }
        // Downsample only the two slowly varying streamline coordinates.
        // Linearity of the fixed-point decode permits 3-D interpolation.
        for(int y=0;y<H/2;y++)for(int r=0;r<W;r++){
            Q v=lookup(source,y+.5f,(r+.5f)*.4f);
            // Outside a padded support of the optically active liquid there
            // is no use for passive-parcel geometry. Preserve refraction.
            if(t<56.5f||t>78.f||y<23||y>113||r>65)v=vec();
            uint8_t* b=result.data()+4*(r+(y+H)*W);
            for(int j=0;j<2;j++){
                int z=clamp(int(v[j]*(j==0?2048.f:1024.f)+32768.5f),0,65535);
                b[2*j]=z>>8;b[2*j+1]=z&255;
            }
        }
        if(i%4==0)printf("MET %.1f peak %.3f g/m^3 visible radius %.2f m wet %.3f lag %.2f m\n",t,peak*1000.f,maxRadius,maxWet*1000.f,lagMax);
        if(fwrite(result.data(),1,result.size(),out)!=result.size())return 1;
    }
    fclose(f);return fclose(out);
}
