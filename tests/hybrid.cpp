// Source-only regression suite; run only after build authorization.
#include "mock.hpp"
#include "vehicle_fallback.hpp"
#include <iostream>
using namespace vp;
static int passed=0,failed=0;
#define CHECK(...) do{if(__VA_ARGS__)++passed;else{++failed;std::cerr<<"FAIL "<<__LINE__<<" "<<#__VA_ARGS__<<"\n";}}while(false)
static void advance(Sampler& s,Clock::time_point& t,int seconds) {
    for(int i=0;i<seconds*30;++i){int before=mock::total;s.tick(t);CHECK(mock::total-before<=2);t+=33ms;}
}
int main() {
    CHECK(event_hint("entered_vehicle")==EventVehicle);
    CHECK(event_hint("left_vehicle")==EventVehicle);
    CHECK(event_hint("wanted_changed")==EventWanted);
    CHECK(event_hint("player_spawned")==EventPlayer);
    CHECK(event_hint("player_died")==EventPlayer);
    CHECK(event_hint("mission_started")==0);
    CHECK(event_hint("mission_ended")==0);
    CHECK(!event_hint("unknown")&&!event_hint("mission_started_extra"));
    auto host=mock::host();CHECK(!event_abi(&host));
    host.subscribe_event=[](void*,vise_str_view_t,vise_event_fn,void*,vise_handle_t*)->vise_status_t{return VISE_OK;};
    host.unsubscribe_event=[](void*,vise_handle_t)->vise_status_t{return VISE_OK;};
    CHECK(event_abi(&host));host.abi_minor=2;CHECK(!event_abi(&host));
    host.abi_minor=3;host.size=offsetof(vise_host_api_v1,unsubscribe_event);CHECK(!event_abi(&host));
    host=mock::host();

    mock::reset();mock::stateKnown=mock::allKnown;
    Sampler s;s.h=&host;s.hooks=mock::hooks();
    auto t=Clock::now()+1h;
    s.configure(Options{},true,t);advance(s,t,6);
    CHECK(s.snap.mode==Mode::Playing&&!s.snap.driving);
    auto n=mock::total;
    mock::inVehicle=true;mock::wanted=3;mock::mission=1;
    s.on_events(EventVehicle|EventWanted,t);
    CHECK(mock::total==n); // callbacks/hints do no game reads.
    advance(s,t,2);
    CHECK(s.snap.driving&&s.snap.wanted==3);advance(s,t,12);CHECK(s.snap.mission==1);
    s.stable[Vehicle]=3;s.stable[Wanted]=3;s.stable[Mission]=3;
    CHECK(s.interval(Vehicle)==12000&&s.interval(Wanted)==4000&&s.interval(Mission)==10000);
    auto ordinary=s.opt;ordinary.adaptive=false;s.configure(ordinary,true,t);
    CHECK(s.interval(Vehicle)==3000&&s.interval(Wanted)==2000);
    ordinary.adaptive=true;s.configure(ordinary,true,t);
    // Lost event: periodic fallback still detects the change.
    mock::inVehicle=false;mock::wanted=0;mock::mission=0;advance(s,t,25);
    CHECK(!s.snap.driving&&s.snap.wanted==0&&s.snap.mission==0);
    auto* memo=s.memo(0x1234,true);std::strcpy(memo->name,"Synthetic");
    s.forget_player();CHECK(s.memo(0x1234)&&std::string(s.memo(0x1234)->name)=="Synthetic");
    s.set_mode(Mode::Loading,t);CHECK(!s.memo(0x1234));
    ordinary.wanted=false;ordinary.mission=false;s.configure(ordinary,true,t);
    const auto w=mock::calls[n::GET_PLAYER_WANTED_LEVEL];
    s.on_events(EventWanted,t);advance(s,t,10);
    CHECK(mock::calls[n::GET_PLAYER_WANTED_LEVEL]==w&&!s.wants(Mission));
    // Add-on catalogue parsing receives only test fixtures, not real game data.
    char out[48]{};
    const std::string j=R"([{"key":"0000000000001234","name":"Example addon"},{"key":"0000000000001235","name":"Other"}])";
    addon_name(j,0x1234,out);CHECK(std::string(out)=="Example addon");
    addon_name(j,0x42,out);CHECK(!out[0]);
    addon_name("invalid JSON",0x1234,out);CHECK(!out[0]);
    addon_name(R"([{"key":"0000000000001234","name":42}])",0x1234,out);CHECK(!out[0]);
    addon_name(std::string(addonCatalogLimit+1,'x'),0x1234,out);CHECK(!out[0]);
    mock::reset();mock::stateKnown=mock::allKnown;mock::inVehicle=true;
    Sampler a;a.h=&host;a.hooks=mock::hooks();a.hooks.label=nullptr;
    a.hooks.vehicleFallback=[](void*,uint64_t,char* out,size_t cap){
        if(cap<15)return false;
        std::strcpy(out,"Example addon");return true;
    };
    a.configure(Options{},true,t);advance(a,t,5);
    CHECK(std::string(a.snap.vehicle)=="Example addon"&&mock::calls[n::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL]==0);
    std::cout<<"Hybrid: "<<passed<<" passed, "<<failed<<" failed\n";
    return failed?1:0;
}
