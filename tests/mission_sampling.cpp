// Integration regression for the experimental resolver with a simulated SDK.
// This does not establish the mapping of catalogue IDs to real game scripts.
#include "mock.hpp"
#include "settings.hpp"
#include <iostream>
using namespace vp;
namespace {
int checks=0,failed=0,scriptCalls=0,scriptCount=1;
uint32_t scriptHashes[2]{};
#define CHECK(...) do { ++checks; if(!(__VA_ARGS__)) { ++failed; std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n"; }} while(false)
int scripts(uint32_t* ids,uint32_t* hashes,int cap){
    ++scriptCalls;
    if(scriptCount<=0||scriptCount>cap)return scriptCount;
    for(int i=0;i<scriptCount;++i){ids[i]=uint32_t(i+1);hashes[i]=scriptHashes[i];}
    return scriptCount;
}
void advance(Sampler& sampler,Clock::time_point& t,int seconds) {
    for(int i=0;i<seconds*30;++i){
        const auto nativesBefore=mock::total;const auto scriptsBefore=scriptCalls;
        sampler.tick(t);t+=33ms;
        CHECK(mock::total+scriptCalls-nativesBefore-scriptsBefore<=2);
        if(scriptCalls!=scriptsBefore)CHECK(mock::total==nativesBefore&&scriptCalls==scriptsBefore+1);
    }
}
}
int main(){
    mock::reset();mock::stateKnown=mock::allKnown;
    auto host=mock::host();Sampler sampler;sampler.h=&host;sampler.hooks=mock::hooks();sampler.hooks.scripts=scripts;
    auto t=Clock::now()+1h;
    Options opt;
    const auto first=missionScripts.front();auto other=first;
    for(const auto& m:missionScripts)if(m.title!=first.title){other=m;break;}
    CHECK(first.title!=other.title);
    sampler.configure(opt,true,t);advance(sampler,t,8);
    CHECK(sampler.snap.mission==0&&scriptCalls==0);
    opt.missionName=true;sampler.configure(opt,true,t);advance(sampler,t,4);
    CHECK(scriptCalls==1&&sampler.missionNames.haveBaseline&&!sampler.snap.missionTitle);
    // Preserve the pre-mission reference through a short cinematic. No title
    // query during the cinematic or until the mission flag has been refreshed.
    sampler.set_mode(Mode::Cutscene,t);
    CHECK(sampler.missionNames.haveBaseline&&sampler.missionNames.cinematic&&!sampler.snap.missionTitle);
    t+=20s;sampler.set_mode(Mode::Playing,t);
    CHECK(sampler.missionNames.haveBaseline&&sampler.missionAwaitingFlag&&!sampler.wants(MissionTitle));
    mock::mission=1;scriptHashes[0]=first.hash;
    sampler.due[Mission]=t;sampler.due[MissionTitle]=std::max(t,sampler.missionTitleEarliest);sampler.recalc();advance(sampler,t,8);
    CHECK(sampler.snap.mission==1&&sampler.snap.missionTitle==missionTitles[first.title]);
    CHECK(sampler.taskCalls[MissionTitle]>=2);
    scriptCount=2;scriptHashes[1]=other.hash;
    sampler.due[Mission]=t;sampler.due[MissionTitle]=std::max(t,sampler.missionTitleEarliest);sampler.recalc();advance(sampler,t,8);
    CHECK(sampler.snap.mission==1&&!sampler.snap.missionTitle);
    scriptCount=-1;sampler.due[Mission]=t;sampler.due[MissionTitle]=std::max(t,sampler.missionTitleEarliest);sampler.recalc();advance(sampler,t,8);
    CHECK(!sampler.snap.missionTitle);
    const int afterFailure=scriptCalls;
    scriptCount=1;advance(sampler,t,12);
    CHECK(scriptCalls==afterFailure);
    opt.privacy=true;sampler.configure(opt,true,t);advance(sampler,t,5);
    CHECK(scriptCalls==afterFailure&&!sampler.snap.missionTitle&&!sampler.missionNames.haveBaseline);
    opt.privacy=false;opt.missionName=false;sampler.configure(opt,true,t);advance(sampler,t,10);
    CHECK(scriptCalls==afterFailure&&!sampler.snap.missionTitle);
    opt.missionName=true;sampler.configure(opt,true,t);advance(sampler,t,75);
    CHECK(sampler.snap.mission==1&&!sampler.snap.missionTitle&&scriptCalls==afterFailure);
    mock::mission=0;scriptHashes[0]=0;sampler.due[Mission]=t;sampler.due[MissionTitle]=std::max(t,sampler.missionTitleEarliest);sampler.recalc();advance(sampler,t,8);
    CHECK(sampler.snap.mission==0&&sampler.missionNames.haveBaseline&&!sampler.snap.missionTitle);
    mock::mission=1;scriptHashes[0]=first.hash;sampler.due[Mission]=t;sampler.due[MissionTitle]=std::max(t,sampler.missionTitleEarliest);sampler.recalc();advance(sampler,t,8);
    CHECK(sampler.snap.mission==1&&sampler.snap.missionTitle==missionTitles[first.title]);
    sampler.set_mode(Mode::Cutscene,t);
    CHECK(sampler.missionNames.haveBaseline&&!sampler.snap.missionTitle);
    t+=15s;sampler.set_mode(Mode::Playing,t);
    CHECK(!sampler.wants(MissionTitle));
    sampler.due[Mission]=t;sampler.recalc();advance(sampler,t,8);
    CHECK(sampler.snap.mission==1&&sampler.snap.missionTitle==missionTitles[first.title]&&!sampler.missionAwaitingFlag);
    sampler.set_mode(Mode::Cutscene,t);t+=121s;sampler.set_mode(Mode::Playing,t);
    CHECK(!sampler.missionNames.haveBaseline&&!sampler.snap.missionTitle);
    // Invalid SDK results back off 60/120/240s. No real native calls in this direct fixture.
    Sampler retry;retry.hooks.scripts=scripts;retry.snap.mission=0;retry.detailPerf=true;
    scriptCount=-1;auto retryAt=t;
    for(int seconds:{60,120,240}){
        retry.run(MissionTitle,retryAt);
        CHECK(retry.missionTitleEarliest==retryAt+std::chrono::seconds(seconds));
        const int beforeRetry=scriptCalls;
        retry.run(MissionTitle,retryAt+1s);
        CHECK(scriptCalls==beforeRetry);
        retryAt=retry.missionTitleEarliest;
    }
    scriptCount=1;scriptHashes[0]=0;retry.run(MissionTitle,retryAt);
    CHECK(!retry.missionTitleFailures&&retry.missionNames.haveBaseline);
    CHECK(retry.missionTiming.reads==4&&retry.missionTiming.invalid==3&&retry.missionTiming.baselines==1);
    opt.missionName=false;sampler.configure(opt,true,t);
    const int beforeDisabled=scriptCalls;advance(sampler,t,30);
    CHECK(!sampler.snap.missionTitle&&scriptCalls==beforeDisabled);
    std::cout<<"Mission sampling: "<<checks-failed<<"/"<<checks<<" passed\n";
    return failed?1:0;
}
