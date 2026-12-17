#pragma once
#include "flight.hpp"

// A periodic mesoscale volume in kilometres. Each cluster has a shared
// condensation height and a few buoyant cells. The interior stores condensed
// water and the incident beam after Beer extinction towards the July sun.
// Fine erosion, wind and angular scattering are evaluated at draw time.
namespace Weather {
constexpr int extent=384, layers=48, stride=extent*extent;
constexpr double scale=extent/24.,high=layers/2.4;
static u8 cells[stride*layers*2];
inline int address(int x,int y,int z){
    return ((y*extent+(z+extent)%extent)*extent+(x+extent)%extent)*2;
}
inline void lobe(V center,V radii,double base,double damp){
    V rate{scale,high,scale};
    V p=(center+V{12.,-1.04,12.})*rate;
    V r=radii*rate;
    V inv{1/r.x,1/r.y,1/r.z};
    double low=(base-1.04)*high;
    for(int i=int(mx(low-1.,p.y-1.3*r.y));i<mn(layers-1.,p.y+1.3*r.y);i++){
        if(i<1)continue;
        double bottom=smooth(low-.4,low+1.87,i+.5)*damp;
        double d=1.66-sq((i+.5-p.y)*inv.y);
        for(int k=int(p.z-1.3*r.z);k<p.z+1.3*r.z;k++){
            double yz=d-sq((k+.5-p.z)*inv.z);
            if(yz<=0)continue;
            for(int j=int(p.x-1.3*r.x);j<p.x+1.3*r.x;j++){
                double s=yz-sq((j+.5-p.x)*inv.x);
                if(s<=0.)continue;
                auto &q=cells[address(j,i,k)];
                double water=255.*bottom*clamp(s*.823);
                q=u8(mx(q,water));
            }
        }
    }
}
inline void cumulus(V p,double scaleK,Rng &rng){
    const double length=scaleK*rng.get(.53,1.5);
    int count=int(6.+length*6.);
    double tower=rng.get(.46,1.19);
    for(int i=0;i<count;i++){
        double a=rng.get(0.,TAU);
        double radius=rng.get(.18,.81)*scaleK;
        double taper=rng.get(.26,1.);
        double h=scaleK*tower*taper;
        V offset=polar(a,rng.get(.0,length)) * V{1.,0.,.57};
        V body=p+offset+Y*(h*.343);
        double wet=rng.get(.74,1.);
        lobe(body,{radius,h*.643,radius*rng.get(.57,1.26)},p.y,wet);
        for(int j=0;j<9;j++){
            double r=radius*rng.get(.217,.61);
            V tip=body+polar(rng.get(0.,TAU),radius*rng.get(.25,.966),h*rng.get(.0,.611));
            tip.x-=.092*h;
            lobe(tip,{r,r*rng.get(.63,1.166),r*rng.get(.77,1.32)},p.y,wet);
        }
    }
}
constexpr int nx=extent/4,ny=layers/4,plane=nx*nx,bricks=plane*ny;
static u8 clearance[bricks];
static int queue[bricks];
// Multi-source flood in the periodic horizontal directions. The integer
// Chebyshev distance is a conservative lower bound for clear-air travel.
inline u8* emptySpace(){
    int front=0,back=0;
    for(int j=0;j<bricks;j++)clearance[j]=255;
    for(int y=0;y<layers;y++)for(int z=0;z<extent;z++)for(int x=0;x<extent;x++){
        if(!cells[2*(y*stride+z*extent+x)])continue;
        int k=x/4+nx*(z/4)+plane*(y/4);
        if(clearance[k]){clearance[k]=0;queue[back++]=k;}
    }
    while(front<back){
        int k=queue[front++],y=k/plane,z=k/nx%nx,x=k%nx;
        for(int a=y-1;a<=y+1;a++){
            if(a<0||a>=ny)continue;
            for(int b=z-1;b<=z+1;b++){
                int row=a*plane+((b+nx)%nx)*nx;
                for(int c=x-1;c<=x+1;c++){
                    int i=row+(c+nx)%nx;
                    if(clearance[i]!=255)continue;
                    clearance[i]=clearance[k]+1;
                    queue[back++]=i;
                }
            }
        }
    }
    return clearance;
}
// WebGL 2 implementations may cap a 3D texture dimension at 256.
// Reduce only the two horizontal dimensions, in place, after computing
// the clearance bounds over the fine grid.
inline void compact(){
    int out=0;
    for(int y=0;y<layers;y++)for(int z=0;z<extent;z+=2)for(int x=0;x<extent;x+=2){
        int k=(y*stride+z*extent+x)*2;
        for(int c=0;c<2;c++,k++){
            int q=cells[k]+cells[k+2]+cells[k+2*extent]+cells[k+2*extent+2];
            cells[out++]=u8((q+2)/4);
        }
    }
}
inline u8* bake(){
    Rng rng{65243};
    for(int i=0;i<stride*layers*2;i+=2)cells[i]=0;
    // Leave a clearing above the launch complex. A few taller cells mark
    // the line of coastal convergence on the western side of the lagoon.
    for(int j=0;j<98;j++){
        double x=rng.get(-12.,12.),z=rng.get(-12.,12.);
        double base=rng.get(1.167,1.441);
        double radius=rng.get(.147,.512);
        if(x*x+z*z<55.)continue;
        cumulus({x,base,z},radius,rng);
    }
    cumulus({-9.44,1.285,.05},.96,rng);
    cumulus({-5.67,1.241,10.53},.86,rng);
    cumulus({-8.92,1.273,1.66},.736,rng);
    cumulus({-8.38,1.284,9.41},.764,rng);
    cumulus({8.583,1.313,1.56},1.01,rng);
    cumulus({6.71,1.17,-6.743},.78,rng);
    // Integrate downwards. Fractional lookups accumulate the optical
    // transmittance from four sunward neighbours on the previous slice.
    const auto sol=Flight::sol;
    double sx=sol.x/sol.y*scale/high,sz=sol.z/sol.y*scale/high;
    int ix=int(flr(sx)),iz=int(flr(sz));
    double dx=fraction(sx),dz=fraction(sz);
    double extinction=8.52/high/sol.y;
    for(int y=layers-1;y>=0;y--)for(int z=0;z<extent;z++)for(int x=0;x<extent;x++){
        int k=address(x,y,z);
        if(y==layers-1){cells[k+1]=255;continue;}
        auto at=[=](int u,int v){return cells[address(x+ix+u,y+1,z+iz+v)+1];};
        double beam=lerp(lerp(at(0,0),at(1,0),dx),lerp(at(0,1),at(1,1),dx),dz);
        double rho=smooth(.182,.929,double(cells[k])/255.);
        cells[k+1]=u8(clamp(beam/(1.+rho*extinction)+.5,0.,255.));
    }
    return cells;
}
} // namespace Weather
