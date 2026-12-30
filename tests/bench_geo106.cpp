// Differential resolver benchmark, no ViceHook/game. Build against the
// pre-optimization header with -DVP_BEFORE_106 and current with no define.
// In --trace mode produce identical full outputs for comparison.
#include "locations.hpp"
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <vector>
using namespace vp;
struct Point {float x,y;};
struct Result {bool still=false,hit=false;};
static Result resolve(LocationCache& cache,Point p) {
    Result r;
#ifdef VP_BEFORE_106
    r.still=cache.stationary(p.x,p.y);
    cache.resolve(p.x,p.y,&r.hit);
#else
    cache.resolve(p.x,p.y,&r.hit,&r.still);
#endif
    if(cache.held)r.still=false; // as in production
    return r;
}
static uint32_t bits(float n){uint32_t out;std::memcpy(&out,&n,sizeof out);return out;}
int main(int argc,char**) {
    const bool trace=argc>1;
    constexpr size_t count=1u<<20,points=1u<<14;
    uint32_t rng=123456789u;
    auto next=[&](){rng=rng*1664525u+1013904223u;return rng;};
    if(!trace)std::cout<<"scenario,lookups,ns_per_lookup,checksum\n";
    for(int mode=0;mode<5;++mode){
        std::vector<Point> path(points);
        for(size_t i=0;i<points;++i){
            if(mode==0)path[i]={-6329.9f,4107.5f};
            else if(mode==1)path[i]={-5900.f+float(i%1024)/4.f,4203.2f};
            else if(mode==2){auto& a=geo::anchors[i%(sizeof(geo::anchors)/sizeof(geo::anchors[0]))];path[i]={a.x,a.y};}
            else if(mode==3){float x=geo::minX+float(next()%uint32_t(geo::width*geo::cellSize));float y=geo::minY+float(next()%uint32_t(geo::height*geo::cellSize));path[i]={x,y};}
            else {
                constexpr Point edge[]={{-7492.84f,3287.52f},{-7487.56f,3284.68f},{-7487.56f,3284.68f},{-7465.65f,3420.31f},{-7469.35f,3415.59f},{-7469.35f,3415.59f},{0,0},{30000,30000},{-6329.9f,4107.5f},{-6329.9f,4107.5f},{-6320.f,4107.5f},{-6310.f,4107.5f}};
                path[i]=edge[i%std::size(edge)];
                if(i%41==0)path[i]={std::numeric_limits<float>::quiet_NaN(),2};
                if(i%53==0)path[i]={30001,3};
            }
        }
        LocationCache cache;
        if(trace){
            for(auto p:path){
                auto r=resolve(cache,p);
                const auto& a=cache.raw;const auto& b=cache.match;
                std::cout<<mode<<','<<cache.valid<<','<<cache.held<<','<<r.still<<','<<r.hit<<','<<a.anchor<<','<<unsigned(a.label)<<','<<unsigned(a.reason)<<','<<bits(a.d2)<<','<<b.anchor<<','<<unsigned(b.label)<<','<<unsigned(b.reason)<<','<<bits(b.d2)<<'\n';
            }
            continue;
        }
        uint64_t checksum=0;
        for(auto p:path)resolve(cache,p);
        cache.clear();
        const auto start=std::chrono::steady_clock::now();
        for(size_t i=0;i<count;++i){
            auto r=resolve(cache,path[i&(points-1)]);
            checksum+=cache.match.label+cache.raw.anchor+unsigned(r.hit)+unsigned(r.still);
        }
        const auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
        const char* names[]={"stationary","local_movement","anchor_jumps","random_grid","boundary_invalid"};
        std::cout<<names[mode]<<','<<count<<','<<std::fixed<<std::setprecision(3)<<ns/count<<','<<checksum<<'\n';
    }
}
