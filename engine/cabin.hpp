#pragma once
// Included inside namespace Mesh. The edge profiles trace the five
// openings shown in the Block II handbook, figure 1-5. The common
// parameterization keeps the edges of the shell and the reveals joined.
namespace Cabin {
constexpr Material tape(0xe2e3df,TAPE),rim(0xc2c0b5,POLISHED),glass(0x121823,SILICA),
                   gasket(0x171716,GRAPHITE),enamel(0xd9d7c8,PAINT);
constexpr double hatch=-1.17,lower=98.664,upper=100.316;
constexpr int steps=16,N=4*steps;
struct Profile{
    double station,angle,half,round,depth,taper=0.,tilt=0.,slant=0.;
    V at(double az,int i)const{
        int side=(i/steps)%4,j=i%steps;
        double u,v;
        if(j<10){u=(1.-round)*(j*.2-1.);v=1.;}
        else{
            double a=(j-10)*PI/12.;
            u=1.-round*(1.-sin(a));v=1.-round*(1.-cos(a));
        }
        if(side&1){double a=u;u=v;v=-a;}
        if(side>=2){u=-u;v=-v;}
        double h=station+half*(v+slant*u);
        double phi=az+angle*(u*(1.-v*taper)+v*tilt);
        return polar(phi,cmRadius(h)+depth,h);
    }
    Profile shrink(double du,double dv,double offset)const{
        auto m=*this;m.angle-=du/cmRadius(m.station);m.half-=dv;m.depth=offset;
        return m;
    }
};
inline V outward(V p){return V{p.x,0.,p.z}.unit();}
inline V tangentNormal(V p){return (outward(p)+Y*.457534).unit();}
inline void surround(double az,Profile outer,Profile inner,Material m,bool curved=true){
    int step=detail==2?1:2;
    for(int i=0;i<=N;i+=step){
        V a=outer.at(az,i),b=inner.at(az,i);
        V edge=outer.at(az,i+step)-outer.at(az,i+N-step)+inner.at(az,i+step)-inner.at(az,i+N-step);
        V n=edge.cross(b-a).unit();
        if(n.len2()<.1)n=tangentNormal(a);
        int k=vert(a,curved?tangentNormal(a):n,m,double(i)/N,0.);
        vert(b,curved?tangentNormal(b):n,m,double(i)/N,1.);
        if(i)quad(k-2,k,k+1,k-1);
    }
}
inline Profile viewport(double a,Profile outer,Profile frame,bool forward,bool central){
    surround(a,outer,frame,tape);
    auto seal=frame.shrink(.009,.009,.014);
    auto black=seal.shrink(.008,.006,.008);
    auto fillet=black.shrink(.016,.017,-.018);
    auto retainer=fillet.shrink(.005,.005,-.025);
    auto reveal=retainer.shrink(.015,.012,-.081);
    auto opening=reveal.shrink(.006,.006,-.087);
    surround(a,frame,seal,rim,false);
    surround(a,seal,black,gasket,false);
    surround(a,black,fillet,central?iron:enamel,false);
    surround(a,fillet,retainer,Material(0x916443,ALUMINUM),false);
    surround(a,retainer,reveal,forward?satin:iron,false);
    surround(a,reveal,opening,pin,false);
    // Set the glass back from the white reveal. A plane, rather than
    // a patch of the cone, produces a coherent reflection of the limb.
    V center=polar(a,cmRadius(frame.station)-.096,frame.station);
    V n=tangentNormal(center);
    int k=vert(center,n,glass,.5,.5);
    int step=detail==2?1:2;
    for(int i=0;i<=N;i+=step){
        V q=opening.at(a,i);
        V p=q-n*(q-center).dot(n);
        int j=vert(p,n,glass);
        if(i)tri(k,j-1,j);
    }
    for(int i=0;i<N;i+=step){
        V q=opening.at(a,i),r=opening.at(a,i+step);
        V p=q-n*(q-center).dot(n),s=r-n*(r-center).dot(n);
        face(q,r,s,p,gasket);
        if(detail==2&&i%3==1){
            V v=frame.at(a,i),z=tangentNormal(v);
            tube(v-z*.003,v+z*.0031,.0047,i%2?steel:iron,6,true);
        }
    }
    return frame;
}
inline void instrument(double a,double h,double x,double w,double dz,double d,Material m){
    conePanel(a+x/cmRadius(h),h-dz*.5,h+dz*.5,w,w,d,m);
}
inline void access(double a,Profile cell){
    Profile frame{99.226,.419,.514,.155,.003};
    Profile shadow=frame.shrink(.014,.013,-.018);
    Profile bead=shadow.shrink(.009,.009,-.016);
    Profile panel=bead.shrink(.018,.014,.006);
    surround(a,cell,frame,tape);
    surround(a,frame,shadow,steel,false);
    surround(a,shadow,bead,gasket,false);
    surround(a,bead,panel,rim,false);
    viewport(a,panel,{99.298,.178,.161,.422,.006},false,true);
    if(!detail)return;
    auto fit=[&](double x,double y,double h=.016){return polar(a+x/cmRadius(y),cmRadius(y)+h,y);};
    V up=tangentNormal(fit(0.,99.134));
    V across=up.cross(Y).unit(),along=across.cross(up);
    for(int j=-1;j<=1;j+=2){
        for(int i=0;i<3;i++){
            double y=98.853+i*.371;
            V p=polar(a+.389*j,cmRadius(y)+.012,y);
            V n=tangentNormal(p);
            tube(p,p+n*.006,.026,rim,12,true);
            tube(p+n*.006,p+n*.011,.013,carbon,8,true);
        }
    }
    // The recessed mechanical handle, an access panel on the other
    // side of the window, and a thin ochre direction arrow below it.
    instrument(a,99.275,-.351,.143,.275,.015,pin);
    instrument(a,99.275,-.351,.135,.267,.019,tin);
    V p=fit(-.343,99.283,.029);
    V axis=tangentNormal(p);
    tube(p,p+axis*.019,.052,brass,18,true);
    tube(p+axis*.017,p+axis*.023,.035,pin,14,true);
    tube(p-axis*.011+along*.117,p+axis*.05+along*.092,.019,steel,8,true);
    tube(p+axis*.05+along*.092,p+axis*.05+along*.012,.015,zinc,10,true);
    instrument(a,99.286,.34,.128,.306,.017,silver);
    instrument(a,99.285,.34,.104,.248,.026,iron);
    for(int j=-1;j<=1;j+=2){
        V b=fit(.339,99.294+.094*j,.03);
        V n=tangentNormal(b);
        tube(b,b+n*.019,.033,zinc,14,true);
        torus(b+n*.019,.029,.0037,tin,14,5,n);
        tube(b+n*.019,b+n*.022,.018,iron,12,true);
        V cap=b+n*.023;
        tube(cap-along*.009,cap+along*.009,.002,silver,4);
        tube(cap-across*.009,cap+across*.009,.002,silver,4);
    }
    Material ochre(0xba7728,PAINT);
    instrument(a,99.029,-.019,.453,.018,.015,ochre);
    triangle(fit(.19,99.061),fit(.292,99.029),fit(.19,98.997),ochre);
    if(detail==2){
        for(int j=0;j<5;j++)instrument(a,99.058,.005+j*.029,.017,.008,.017,carbon);
        for(int i=0;i<N;i+=2){
            V q=panel.at(a,i),n=tangentNormal(q);
            tube(q,q+n*.006,.0069,anodized,6,true);
        }
        for(int j=-1;j<=1;j+=2){
            V u=fit(j*.153,99.646,.012);
            tube(u-across*.058,u+across*.058,.013,khaki,8,true);
            instrument(a,99.633,j*.154,.117,.051,.011,steel);
        }
    }
}

inline void shell(){
    // Keep every opening a genuine hole all the way through the foil.
    // Partition at the sides of the openings. Join the lips to the
    // boundary of each cell, with straight seams surrounding the hatch.
    const double phi[]={-PI,-1.822,-1.192,-.491,.491,1.192,1.822,PI};
    for(int i=0;i<7;i++){
        double left=hatch+phi[i],length=phi[i+1]-phi[i];
        double center=left+length*.5;
        int segments=i==0||i==6?(detail==2?26:14):(detail==2?10:5);
        frustum(97.96,lower,1.958,cmRadius(lower),tape,segments,left,length);
        frustum(upper,100.88,cmRadius(upper),.622,tape,segments,left,length);
        Profile cell{(lower+upper)*.5,length*.5,(upper-lower)*.5,0.,0.};
        if(i==3)access(center,cell);
        else if(i==2||i==4){
            double sign=i==2?-1.:1.;
            Profile lensRim{99.824,.183,.266,.174,.005,.009,sign*.138,-sign*.158};
            viewport(center,cell,lensRim,true,false);
        }else if(i==1||i==5){
            Profile lensRim{99.657,.166,.184,.219,.007,-.071};
            viewport(center,cell,lensRim,false,false);
        }else frustum(lower,upper,cmRadius(lower),cmRadius(upper),tape,segments,left,length);
    }
    frustum(100.88,101.12,.622,.538,tape);
}
} // namespace Cabin
