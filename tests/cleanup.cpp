// Prepared for the future C++ regression run; not compiled in this checkpoint.
#include "mock.hpp"
#include "settings.hpp"
#include "vehicle_fallback.hpp"
#include <iostream>

using namespace vp;
static int checks=0,failed=0,missionReads=0;
#define CHECK(...) do{++checks;if(!(__VA_ARGS__)){++failed;std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n";}}while(false)

static int sampled_calls(){return mock::total+mock::moneyCalls+mock::labels+missionReads;}
static void simulate(Sampler& s,Clock::time_point& t,int seconds){
    for(int i=0;i<seconds*30;++i){
        const int before=sampled_calls();
        s.tick(t);t+=33ms;
        CHECK(sampled_calls()-before<=2);
    }
}

int main(){
    Options base;
    CHECK(base.task_end()==Money+1);
    const std::array<std::pair<bool Options::*,Task>,7> extras={{{&Options::speed,Speed},
        {&Options::vehicleType,VehicleType},{&Options::gameClock,GameClock},
        {&Options::weather,Weather},{&Options::weapon,Weapon},
        {&Options::driveTime,DriveTime},{&Options::missionName,MissionTitle}}};
    for(const auto& pair:extras){
        auto opt=base;opt.*(pair.first)=true;
        CHECK(opt.task_end()==pair.second+1);
    }
    auto noMission=base;noMission.missionName=true;noMission.mission=false;
    CHECK(noMission.task_end()==Money+1);

    mock::reset();mock::stateKnown=mock::allKnown;mock::inVehicle=true;
    auto host=mock::host();Sampler s;s.h=&host;s.hooks=mock::hooks();
    s.hooks.mission=[](void*){++missionReads;return mock::mission;};
    auto t=Clock::now()+1h;
    base.money=true;
    s.configure(base,false,t);simulate(s,t,40);
    CHECK(s.snap.money==1000&&s.snap.driving&&std::string(s.snap.vehicle)=="Banshee");
    CHECK(!s.natives&&!s.deferred&&!s.spread&&!s.cacheHits&&!s.idleTicks&&!s.activeTicks);
    CHECK(s.taskEnd==Money+1&&s.runs[Speed]==0&&s.runs[MissionTitle]==0);
    auto enabled=base;enabled.speed=true;enabled.weather=true;
    s.configure(enabled,false,t);simulate(s,t,35);
    CHECK(s.taskEnd==Weather+1&&s.snap.speedKmh==55&&s.snap.weather==1);
    s.configure(enabled,true,t);s.due[Money]=t;s.recalc();simulate(s,t,40);
    CHECK(s.natives>0&&s.idleTicks>0&&s.activeTicks>0&&s.taskCalls[Core]>0);
    CHECK(s.taskCalls[Money]>0);
    const auto n=s.natives,hits=s.cacheHits,idle=s.idleTicks,active=s.activeTicks;
    s.configure(base,false,t);simulate(s,t,20);
    CHECK(s.taskEnd==Money+1&&s.snap.speedKmh<0&&!s.snap.weather);
    CHECK(s.natives==n&&s.cacheHits==hits&&s.idleTicks==idle&&s.activeTicks==active);
    // A prior native consumes one budget slot; moneyGet can use only the remaining one.
    Sampler one;one.hooks=mock::hooks();
    one.budget={t,500,1};const auto beforeMoney=mock::moneyCalls;
    CHECK(!one.money_stage());CHECK(one.budget.calls==2&&mock::moneyCalls-beforeMoney==1);
    CHECK(one.moneyStep==1);
    one.budget={t,500,1};const auto beforeLabel=mock::labels;
    one.read_name(99);CHECK(one.budget.calls==2&&mock::labels-beforeLabel==1);
    CHECK(std::string(one.carName)=="Banshee");
    char out[48]{};sanitize_vehicle_name("NOT FOUND",out);CHECK(!out[0]);
    addon_name(R"([{"key":"0000000000001234","name":"NOT FOUND"}])",0x1234,out);
    CHECK(!out[0]);
    // Scoped adaptive diagnostics: a reason-only change must not reset zone stability.
    Sampler audited;audited.h=&host;audited.hooks=mock::hooks();
    audited.hooks.mission=[](void*){++missionReads;return mock::mission;};
    audited.opt.zoneDiagnostics=true;audited.pedLo=mock::ped;audited.pedHi=2;
    audited.budget={t,500,0};CHECK(audited.run(Zone,t));
    audited.snap.zoneReason=audited.geoCache.match.reason==GeoReason::Unknown?GeoReason::Anchor:GeoReason::Unknown;
    audited.stable[Zone]=2;audited.budget={t,500,0};CHECK(audited.run(Zone,t));
    CHECK(audited.stable[Zone]==3);
    audited.budget={t,500,0};CHECK(audited.run(Weather,t));
    CHECK(audited.snap.weather==1);
    audited.budget={t,500,0};CHECK(audited.run(Weather,t));
    CHECK(audited.snap.weather==1);
    mock::failAll=true;audited.budget={t,500,0};CHECK(audited.run(Weather,t));
    CHECK(!audited.snap.weather&&!audited.snap.weatherRaw);mock::failAll=false;
    mock::mission=-1;audited.budget={t,500,0};CHECK(audited.run(Mission,t));
    CHECK(audited.snap.mission==-1&&audited.missionEarliest>=t+30s);
    const int missionBefore=missionReads;audited.budget={t+5s,500,0};CHECK(audited.run(Mission,t+5s));
    CHECK(missionReads==missionBefore);mock::mission=0;
    // Unchanged user.ini serialization / compatibility.
    auto pref=Preferences::load(Config{});pref.values[ExtraMission]=1;pref.values[BackKey]=Preferences::escapeVK;
    std::istringstream saved(pref.serialize());CHECK(Preferences::load(Config{},parse_ini(saved))==pref);
    std::cout<<"Cleanup: "<<checks-failed<<"/"<<checks<<" passed\n";
    return failed?1:0;
}
