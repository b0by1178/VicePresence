// Comparative weather decoding benchmark, not game or full tick performance.
// Use identical source against the 0.10.3 and 0.10.4 header trees.
#include "extras.hpp"
#include <array>
#include <iomanip>
#include <iostream>
#include <vector>
using namespace vp;
int main(){
    const std::array<std::string_view,24> common={"sunny","clear","clear_cool","clear_cooln","highpressure","highpressure_cool","highpressure_cooln","clouds","overcast","overcast_bright","scattered_clouds","mixed","mixed_heavy","rain","drizzle","shower","heavyrain","thunder","thunder_storm","tropical_storm","hurricane","fog","veryfoggy","misty"};
    const std::array<std::string_view,5> suffix={"","_sp","_su","_au","_w"};
    std::vector<uint32_t> known,unknown;
    for(auto family:common)for(auto season:suffix)known.push_back(weather_variant_hash(family,season));
    for(unsigned i=0;i<known.size();++i)unknown.push_back(extra_hash("vp_unrecognized_weather_"+std::to_string(i)));
    for(auto h:unknown)if(weather_code(h)!=0)return 1;
    std::vector<uint32_t> stream(32768);
    uint32_t rng=123456789;
    uint64_t checksum=0;
    for(size_t i=0;i<stream.size();++i){
        rng=rng*1664525u+1013904223u;const auto& group=i%2?known:unknown;
        stream[i]=group[(rng>>8)%group.size()];
        checksum+=weather_code(stream[i]); // warmup
    }
    constexpr size_t rounds=128;
    auto start=Clock::now();
    for(size_t i=0;i<rounds;++i)for(auto h:stream)checksum+=weather_code(h);
    const auto elapsed=std::chrono::duration<double,std::nano>(Clock::now()-start).count();
    std::cout<<stream.size()*rounds<<","<<std::fixed<<std::setprecision(3)<<elapsed/(stream.size()*rounds)<<","<<checksum<<"\n";
}
