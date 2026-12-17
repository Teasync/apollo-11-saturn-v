// Orthographic inspection of the simulated aerosol, in the direction of
// the press site and across the two trench outlets. Raw RGB for the test tool.
#include "sample.hpp"
using namespace Flow;
int main(int argc,char **argv){
    if(argc<3)return 1;
    for(int k=2;k<argc;k++){
        Volume a(argv[1],atoi(argv[k]));
        std::vector<float> sun(a.data.size());
        std::vector<float> sky(a.data.size());
        int w=a.nz+a.nx,h=a.ny;
        std::vector<Q> rgb(w*h,vec(.227f,.419f,.674f,0.f));
        for(int z=0;z<a.nz;++z)for(int y=h-1;y>=0;y--)for(int x=a.nx-1;x>=0;x--){
            int i=a.id(x,y,z);
            float light=1.f,up=1.f;
            float ext=a.data[i][3]*.138f*a.spacing;
            if(y+1<h){
                up=sky[i+a.nx];
                if(x+1<a.nx)light=.778f*sun[i+a.nx+1]+.222f*sun[i+1];
            }
            sun[i]=light*expf(-ext*1.063f);
            sky[i]=up*expf(-ext*.393f);
            Q color=vec(.078f,.086f,.101f)+vec(.61f,.55f,.51f)*light+vec(.12f,.179f,.262f)*up;
            color+=vec(2.61f,.792f,.156f)*a.heat[i]*a.heat[i];
            auto rainbow=[&](Q& r){r=mix(r,color,1.f-expf(-ext));};
            rainbow(rgb[(h-1-y)*w+z]);
            rainbow(rgb[(h-1-y)*w+a.nz+x]);
        }
        printf("P6\n%d %d\n255\n",w,h);
        for(auto v:rgb)for(int j=0;j<3;j++)putchar(int(sqrtf(clamp(v[j],0.f,1.f))*255.f));
    }
}
