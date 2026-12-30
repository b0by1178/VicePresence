// Identical, host-independent geographic resolver benchmark for 0.10.0 and
// 0.10.1. Not a measurement of a game tick or live native performance.
#include "locations.hpp"
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>
using namespace vp;
struct Point {float x,y;};
int main() {
    constexpr size_t count=1u<<20;
    constexpr size_t points=1u<<14;
    uint32_t rng=123456789u;
    const auto next=[&](){rng=rng*1664525u+1013904223u;return rng;};
    std::cout<<"scenario,lookups,ns_per_lookup,checksum\n";
    for(int mode=0;mode<4;++mode){
        std::vector<Point> path(points);
        for(size_t i=0;i<points;++i){
            if(mode==0)path[i]={-6329.9f,4107.5f};
            else if(mode==1){float offset=float(i%1024)/4.f;path[i]={-5900.f+offset,4203.2f};}
            else if(mode==2){const auto &a=geo::anchors[i%(sizeof(geo::anchors)/sizeof(geo::anchors[0]))];path[i]={a.x,a.y};}
            else {
                const float x=geo::minX+float(next()%uint32_t(geo::width*geo::cellSize));
                const float y=geo::minY+float(next()%uint32_t(geo::height*geo::cellSize));
                path[i]={x,y};
            }
        }
        LocationCache cache;
        uint64_t checksum=0;
        for(auto p:path)checksum+=static_cast<unsigned char>(*cache.resolve(p.x,p.y));
        cache.clear();
        auto start=std::chrono::steady_clock::now();
        for(size_t i=0;i<count;++i){auto p=path[i&(points-1)];checksum+=static_cast<unsigned char>(*cache.resolve(p.x,p.y));}
        auto elapsed=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
        const char* names[]={"stationary_cache","local_movement","anchor_jumps","random_grid"};
        std::cout<<names[mode]<<","<<count<<","<<std::fixed<<std::setprecision(3)<<elapsed/count<<","<<checksum<<"\n";
    }
}
