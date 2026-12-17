// Exchange the renderer's packed PQ pixels with the encoder without an
// intermediate 8-bit image. Each file is independently verifiable. The
// row predictor is reversible, as is the decorrelation of the channels.
// clang++ -O3 -std=c++20 plates.cpp -lz -o plates
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>

using namespace std;
using U=uint8_t;
using S=uint16_t;
namespace fs=std::filesystem;
static_assert(endian::native==endian::little);
constexpr double peak=1000.;
constexpr double m1=2610./16384.,m2=2523./32.,c1=3424./4096.,c2=2413./128.,c3=2392./128.;
double pq(double l){
    double m=pow(l*.0001,m1);
    return pow((c1+c2*m)/(1.+c3*m),m2);
}
double light(double p){
    double n=pow(p,1./m2);
    return 10000.*pow(max(0.,n-c1)/(c2-c3*n),1./m1);
}
void require(bool ok,const string &why){if(!ok)throw runtime_error(why);}
struct Header{
    array<char,4> magic{'P','Q','A','1'};
    uint32_t w=0,h=0,size=0,checksum=0;
};
static_assert(sizeof(Header)==20);

struct Transfer {
    // The GPU uses the PQ interval corresponding to 0 to 1,000 cd/m².
    // R and G have 11 bits apiece, blue has 10. Expand these to the
    // standard PQ range (0 to 10,000) before filtering for YCbCr.
    S wide[2048],narrow[1024];
    double lum[2048],blue[1024];
    Transfer(){
        const auto peakCode=pq(peak);
        for(int i=0;i<2048;i++){
            double p=peakCode*i/2047.;
            wide[i]=S(lround(65535.*p));lum[i]=light(p);
        }
        for(int i=0;i<1024;i++){
            double p=peakCode*i/1023.;
            narrow[i]=S(lround(65535.*p));blue[i]=light(p);
        }
    }
} transfer;

