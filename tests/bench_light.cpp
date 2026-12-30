#include "mock.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>
using namespace vp;
int main() {
    std::ifstream f("dist/VicePresence.ini"); auto base=parse_ini(f);
    std::cout<<"profile,native_cost_us,ticks,mean_us,p95_us,p99_us,max_us,natives,max_natives_per_tick\n";
    for(int profile=0;profile<2;++profile)for(int cost:{0,50,300}){
        auto cfg=base;
        if(profile)for(auto key:{"extras.bspeed","extras.bvehicletype","extras.bdrivetime","extras.bgameclock","extras.bweather","extras.bweapon","extras.benvironmentallformats"})cfg.v[key]="1";
        mock::reset();mock::stateKnown=mock::allKnown;mock::costUs=cost;
        auto h=mock::host();Sampler s;s.h=&h;s.hooks=mock::hooks();
        auto t=Clock::now()+1h;s.configure(cfg,t);std::vector<double> times;times.reserve(3750);
        int maxCalls=0;
        for(int i=0;i<3750;++i){
            if(i==625)mock::inVehicle=true;
            if(i==1875){mock::car=7;mock::carModel=0x5678;}
            if(i==3125)mock::inVehicle=false;
            const int before=mock::total;auto start=Clock::now();s.tick(t);
            times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
            maxCalls=std::max(maxCalls,mock::total-before);t+=16ms;
        }
        double sum=0;for(auto x:times)sum+=x;std::sort(times.begin(),times.end());
        std::cout<<(profile?"extras":"base")<<","<<cost<<","<<times.size()<<","<<std::fixed<<std::setprecision(3)<<sum/times.size()<<","<<times[3562]<<","<<times[3712]<<","<<times.back()<<","<<mock::total<<","<<maxCalls<<"\n";
    }
}
