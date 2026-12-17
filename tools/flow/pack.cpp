// Pack the time sequence as sparse x runs. Aerosol is kept at twice
// the linear resolution of the flow map. The renderer advects it to MET.
#include "sample.hpp"
#include <fstream>
using namespace Flow;
using byte=uint8_t;
#include "../../engine/smoke_format.hpp"
constexpr int nx=PadVolume::width,ny=PadVolume::height,nz=PadVolume::depth;
constexpr float dx=PadVolume::pitch;
struct Voxel {Q q;float temp,products;};
static Voxel interpolate(const Volume& f,float x,float y,float z){
    x=clamp(x,0.f,f.nx-1.001f);y=clamp(y,0.f,f.ny-1.001f);z=clamp(z,0.f,f.nz-1.001f);
    int k=f.id(int(x),int(y),int(z));
    float u=x-int(x),v=y-int(y),w=z-int(z);
    Q value=vec();
    float t=0,products=0;
    for(int j=0;j<8;j++){
        int i=k+(j&1)+((j>>1)&1)*f.nx+(j>>2)*f.nx*f.ny;
        float a=(j&1?u:1-u)*(j&2?v:1-v)*(j&4?w:1-w);
        value+=f.data[i]*a;
        t+=f.heat[i]*a;
        products+=f.products[i]*a;
    }
    return {value,t,products};
}
struct Block{Q velocity=vec();float n=0,heat=0,weight=0,products=0;};
static std::vector<byte> compress(const Volume &f){
    std::vector<byte> bytes;
    std::vector<Block> blocks(nx*ny*nz/8);
    std::vector<byte> density(nx*ny*nz);
    parallel(nz/2,[&](int pair){
        for(int z=pair*2;z<pair*2+2;z++)for(int y=0;y<ny;++y)for(int x=0;x<nx;x++){
            float ratio=dx*float(PadVolume::size(f.t))/f.spacing;
            float a=(x+.5f-nx*.5f)*ratio+f.nx*.5f-.5f,b=(y+.5f)*ratio-.5f,
                c=(z+.5f-nz*.5f)*ratio+f.nz*.5f-.5f;
            Voxel p;
            if constexpr(PadVolume::scale==2){
                if(f.nx==nx&&f.ny==ny&&f.nz==nz){
                    int i=f.id(x,y,z);
                    p={f.data[i],f.heat[i],f.products[i]};
                }else p=interpolate(f,a,b,c);
            }else p=interpolate(f,a,b,c);
            float d=p.q[3];
            if(d<.014f)continue;
            float taper=window(1.f,13.f,min(x,nx-1-x))*window(1.f,14.f,min(z,nz-1-z))*window(1.f,9.f,ny-1-y);
            d*=taper;
            if(d<.014f)continue;
            density[x+nx*(y+ny*z)]=byte(clamp(sqrtf(d*.5f)*63.f+.5f,1.f,63.f));
            auto &block=blocks[x/2+(nx/2)*(y/2+(ny/2)*(z/2))];
            float weight=sqrtf(d);
            block.n+=1;block.weight+=weight;
            block.velocity+=p.q*weight;
            block.heat+=p.temp*weight;
            block.products+=p.products*weight;
        }
    });
    // The width of the full density grid exceeds a byte. The more
    // numerous empty spans compress well with an explicit sentinel.
    auto coordinate=[&](int x){
        bytes.push_back(byte(x&255));
        if constexpr(nx>255)bytes.push_back(byte(x>>8));
    };
    for(int i=0;i<nz*ny;++i){
        int upper=-1,lower=nx;
        for(int x=0;x<nx;x++)if(density[i*nx+x]){lower=min(lower,x);upper=x;}
        coordinate(lower);
        if(upper<lower)continue;
        coordinate(upper);
        int last=0;
        for(int x=lower;x<=upper;++x){
            int d=density[i*nx+x];
            bytes.push_back(byte(d-last));
            last=d;
        }
    }
    // Extrapolate one cell of velocity into the clear air. Otherwise
    // interpolation towards a zero vector pins the advancing edge in
    // place until the next volume arrives, particularly at ignition.
    constexpr int row=nx/2,slice=row*(ny/2);
    parallel(nz/2,[&](int z){
        for(int y=0;y<ny/2;y++)for(int x=0;x<row;x++){
            int i=x+row*y+slice*z;
            Block& cell=blocks[i];
            if(cell.n>0)continue;
            Q u=vec();float weight=0;
            for(int off:{1,-1,row,-row,slice,-slice}){
                int j=i+off;
                if(j<0||j>=int(blocks.size())||blocks[j].n<=0)continue;
                u+=blocks[j].velocity;
                weight+=blocks[j].weight;
            }
            if(weight>0){cell.velocity=u;cell.weight=weight;}
        }
    });
    for(int j=0;j<(ny/2)*(nz/2);j++){
        int upper=-1,lower=nx/2;
        auto row=blocks.data()+j*nx/2;
        for(int x=0;x<nx/2;x++)if(row[x].weight>0){lower=min(lower,x);upper=x;}
        bytes.push_back(lower);
        if(upper<lower)continue;
        bytes.push_back(upper);
        for(int k=0;k<5;k++){
            int last=0;
            for(int x=lower;x<=upper;x++){
                auto& b=row[x];
                float n=max(b.weight,.000001f);
                float v=k==4?b.products/n:k==3?b.heat/n:b.velocity[k]/n;
                float normalized=k>=3?min(1.f,sqrtf(max(0.f,v*.66f))):.5f+copysignf(sqrtf(fabsf(v))*.03125f,v);
                int code=int(clamp(normalized*(k==4?31.f:63.f)+.5f,0.f,63.f));
                bytes.push_back(byte(code-last));last=code;
            }
        }
    }
    return bytes;
}
int main(int argc,char**argv){
    if(argc<3)return 1;
    std::ofstream output(argv[2],std::ios::binary);
    int stop=argc>3?clamp(atoi(argv[3]),1,357):357;
    for(int i=0;i<=stop;){
        Volume f(argv[1],i);
        auto b=compress(f);
        uint32_t size=b.size();
        if(size>PadVolume::capacity||fabsf(f.t-(i/14.f-6.5f))>.0001f){
            fprintf(stderr,"Unexpected cache format for frame %d (%u bytes)\n",i,size);
            return 2;
        }
        // Derive the metadata from the sample index. Float reciprocal
        // multiplication in the solver can shift an exact event by an ulp.
        const float stamp=float(double(i-91)/14.);
        output.write((const char*)&stamp,4);output.write((char*)&size,4);output.write((char*)b.data(),size);
        if(i%7==0)printf("MET %6.2f bytes %d\n",f.t,size);
        if(i==stop)break;
        if constexpr(PadVolume::scale==2)i=min(stop,i+(i<210?1:i<259?2:i<301?4:7));
        else i=min(stop,i+(i<147?1:i<217?2:i<273?4:7));
    }
    printf("%lld bytes\n",(long long)output.tellp());
}
