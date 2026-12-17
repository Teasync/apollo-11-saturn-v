#pragma once
#include "grid.hpp"
#include <string>
namespace Flow {
struct Volume {
    int nx,ny,nz;
    float spacing,t;
    std::vector<Q> data;
    std::vector<float> heat,products;
    int id(int x,int y,int z)const{return (z*ny+y)*nx+x;}
    Volume(const std::string& folder,int frame){
        char file[64];snprintf(file,sizeof(file),"/%04d.vol",frame);
        FILE *f=fopen((folder+file).c_str(),"rb");
        if(!f){perror(file);exit(1);}
        int dim[3];
        fread(dim,4,3,f);fread(&spacing,4,1,f);fread(&t,4,1,f);
        nx=dim[0];ny=dim[1];nz=dim[2];
        heat.resize(nx*ny*nz);products.resize(nx*ny*nz);
        data.resize(nx*ny*nz);
        auto decode=[](float v){return copysignf(sq((v/255.f-.5f)/.03125f),v-127.5f);};
        std::vector<uint8_t> row(nx*6);
        for(int z=0;z<nz;z++)for(int y=0;y<ny;y++){
            uint16_t start,n;
            fread(&start,2,1,f);fread(&n,2,1,f);
            if(n>0&&fread(row.data(),6,n,f)!=n)abort();
            for(int k=0;k<n;k++){
                auto q=row.data()+6*k;
                int i=id(start+k,y,z);
                if(q[0]==0)continue;
                data[i]=vec(decode(q[3]),decode(q[4]),decode(q[5]),sq(q[0]/255.f)/.364f);
                heat[i]=sq(q[1]/255.f)/.685f;
                products[i]=sq(q[2]/255.f)/.74f;
            }
        }
        fclose(f);
    }
};
}
