// Native geometry checks for all three mesh levels and the moving joints.
// The closed envelope is measured on the inside of the SLA, not its paint.
#include <vector>
#include "../engine/complex.hpp"
#include "../engine/camera.hpp"
#include <cstdio>
#include <cstdlib>
using namespace Mesh;
static int tests;
static void check(bool ok,const char* why,V at={}){
    tests++;
    if(!ok){
        std::fprintf(stderr,"%s at (%.5f, %.5f, %.5f)\n",why,at.x,at.y,at.z);
        std::exit(1);
    }
}
static double inside(V p){
    return p.y<85.57?2.753:p.y<87.76?lerp(3.219,2.897,(p.y-85.57)/2.19):
        lerp(2.929,1.896,(p.y-87.76)/6.28);
}
template<class F> static void points(int part,int k,F fn){
    Batch b=parts[part][k];
    std::vector<bool> seen(nv);
    for(int j=b.start;j<b.start+b.size;j++){
        int index=indices[j];
        if(seen[index])continue;
        auto p=vertices[index];
        fn(V{p.x,p.y,p.z});
        seen[index]=true;
    }
}
static void nozzleView(int level){
    // A rear camera must see the chamber through the lining. Occluding
    // support geometry can hide the emission even when a burn is active.
    for(int id:{FIRST,SECOND,THIRD}){
        Batch b=parts[id][level];
        double h=id==FIRST?0.:id==SECOND?j2base:ivbase;
        double spacing=id==FIRST?f1Spacing:j2Spacing;
        for(int k=id==THIRD?4:0;k<5;k++)for(int n=0;n<9;n++){
            V p=polar(k*PI/2+(id==SECOND?.78:0.),k==4?0.:spacing,h)
                +polar(n*2.39996+.087,.004+.114*n/8.);
            double closest=1.e6;
            int surface=-1;
            for(int j=b.start;j<b.start+b.size;j+=3){
                const Vertex &a=vertices[indices[j]],&c=vertices[indices[j+1]],&d=vertices[indices[j+2]];
                double u=c.x-a.x,v=c.z-a.z,w=d.x-a.x,z=d.z-a.z;
                double det=u*z-v*w;
                if(mag(det)<1.e-12)continue;
                double beta=((p.x-a.x)*z-(p.z-a.z)*w)/det;
                if(beta<0.||beta>1.)continue;
                double gamma=((p.z-a.z)*u-(p.x-a.x)*v)/det;
                if(gamma<0.||gamma+beta>1.)continue;
                double y=a.y+beta*(c.y-a.y)+gamma*(d.y-a.y);
                if(y<h-.2||y>=closest)continue;
                surface=int(a.s);closest=y;
            }
            if(surface!=THROAT)std::fprintf(stderr,"part %d, mesh %d, surface %d, height %.5f\n",id,level,surface,closest);
            check(surface==THROAT,"occluded chamber",p);
        }
    }
}
static void pullOff(){
    // Project the high resolution mesh against the top of the stack.
    // Include half steps in the initial interval when the split is tight.
    using namespace Flight::Cover;
    Scene scene;
    scene.sample(releaseTime);
    V tip=scene.body[TOWER]*V{0,shellY,0};
    check((pad+Y*shellY-tip).len()<.001,"cover and flight axes differ",tip);
    std::vector<V> shell;
    points(NOSE_SHELL,2,[&](V v){shell.push_back(v);});
    for(int i=0;i<=steps*2;i++){
        double t=releaseTime+i*(.5/hz);
        for(int k=0;k<2;k++){
            Pose s=position(k,t);
            V top=s*eye;
            check((top-sheave(k)).len()<payout(k,t)+.00043,"lanyard length",top);
            check(mag(s.r.x.cross(s.r.y).dot(s.r.z)-1.)<1.e-8,"invalid cover rotation",s.p);
            check(s.p.z<16.721&&s.p.y<117.12,"cover enters tower",s.p);
            if(i<270){
                for(V v:shell){
                    V p=s*v;
                    if(p.y>110.679)continue;
                    double nose=root(mx(0.,1.-sq((p.y-110.587)/.092)))*.095;
                    double radius=p.y>=110.587?nose:mx(.11,lerp(.491,.098,(p.y-109.5)/.97));
                    check(sq(p.x)+sq(p.z)>radius*radius,"cover meets nose",p);
                }
            }else check(sq(s.p.x)+sq(s.p.z)>1.1,"cover returns to stack",s.p);
        }
    }
}
static void envelope(int level){
    points(EAGLE,level,[](V p){
        double r=root(p.x*p.x+p.z*p.z);
        check(inside(p)-r>.009,"stowed Eagle penetrates closed adapter",p);
        double dome=84.116+.788*root(mx(0.,1.-sq(r/2.631)));
        check(p.y>dome+.008,"stowed gear penetrates tank dome",p);
        check(p.y<91.484,"Eagle penetrates stowed SPS bell",p);
    });
    Scene s;
    for(double elapsed=0.;elapsed<10.;elapsed+=.323){
        s.sample(extract+elapsed);
        Pose a=s.body[EAGLE],b=s.body[THIRD];
        points(EAGLE,level,[&](V local){
            if(local.y>88.)return;
            V p=b.r.inverse((a*local)-b.p);
            if(p.y>87.783)return;
            check(sq(p.x)+sq(p.z)<sq(inside(p)),"gear clips adapter during extraction",p);
        });
    }
}
static void movingAssembly(int level){
    Scene s;
    for(double t=separate;t<separate+15.6;t+=.179){
        s.sample(t);
        Pose cm=s.body[COLUMBIA],arm=boomPose(cm,t),dishes=arrayPose(arm,t);
        auto point=[&](V pos){
            V p=cm.r.inverse(pos-cm.p);
            double r=root(p.x*p.x+p.z*p.z);
            if(t==separate)check(inside(p)-r>.009,"folded antenna outside the SLA",p);
            if(p.y>=91.491&&p.y<93.821){
                double h=(p.y-91.491)/2.31;
                check(r>1.278-.83*h,"antenna touches bell",p);
            }
            if(t<separate+6.5){
                for(int k=PETAL0;k<=PETAL3;k++){
                    Pose petal=s.body[k];
                    V q=petal.r.inverse(pos-petal.p);
                    if(q.y<87.76||q.y>94.04)continue;
                    double radius=root(q.x*q.x+q.z*q.z);
                    if(q.dot(panelRad(k))<radius*.707)continue;
                    check(radius<inside(q),"antenna clips a panel",q);
                }
            }
        };
        points(HGA_ARM,level,[&](V p){point(arm*p);});
        points(HGA_ARRAY,level,[&](V p){point(dishes*p);});
    }
    for(double t=Flight::dock-4.5;t<Flight::dock+11.;t+=.03125){
        s.sample(t);
        Pose probe=probePose(s.body[COLUMBIA],t),lm=s.body[EAGLE];
        auto inCabin=[&](V p){return lm.r.inverse((probe*p)-lm.p);};
        V tip=inCabin(Y*probeReach);
        if(t>=Flight::dock){
            check(tip.y<socketY-.012&&tip.y>socketY-.028,"probe tip missed latch",tip);
            check(root(tip.x*tip.x+tip.z*tip.z)<.001,"probe axis slipped",tip);
        }
        points(PROBE,level,[&](V v){
            V p=inCabin(v);
            if(p.y>=funnelLip)return;
            double r=lerp(socketRadius,.46,ramp(socketY,funnelLip,p.y));
            check(sq(p.x)+sq(p.z)<sq(r-.002),"probe intersects capture cone",p);
        });
    }
}
static void clearPad(int level){
    // The carrier has to leave the rocket before its visor closes.
    // Check the swept envelope of every vertex against the S-IC shell.
    struct Attachment {int id;Pose (*pose)(int,double);};
    Attachment hardware[]={{TAIL_CARRIER,mastEnd},{TAIL_VISOR,visorPose},
                           {HOLD_ARM,linkPose},{HOLD_COVER,capPose}};
    for(auto part:hardware){
        points(part.id,level,[&](V p){
            for(int k=0;k<=94;k++){
                double t=.27+k/80.;
                V q=padBasis*(part.pose(1,t)*p);
                auto body=stack(t);
                V local=body.r.inverse((pad-body.p)+q);
                if(local.y>=3.489&&local.y<10.6){
                    double r2=sq(local.x)+sq(local.z);
                    check(r2>=sq(hull-.003),"ground equipment in thrust skirt",local);
                }
            }
        });
    }
    for(int i=0;i<9;i++){
        if(feeds(i)){
            double nearest=100.;
            points(PLATE0+i,level,[&](V p){
                for(int j=0;j<26;j++){
                    double t=armRelease[i]-.142+j*.019;
                    V q=padBasis*(armPose(i,t)*(p+carrierSlip(i,t)));
                    double clearance=root(sq(q.x)+sq(q.z))-skinRadius[i];
                    if(!j)nearest=mn(nearest,clearance);
                    check(clearance>-.018,"umbilical inside hull",q);
                    if(j==25)check(clearance>.33,"umbilical failed to withdraw",q);
                }
            });
            check(nearest<.076,"missing carrier connection");
        }
        check(swing(i,armRelease[i]-.001)==0.,"early arm swing");
        check(mag(mag(swing(i,armRelease[i]+6.))-PI*.5)<1.e-7,"arm did not park");
        double previous=0.;
        for(int j=0;j<95;j++){
            double theta=mag(swing(i,armRelease[i]+.081*j));
            check(theta>=previous,"arm swing reversed");previous=theta;
        }
    }
}
// Test emitted triangles, including their rounding to float coordinates.
// Two strips may share an edge, but their interiors must never share depth.
static void pavementCoverage(){
    struct Triangle{
        V p[3];
        bool separates(const Triangle& other)const{
            for(int i=0;i<3;i++){
                V n=(p[(i+1)%3]-p[i]).cross(Y).unit();
                if((p[(i+2)%3]-p[i]).dot(n)<0.)n=-n;
                bool outside=true;
                for(V q:other.p)if((q-p[i]).dot(n)>.00006)outside=false;
                if(outside)return true;
            }
            return false;
        }
    };
    std::vector<Triangle> faces;
    const Batch b=parts[PAD_GROUND][0];
    int overlap=0;
    double area=0.;
    for(int j=b.start;j<b.start+b.solid;j+=3){
        Triangle t;
        bool surface=true;
        for(int k=0;k<3;k++){
            auto v=vertices[indices[j+k]];
            t.p[k]={v.x,v.y,v.z};
            if(v.ny<.99999||mag(v.y-ground-.1935)>.00001)surface=false;
        }
        if(!surface)continue;
        double size=mag((t.p[1]-t.p[0]).cross(t.p[2]-t.p[0]).y)*.5;
        if(size<.000001)continue;
        area+=size;
        for(const auto &other:faces)if(!t.separates(other)&&!other.separates(t))overlap++;
        faces.push_back(t);
    }
    std::printf("Roads %zu triangles, %.1f square metres, %d overlapping pairs.\n",
                faces.size(),area,overlap);
    check(area>75000.&&area<76000.,"unexpected road coverage");
    check(overlap==0,"coplanar road junctions");
}
static void landscapeCover(){
    // Shadows and worn road edges share a channel. A change in batch
    // ordering must not clear one of the layers when it builds the other.
    using namespace Habitat;
    int shaded=0,worn=0,neutral=0;
    for(u8 t:canopy){
        shaded+=t>clean+12;
        worn+=t<clean-8;
        neutral+=t==clean;
    }
    check(neutral>res*res/2,"landscape missing open ground");
    check(shaded>12000,"landscape missing canopy shadows");
    check(worn>12000,"landscape missing road shoulders");
    const Batch full=parts[VEG][1],distant=parts[VEG][0];
    check(full.size>full.solid&&distant.size>distant.solid,"foliage missing");
    check(full.size>distant.size,"distant vegetation not simplified");
    int leaves=0;
    for(int j=full.start+full.solid;j<full.start+full.size;j++){
        const auto v=vertices[indices[j]];
        V p{v.x,v.y,v.z};
        check(v.s==float(SCRUB)&&v.u>0&&v.u<1&&v.v>0&&v.v<1,
              "leaf outside atlas",p);
        check(perimeter(p)>0.,"foliage inside cleared pad",p);
        leaves++;
    }
    for(const auto &a:access)for(int k=0;k<=100;k++){
        const double t=k*.01;
        V p{lerp(a.x,a.u,t),0.,lerp(a.z,a.v,t)};
        check(rightOfWay(p,0.),"open access road admits vegetation",p);
    }
    std::printf("Habitat %d leaf indices, %d shaded and %d worn texels.\n",
                leaves,shaded,worn);
}
int main(){
    initBodies();
    buildVehicle();
    buildGround();
    pullOff();
    int covered=0;
    for(auto &levels:parts)for(Batch b:levels){
        check(0<=b.solid&&b.solid<=b.size&&b.start+b.size<=ni,"bad cutout range");
        covered+=b.size;
        for(int j=0;j<b.size;j++){
            auto s=vertices[indices[b.start+j]].s;
            check((j>=b.solid)==(s==float(SCRUB)||s==float(DECAL)),"material in wrong batch");
        }
    }
    check(covered==ni,"unclaimed indices");
    for(int i=0;i<ni;i++)check(indices[i]<u32(nv),"invalid mesh index");
    pavementCoverage();
    landscapeCover();
    for(int i=0;i<nv;i++){
        auto v=vertices[i];
        check(std::isfinite(v.x+v.y+v.z+v.u+v.v+v.s),"invalid vertex",{v.x,v.y,v.z});
        check(std::isfinite(v.nx+v.ny+v.nz),"invalid normal",{v.x,v.y,v.z});
    }
    Scene s;
    s.sample(-20.);
    check(Sightlines::count>=39,"missing roof data");
    Control c{};
    c.mode=ORBIT;c.aspect=16./9.;c.height=2160;c.width=3840;
    c.zoom=1.623;c.panY=-.011;c.elevation=-.099;c.lensRatio=1.47;
    Camera rig{};
    V first;
    for(int j=0;j<=1080;j++){
        c.azimuth=-.223+TAU*(j%1080)/1080.;
        rig.optics(c,s);
        V p=rig.eye-pad;
        if(j==0)first=p;
        if(j==1080)check((first-p).len()<.00001,"camera loop drift",p);
        for(int i=0;i<Sightlines::count;i++){
            auto roof=Sightlines::roofs[i];
            V diff=p-roof.center;diff.y=0.;
            if(diff.len()<roof.radius)
                check(p.y>roof.top,"orbit entered building",p);
        }
    }
    s.sample(-33.);
    V firstFin=(s.hardware(FIRST)*X)-pad;
    check((firstFin-V{root(.5),0.,-root(.5)}).len()<1.e-5,"Fin A bearing");
    check((padBasis*armMount(4)).z<-16.,"launcher north of stack");
    for(int j=0;j<3;j++){nozzleView(j);envelope(j);movingAssembly(j);clearPad(j);}
    std::printf("%d checks passed on %d scene vertices and %d triangles.\n",tests,nv,ni/3);
}
