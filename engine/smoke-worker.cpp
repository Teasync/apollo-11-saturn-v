// The phone's helper thread only needs the launch cloud and its lighting.
// Link the same decoder without allocating another flight deck or scene.
#include "deflector.hpp"
// Establish the same rotating solar reference and pad trajectory as the
// main engine before computing the incident beam and the exhaust source.
API(initialize) void initialize(){Flight::init();}
API(sliceBuffer) u8* sliceBuffer(){return Deflector::packed;}
API(sliceShape) int* sliceShape(){return Deflector::shape;}
API(sliceProducts) u8* sliceProducts(){return Deflector::products;}
API(sliceMotion) u8* sliceMotion(){return Deflector::flow;}
API(sliceSupport) u8* sliceSupport(){return Deflector::support;}
API(sliceBounds) F4* sliceBounds(){return Deflector::bounds;}
API(unpackSmoke) u8* unpackSmoke(int length,double time){return Deflector::unpack(length,time);}

