#include "game.hpp"
#include "settings.hpp"
#include <iostream>
using namespace vp;
int main(){
    int fail=0,pass=0;
    auto check=[&](bool ok,int line){if(ok)++pass;else{++fail;std::cerr<<"FAIL "<<line<<"\n";}};
#define CHECK(x) check(bool(x),__LINE__)
    auto t=Clock::time_point{}+100s;
    const uint32_t unknown=0;
    uint32_t first=0, same=0, other=0;
    const auto firstTitle=missionScripts[0].title;
    first=missionScripts[0].hash;
    for(auto row:missionScripts){
        if(row.title==firstTitle&&row.hash!=first)same=row.hash;
        if(row.title!=firstTitle)other=row.hash;
    }
    const uint32_t candidate[]={first,first,unknown};
    const uint32_t ambiguous[]={first,other};
    MissionNames m;MissionMatch status{};
    CHECK(!m.observe(candidate,3,1,t,&status)&&status==MissionMatch::NoReference); // no baseline, e.g. enable mid-mission
    m.reset();
    CHECK(!m.observe(&unknown,1,0,t,&status)&&status==MissionMatch::Baseline);
    CHECK(m.observe(candidate,3,1,t+1s,&status)==missionTitles[firstTitle]&&status==MissionMatch::Confirmed);
    CHECK(!m.observe(ambiguous,2,1,t+2s,&status)&&status==MissionMatch::Ambiguous);
    CHECK(!m.observe(&unknown,1,1,t+3s,&status)&&status==MissionMatch::NoMatch);
    CHECK(!m.observe(candidate,MissionNames::capacity+1,1,t+4s));
    CHECK(!m.observe(candidate,-1,1,t+5s));
    CHECK(!m.observe(candidate,3,0,t+6s)); // already running in free roam
    CHECK(!m.observe(candidate,3,1,t+7s));
    m.reset();m.observe(&unknown,1,0,t);
    CHECK(!m.observe(candidate,3,1,t+91s)); // stale baseline
    m.reset();m.observe(&unknown,1,0,t);
    CHECK(m.observe(candidate,3,1,t+1s)!=nullptr);
    m.state(-1,t+2s);
    CHECK(!m.observe(candidate,3,1,t+3s));
    if(same){m.reset();m.observe(&unknown,1,0,t);uint32_t duplicates[]={first,same};CHECK(m.observe(duplicates,2,1,t+1s)==missionTitles[firstTitle]);}
    // Find a guaranteed pair of different scripts sharing one title.
    for(size_t i=0;i<missionScripts.size();++i)for(size_t j=i+1;j<missionScripts.size();++j){
        if(missionScripts[i].title!=missionScripts[j].title)continue;
        m.reset();m.observe(&unknown,1,0,t);
        uint32_t pair[]={missionScripts[i].hash,missionScripts[j].hash};
        CHECK(m.observe(pair,2,1,t+1s)==missionTitles[missionScripts[i].title]);
    }
    // A short cinematic can bridge a valid free-roam baseline; a long one
    // or stale reference cannot. No baseline is fabricated mid-mission.
    m.reset();m.observe(&unknown,1,0,t);
    m.suspend_cinematic(t+80s);
    CHECK(m.cinematic&&m.haveBaseline);
    m.resume_cinematic(t+125s);
    CHECK(!m.cinematic&&m.haveBaseline);
    CHECK(m.observe(candidate,3,1,t+126s)==missionTitles[firstTitle]);
    m.suspend_cinematic(t+150s);m.resume_cinematic(t+170s);
    CHECK(m.observe(candidate,3,1,t+171s)==missionTitles[firstTitle]);
    m.suspend_cinematic(t+172s);m.resume_cinematic(t+293s);
    CHECK(!m.haveBaseline&&!m.observe(candidate,3,1,t+294s));
    m.reset();m.observe(&unknown,1,0,t);m.suspend_cinematic(t+91s);
    CHECK(!m.haveBaseline&&!m.cinematic);
    m.reset();m.suspend_cinematic(t);m.resume_cinematic(t+1s);
    CHECK(!m.haveBaseline&&!m.observe(candidate,3,1,t+2s));
    Config c;Snapshot s;s.mode=Mode::Playing;s.mission=1;s.missionTitle=missionTitles[firstTitle];
    CHECK(!Preferences::load(c).values[ExtraMission]);
    CHECK(!Options::from(c).missionName);
    CHECK(!ActivityFilter::from(c).input(s,0).snap.missionTitle);
    CHECK(activity_text(c,s).state.find(s.missionTitle)==std::string::npos);
    c.v["extras.bmissionname"]="1";
    auto p=Preferences::load(c);CHECK(p.values[ExtraMission]);CHECK(!p.same_activity(Preferences::load(Config{})));
    CHECK(ActivityFilter::from(c).input(s,0).snap.missionTitle==s.missionTitle);
    for(int style=0;style<4;++style){c.v["custom.itextstyle"]=std::to_string(style);CHECK(activity_text(c,s).state.find(s.missionTitle)!=std::string::npos);}
    for(auto key:{"general.bspoilermode","general.bprivacymode","show.bmission"}){
        auto hidden=c;hidden.v[key]=std::string(key)=="show.bmission"?"0":"1";
        CHECK(!ActivityFilter::from(hidden).input(s,0).snap.missionTitle);
        CHECK(activity_text(hidden,s).state.find(s.missionTitle)==std::string::npos);
    }
    Sampler sampler;sampler.hooks.scripts=[](uint32_t*,uint32_t*,int){return -1;};
    sampler.hooks.mission=[](void*){return 0;};sampler.snap.mission=0;
    CHECK(!sampler.wants(MissionTitle));
    sampler.opt.missionName=true;CHECK(sampler.wants(MissionTitle));
    sampler.snap.background=true;CHECK(!sampler.wants(MissionTitle));
    sampler.snap.background=false;sampler.opt.mission=false;CHECK(!sampler.wants(MissionTitle));
    std::cout<<"Mission regression: "<<pass<<" passed, "<<fail<<" failed\n";
    return fail?1:0;
}
