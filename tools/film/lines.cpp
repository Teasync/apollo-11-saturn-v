// Extract release and take-up times from the same cable constraints as
// the simulation. The sound of the fittings is an artistic approximation.
#include "../../engine/cover.hpp"
#include <cstdio>
using namespace Flight;
int main(){
    using namespace Cover;
    Cover::init();
    for(int i=1;i<=2*hz;i++){
        double t=releaseTime+i/double(hz);
        for(int k=0;k<2;k++){
            const auto at=[](int k,double t){return position(k,t)*Cover::eye;};
            V v0=(at(k,t)-at(k,t-1./hz))*hz;
            V v1=(at(k,t+1./hz)-at(k,t))*hz;
            V delta=sheave(k)-at(k,t);
            double slack=payout(k,t)-delta.len();
            double speed=(payout(k,t-1./hz)-payout(k,t))*hz;
            std::printf("%.8f,%d,%.8f,%.8f,%.8f\n",t,k,slack,speed,(v1-v0).dot(delta.unit()));
        }
    }
}
