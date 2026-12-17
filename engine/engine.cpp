#include "renderer.hpp"
#include "clouds.hpp"
#include "wake.hpp"
#include "ocean.hpp"
#include "aerosol.hpp"
#include "atmospherics.hpp"
#include "deluge.hpp"
using namespace Renderer;
namespace {
#include "dither.inc"
constexpr int noiseN=128;
u8 noise[noiseN*noiseN*noiseN*4];
inline double n3(int x,int y,int z,int period,int seed){
    u32 xx=u32(x)&(period-1),yy=u32(y)&(period-1),zz=u32(z)&(period-1);
    return (hash32((xx+yy*137+zz*17119)^seed)>>8)*(1./16777216.);
}
inline double oct(int x,int y,int z,int cell,int seed){
    int per=noiseN/cell,X=x/cell,Y=y/cell,Z=z/cell;
    double dx=ease((x-X*cell)/double(cell)),dy=ease((y-Y*cell)/double(cell)),
        dz=ease((z-Z*cell)/double(cell));
    auto plane=[=](int z0){
        return lerp(lerp(n3(X,Y,z0,per,seed),n3(X+1,Y,z0,per,seed),dx),
                    lerp(n3(X,Y+1,z0,per,seed),n3(X+1,Y+1,z0,per,seed),dx),dy);
    };
    return lerp(plane(Z),plane(Z+1),dz);
}
void bakeNoise(){
    for(int z=0;z<noiseN;z++)for(int y=0;y<noiseN;y++)for(int x=0;x<noiseN;x++){
        int i=4*((z*noiseN+y)*noiseN+x);
        double a=oct(x,y,z,16,144221),b=oct(x,y,z,8,5791);
        double c=oct(x,y,z,4,8318),d=oct(x,y,z,2,571188);
        noise[i]=u8(255.*(.532*a+.263*b+.14*c+.065*d));
        noise[i+1]=u8(255.*(.617*b+.259*c+.124*d));
        noise[i+2]=u8(255.*(.696*c+.304*d));
        // Reserve one slice of the high-frequency channel for stratified
        // ray jitter without adding an extra fragment sampler.
        noise[i+3]=z?u8(255.*n3(x,y,z,noiseN,10242)):blueRank[y*noiseN+x];
    }
}
}

API(initialize) void initialize(){
    initBodies();
    Wake::init();
    Ocean::init();
    Aerosol::seed();
    Effects::prepareReleases();
    Effects::Crystals::initialize();
    Deluge::init();
    Mesh::nv=Mesh::ni=0;
    Mesh::buildVehicle();
    Mesh::buildGround();
}
API(waveSurface) u8* waveSurface(double t){return Ocean::sample(t,Ocean::oceanBands);}
API(lagoonSurface) u8* lagoonSurface(double t){return Ocean::sheltered(t);}
API(waveAtlas) Ocean::Pair* waveAtlas(int i){return Ocean::spectralAtlas(i);}
API(waveInfo) float* waveInfo(){return Ocean::spectralInfo();}
API(groundShade) u8* groundShade(){return Habitat::canopy;}
API(getVertices) Vertex* getVertices(){return Mesh::vertices;}
API(getIndices) u32* getIndices(){return Mesh::indices;}
API(vertexBytes) int vertexBytes(){return Mesh::nv*sizeof(Vertex);}
API(indexCount) int indexCount(){return Mesh::ni;}
API(getNoise) u8* getNoise(){bakeNoise();return noise;}
API(weatherVolume) u8* weatherVolume(){return Weather::bake();}
API(clearWeather) u8* clearWeather(){return Weather::emptySpace();}
API(compactWeather) void compactWeather(){Weather::compact();}
API(timeAtAltitude) double timeAtAltitude(double h){return ascentCrossing(clamp(h,50.,191000.));}
API(getInput) Control* getInput(){return &controls;}
API(getDraws) Draw* getDraws(){return commands;}
API(lightDraws) Draw* lightDraws(int wide){return shadows[wide].caster;}
API(updateLight) int updateLight(int wide){return shadows[wide].update(wide);}
API(getTelemetry) double* getTelemetry(){return telemetry;}
API(gasSections) F4* gasSections(){return Gas::tube[0];}
API(aerosolField) u8* aerosolField(){
    return frame[8].w==float(FIRST)?Aerosol::solve(scene.t,frame[10].w):nullptr;
}
API(parcelSeeds) Aerosol::Sample* parcelSeeds(){
    if(!Aerosol::seeded)Aerosol::seed();
    return Aerosol::particles;
}
API(parcelSlices) u8* parcelSlices(){
    return frame[8].w==float(FIRST)?Aerosol::evaluate<true>(scene.t,frame[10].w):nullptr;
}
API(getFrame) F4* getFrame(){return frame;}
API(lensSample) int lensSample(double x,double y,double iris,double height,double focus){
    prepare(x,y,iris,height,focus);
    return draws;
}
API(sample) int sample(int moving=0){
    prepare(0.,0.,0.,0.,0.,moving!=0);
    return draws;
}
API(illuminate) F4* illuminate(){
    if(Transport::solve(scene,cam.eye,frame+45))return Transport::irradiance;
    return nullptr;
}