struct Plate{
    Header head;
    size_t n;
    vector<U> packed,delta,zipped;
    vector<S> output;
    double maximum=0,fall=0,luma=0;
    uint32_t checksum=0;
    Plate(int w,int h){
        require(w>=1&&w<=8192&&h>=1&&h<=8192,"invalid dimensions");
        head.w=w;head.h=h;n=size_t(w)*h;
        packed.resize(4*n); delta.resize(6*n); zipped.resize(compressBound(delta.size()));
    }
    // Predict signed (G, B-G, R-G) at the next pixel from three neighbors.
    // Short residuals occupy a single byte, including across the gamut axis.
    template<bool encode> void transform(){
        vector<array<int,3>> prev(head.w);
        size_t offset=0;
        if(!encode)output.resize(n*3);
        maximum=fall=luma=0;
        for(unsigned y=0;y<head.h;y++){
            array<int,3> left{},corner{};
            for(unsigned x=0;x<head.w;x++){
                const size_t i=size_t(y)*head.w+x;
                // readPixels delivers the bottom scanline first.
                U* p=packed.data()+4*((head.h-1-y)*size_t(head.w)+x);
                array<int,3> v{};
                if constexpr(encode){
                    int r=(p[0]<<3)|(p[3]&7),g=(p[1]<<3)|((p[3]>>3)&7);
                    int b=(p[2]<<2)|(p[3]>>6);
                    v={g,2*b-g,r-g};
                }
                for(int k=0;k<3;k++){
                    int a=left[k],b=prev[x][k],near=clamp(a+b-corner[k],min(a,b),max(a,b));
                    if constexpr(encode){
                        int d=v[k]-near;
                        unsigned zig=2*abs(d)-(d<0);
                        if(zig<224)delta[offset++]=U(zig);
                        else{
                            zig-=224;
                            delta[offset++]=U(224+(zig>>8));
                            delta[offset++]=U(zig&255);
                        }
                    }else{
                        if(offset>=head.size)throw runtime_error("missing color residual");
                        int zig=delta[offset++];
                        if(zig>=224){
                            if(offset>=head.size)throw runtime_error("truncated color residual");
                            zig=224+((zig-224)<<8)+delta[offset++];
                        }
                        v[k]=near+((zig&1)?-1-(zig>>1):(zig>>1));
                    }
                }
                const int g=v[0],r=g+v[2],b=(g+v[1])>>1;
                if constexpr(!encode){
                    if(unsigned(g)>2047||unsigned(r)>2047||unsigned(b)>1023||((g+v[1])&1))
                        throw runtime_error("invalid packed RGB");
                    p[0]=U(r>>3);p[1]=U(g>>3);p[2]=U(b>>2);
                    p[3]=U((r&7)|((g&7)<<3)|((b&3)<<6));
                    output[i]=transfer.wide[g];
                    output[i+n]=transfer.narrow[b];
                    output[i+2*n]=transfer.wide[r];
                }
                const double red=transfer.lum[r],green=transfer.lum[g],blue=transfer.blue[b];
                double maxRGB=max(red,max(green,blue));
                maximum=max(maximum,maxRGB);
                fall+=maxRGB;
                luma+=red*.2627+green*.6780+blue*.0593;
                corner=prev[x];prev[x]=left=v;
            }
        }
        fall/=n;luma/=n;
        checksum=uint32_t(crc32(0,packed.data(),uInt(packed.size())));
        if constexpr(encode){head.checksum=checksum;head.size=uint32_t(offset);}
        else require(head.checksum==checksum&&head.size==offset,"decoded picture failed CRC/size check");
    }
    void summary()const{
        cout<<setprecision(12)<<"{\"peak\":"<<maximum<<",\"fall\":"<<fall
            <<",\"average\":"<<luma<<",\"crc\":"<<checksum<<"}\n";
    }
    void write(const fs::path &file){
        require(fread(packed.data(),1,packed.size(),stdin)==packed.size(),"short RGBA input");
        transform<true>();
        uLongf len=zipped.size();
        require(compress2(zipped.data(),&len,delta.data(),head.size,1)==Z_OK,"cannot compress");
        ofstream f(file,ios::binary|ios::trunc);
        f.write(reinterpret_cast<const char*>(&head),sizeof(head));
        f.write(reinterpret_cast<const char*>(zipped.data()),streamsize(len));
        f.close();require(bool(f),"cannot save plate");
        summary();
    }
    void read(const fs::path &file){
        ifstream f(file,ios::binary);
        require(bool(f),"missing "+file.string());
        Header h;
        f.read(reinterpret_cast<char*>(&h),sizeof(h));
        require(bool(f)&&h.magic==head.magic&&h.w==head.w&&h.h==head.h&&
            h.size>=3*n&&h.size<=6*n,"incompatible picture");
        head=h;
        f.read(reinterpret_cast<char*>(zipped.data()),streamsize(zipped.size()));
        uLong len=static_cast<uLong>(f.gcount()),actual=head.size;
        require(f.eof()&&len>0,"invalid stream length");
        const auto compressed=len;
        require(uncompress2(delta.data(),&actual,zipped.data(),&len)==Z_OK&&
            actual==head.size&&len==compressed,"invalid compressed picture");
        transform<false>();
    }
    void emit(bool raw)const{
        const void *data=raw?static_cast<const void*>(packed.data()):output.data();
        size_t bytes=raw?packed.size():output.size()*2;
        require(fwrite(data,1,bytes,stdout)==bytes,"write to encoder failed");
    }
};
int main(int argc,char **argv){
    try{
        require(argc==5||argc==7,"usage: plates pack|raw|rgb|check W H file OR plates stream|audit W H dir first end");
        string command=argv[1];
        Plate p(stoi(argv[2]),stoi(argv[3]));
        if(argc==5){
            if(command=="pack"){p.write(argv[4]);return 0;}
            p.read(argv[4]);
            if(command=="check")p.summary();
            else if(command=="raw"||command=="rgb")p.emit(command=="raw");
            else throw runtime_error("unknown plate command");
        }else{
            require(command=="stream"||command=="audit","unknown sequence command");
            const int first=stoi(argv[5]),end=stoi(argv[6]);
            require(first>=0&&end>first,"invalid frame interval");
            for(int i=first;i<end;i++){
                char name[48];snprintf(name,sizeof(name),"%05d.pqa",i);
                p.read(fs::path(argv[4])/name);
                if(command=="audit")p.summary();
                else p.emit(false);
            }
        }
        require(fflush(stdout)==0,"output flush failed");
        return 0;
    }catch(const exception &x){
        cerr<<"plates: "<<x.what()<<'\n';return 1;
    }
}
