#pragma once
#include "vent_format.hpp"
#include "deflector.hpp"
namespace VentVolume {
constexpr int cells=width*height*depth;
static u8 droplets[cells];
static int shape[]={width,height,depth,fps};
// Both archives can borrow the same input buffer. The GPU only sees the
// fully decoded, current pair. A zero-byte slice denotes clear air.
static_assert(capacity<=Deflector::capacity);
inline u8* unpack(int size){
    if(size<0||size>capacity)__builtin_trap();
    const auto *p=Deflector::packed,*end=p+size;
    __builtin_memset(droplets,0,sizeof(droplets));
    while(p<end){
        if(end-p<4)__builtin_trap();
        int row=p[0]+p[1]*256;
        int lo=p[2],hi=p[3];p+=4;
        if(row>=height*depth||hi>=width||lo>hi||end-p<1+hi-lo)__builtin_trap();
        u8 value=0;
        u8* line=droplets+row*width;
        for(int x=lo;x<=hi;x++){
            value+=*p++;
            line[x]=u8(value*value*(255.f/3969.f)+.5f);
        }
    }
    return droplets;
}
} // namespace VentVolume