#include "mirror.hpp"
API(mirrorRows) int mirrorRows(){return Mirror::build();}
API(mirrorNodes) F4* mirrorNodes(){return Mirror::store;}
API(mirrorTransforms) F4* mirrorTransforms(){return Mirror::update(scene,cam.eye);}
#include "condensate.hpp"
#include "ignition.hpp"
API(startLights) F4* startLights(){return Ignition::sources;}
API(startShape) int* startShape(){return Ignition::shape;}
API(unpackStart) u8* unpackStart(int length){return Ignition::unpack(length);}
API(resetCaches) void resetCaches(){
    Transport::lastTick=Effects::cached=-10000;
}
API(sliceBuffer) u8* sliceBuffer(){return Deflector::packed;}
API(ventShape) int* ventShape(){return VentVolume::shape;}
API(unpackVent) u8* unpackVent(int length){return VentVolume::unpack(length);}
API(sliceShape) int* sliceShape(){return Deflector::shape;}
API(sliceProducts) u8* sliceProducts(){return Deflector::products;}
API(sliceMotion) u8* sliceMotion(){return Deflector::flow;}
API(sliceSupport) u8* sliceSupport(){return Deflector::support;}
API(sliceBounds) F4* sliceBounds(){return Deflector::bounds;}
API(dryBounds) void dryBounds(double t){Deflector::dryBox(t);}
API(unpackSmoke) u8* unpackSmoke(int length,double time){return Deflector::unpack(length,time);}
API(smokeVolume) u8* smokeVolume(){return Effects::volume();}
API(prepareIce) int prepareIce(double substep){return Effects::ice(substep);}
API(iceCapacity) int iceCapacity(){return Effects::frostCapacity;}
API(getIce) Effects::Splat* getIce(){return Effects::shards;}
API(prepareWater) int prepareWater(){return Deluge::emit();}
API(getWater) Effects::Splat* getWater(){return Deluge::parcels;}
API(waterCapacity) int waterCapacity(){return Deluge::limit;}
API(stagingField) u8* stagingField(){return Effects::separationVolume();}
API(stageSeeds) Staging::Grain* stageSeeds(){
    if(!Staging::seeded)Staging::seed();
    return Staging::spray;
}
API(stageSheets) Staging::Sheet* stageSheets(){return Staging::sheets;}
API(stageCount) int stageCount(){
    if(!Effects::separationVisible||!Staging::active(scene.t))return -1;
    Staging::build<true>(scene,nullptr,nullptr);
    return Staging::count;
}
API(preparePuffs) int preparePuffs(){return Effects::particles();}
API(getWake) F4* getWake(){return Wake::curve[0];}
API(wakeCount) int wakeCount(){return Wake::count;}
API(getPuffs) Effects::Splat* getPuffs(){return Effects::sprites;}
#include "acoustics.hpp"
#include "pass_sound.hpp"
API(synthSteps) int synthSteps(){return Acoustics::steps;}
API(synthStep) float* synthStep(int step){return Acoustics::preparePart(step);}
API(synthesize) float* synthesize(){Acoustics::build();return Acoustics::samples;}
// Additional sound paths are evaluated only while listening. The direct
// distance, retarded time and bow shock stay in the normal flight sample.
// Each group of four is emission time, range, relative pressure and pan.
// The last 24 floats describe the short interval around a fixed flypast.
API(soundPaths) float* soundPaths(){
    static float paths[40];
    const auto &s=cam.audio;
    const double t=scene.t;
    for(float &p:paths)p=0.f;
    if(cam.alt>=82000.)return paths;
    if(s.boomLevel>0.)Acoustics::flypast(paths+16,cam.eye,cam.right,t,controls.passTime,s.boomAge);
    if(s.emission>icSep+2.||s.emission< -10.)return paths;
    auto send=[&](int k,double at,V offset,double power){
        const double range=mx(.1,offset.len());
        paths[k]=float(at);
        paths[k+1]=float(range);
        paths[k+2]=float(power);
        paths[k+3]=float(offset.dot(cam.right)/range);
    };
    // Two extended lobes emerge in opposite directions. The exhaust must
    // first be convected out of the trench. Trace the remaining distance
    // through the air independently, including at the distant press site.
    for(int j=0;j<2;j++){
        V mouth=pad+V{0.,-13.4,j?89.:-78.};
        V v=mouth-cam.eye;
        double r=v.len(),at=t-r/343.-(j?.151:.133);
        if(at>=-3.36&&at<18.){
            double h=mx(0.,path(at).p.len()-R-deck);
            double lobe=clamp(.86+(j?-1.:1.)*.47*v.z/mx(1.,r),.36,1.34);
            double power=pow(throttle(at).power(),.68)*smooth(163.,3.5,h);
            send(j*4,at,v,power*lobe/(1.+pow(r/1650.,.85)));
        }
    }
    if(s.rumble<=0.)return paths;
    // The principal free-jet source trails the nozzles. The distribution
    // from about 80 to 250 m is represented by one moving centroid. Near
    // the pad this follows the fraction of the column above the deflector.
    auto q=path(s.emission);
    const V axis=q.up*cos(q.tilt)+q.fwd*sin(q.tilt);
    const double rise=mx(0.,q.p.len()-R-deck);
    const double gap=mn(142.,rise*.764);
    V v=q.p-axis*gap-cam.eye;
    const double sound=343.-44.*smooth(0.,14000.,.5*(cam.alt+rise));
    const double cosTheta=axis.dot(v)/mx(1.,v.len());
    const double beam=.36+.93*exp(-sq((cosTheta-.39)/.43));
    double at=mn(t,s.emission+(s.distance-v.len())/sound)-gap/1550.;
    const double rel=clamp((s.distance+80.)/(v.len()+80.),.47,1.57);
    send(8,at,v,s.rumble*beam*rel*smooth(4.,134.,rise));
    // Image source in the local ground plane. Fade it as the footprint
    // becomes large and the curved surface can no longer be treated as flat.
    double coupling=smooth(1150.,150.,rise)*smooth(860.,133.,cam.alt);
    if(coupling>0.){
        V reflection=q.p-cam.eye-Y*(2.*(rise+deck));
        double d=reflection.len();
        const double delay=mx(0.,d-s.distance)/sound;
        double power=throttle(s.emission-delay).power();
        send(12,s.emission-delay,reflection,coupling*mn(s.rumble,power)*s.distance/mx(1.,d));
    }
    return paths;
}

// Signed normalized directions and two quantized photometric channels.
struct Star{short east,up,south;u8 v,bv;};
static_assert(sizeof(Star)==8);
constexpr Star stars[]={
#include "stars.inc"
};
API(getStars) const Star* getStars(){return stars;}
API(starCount) int starCount(){return sizeof(stars)/sizeof(Star);}
