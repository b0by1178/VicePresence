#include "mock.hpp"
#include "settings.hpp"
#include "diag.hpp"
#include <fstream>
#include <iostream>
using namespace vp;
int pass=0,fail=0;
#define CHECK(...) do{if(__VA_ARGS__)++pass;else{++fail;std::cerr<<"FAIL "<<__LINE__<<" "<<#__VA_ARGS__<<"\n";}}while(0)
void simulate(Sampler& s,Clock::time_point& t,int secs) {
    for(int i=0;i<secs*30;++i){int before=mock::total;s.tick(t);CHECK(mock::total-before<=2);t+=33ms;}
}
int main(){
    std::ifstream f("dist/VicePresence.ini");auto base=parse_ini(f);auto h=mock::host();
    auto t=Clock::now()+1h;mock::reset();mock::stateKnown=mock::allKnown;mock::inVehicle=true;
    Sampler s;s.h=&h;s.hooks=mock::hooks();base.v["diagnostics.bperf"]="1";s.configure(base,t);simulate(s,t,8);
    CHECK(s.snap.driving&&std::string(s.snap.vehicle)=="Banshee");CHECK(s.idleTicks>s.activeTicks);
    CHECK(mock::calls[n::GET_ENTITY_SPEED]==0&&mock::calls[n::GET_CLOCK_HOURS]==0&&mock::calls[n::_GET_PED_CURRENT_HELD_WEAPON]==0);
    mock::passenger=true;simulate(s,t,15);CHECK(!s.snap.driving);
    mock::passenger=false;mock::seatFails=true;simulate(s,t,15);CHECK(!s.snap.driving);
    mock::seatFails=false;simulate(s,t,15);CHECK(s.snap.driving);
    auto off=base;off.v["show.bvehicle"]="0";s.configure(off,t);simulate(s,t,5);CHECK(!s.snap.vehicle[0]);
    s.configure(base,t);simulate(s,t,5);CHECK(std::string(s.snap.vehicle)=="Banshee");
    mock::car=9;mock::carModel=0x5678;mock::labelFails=true;simulate(s,t,10);CHECK(!s.snap.vehicle[0]);
    mock::labelFails=false;simulate(s,t,25);CHECK(std::string(s.snap.vehicle)=="Infernus");
    int labels=mock::labels;mock::car=11;mock::carModel=0x1234;simulate(s,t,12);
    CHECK(std::string(s.snap.vehicle)=="Banshee"&&mock::labels==labels);
    mock::car=12;mock::carModel=0x5678;simulate(s,t,12);CHECK(std::string(s.snap.vehicle)=="Infernus"&&mock::labels==labels);
    for(auto str:{"\xc0\xaf","\xed\xa0\x80","\xf4\x90\x80\x80"}){try{CHECK(Json(shorten(str)).dump()=="\"\"");}catch(...){CHECK(false);}}
    auto all=base;all.v["extras.benvironmentallformats"]="1";for(auto k:{"extras.bspeed","extras.bvehicletype","extras.bdrivetime","extras.bgameclock","extras.bweather","extras.bweapon"})all.v[k]="1";
    s.configure(all,t);simulate(s,t,70);
    CHECK(s.snap.speedKmh==55&&s.snap.vehicleType==1&&s.snap.hourMinute==14*60+25&&s.snap.weather==1&&s.snap.weapon==1&&s.snap.driveMinutes>=1);
    auto a=activity(all,s.snap,123);CHECK(a["state"].get<std::string>().find("55 km/h")!=std::string::npos);
    int speed=mock::calls[n::GET_ENTITY_SPEED];mock::inVehicle=false;simulate(s,t,10);CHECK(!s.snap.driving&&s.snap.speedKmh<0&&s.snap.vehicleType==0&&s.snap.driveMinutes<0);
    simulate(s,t,5);CHECK(mock::calls[n::GET_ENTITY_SPEED]>=speed&&mock::calls[n::GET_ENTITY_SPEED]<=speed+4);
    s.configure(base,t);simulate(s,t,5);auto n=mock::calls[n::GET_CLOCK_HOURS];simulate(s,t,35);CHECK(mock::calls[n::GET_CLOCK_HOURS]==n);
    auto priv=all;priv.v["general.bautoprivacy"]="1";s.configure(priv,t);mock::inView=false;simulate(s,t,8);
    auto pv=activity(priv,s.snap,123);CHECK(!pv.contains("timestamps")&&!pv.contains("state"));
    auto old=base;old.v["show.bspeed"]="1";CHECK(!Preferences::load(old).values[ExtraSpeed]);
    CHECK(!Preferences::load(all).values[ExtraMission]);
    auto withTitle=all;withTitle.v["extras.bmissionname"]="1";CHECK(Preferences::load(withTitle).values[ExtraMission]);
    auto p=Preferences::load(base);p.values[ExtraSpeed]=1;p.values[ExtraWeapon]=1;std::istringstream ini(p.serialize());CHECK(Preferences::load(base,parse_ini(ini))==p);
    auto unsupported=mock::hooks();unsupported.mission=[](void*){return -2;};s.hooks=unsupported;mock::inView=true;s.schedule(t);simulate(s,t,15);CHECK(s.missionUnavailable);auto count=s.runs[Mission];simulate(s,t,20);CHECK(s.runs[Mission]==count);
    std::cout<<"Extended regression: "<<pass<<" passed, "<<fail<<" failed\n";return fail?1:0;
}
