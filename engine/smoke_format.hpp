#pragma once
// Shared layout for the offline solver and the WebAssembly decoder.
namespace PadVolume {
// The portable cache covers the same moving box at half linear
// resolution. A full cache retains the density grid used by the solve.
#ifdef FULL_PAD
constexpr int scale=2;
#else
constexpr int scale=1;
#endif
constexpr int width=160*scale,height=90*scale,depth=244*scale;
constexpr float pitch=3.6f/scale;
constexpr int capacity=2048*1024*scale;
constexpr int group=12*scale;
// Integrate a piecewise linear expansion rate to keep the mesh fixed to
// the flame trench at first. It grows rapidly until the front has cleared
// the hardstand and then follows the more slowly dispersing steam.
inline double ease(double t,double width){
    return t<=0.?0.:t>=width?t-width*.5:t*t/(width*2.);
}
inline double size(double t){
    return .487+.092*ease(t+3.45,1.)-.0595*ease(t-2.75,2.5);
}
inline double rate(double t){
    const double u=t+3.45,v=(t-2.75)/2.5;
    return (.092*(u<0?0.:u>1?1.:u)-.0595*(v<0?0.:v>1?1.:v))/size(t);
}
}
