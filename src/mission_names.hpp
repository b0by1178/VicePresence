#pragma once
#include "core.hpp"
#include "mission_catalog.hpp"
#include <bitset>

namespace vp {
// A story node being active means it is offered, NOT that its mission is running.
// Instead use read-only running script hashes, a recent free-roam baseline, and
// the existing verified mission-state gate. Content IDs are candidates, not a
// proven mapping to runtime script names; all ambiguous cases keep generic text.
enum class MissionMatch : uint8_t { None, Baseline, NoReference, NoMatch, Ambiguous, Confirmed, Count };
struct MissionNames {
    using Mask=std::bitset<missionScripts.size()>;
    static constexpr int capacity=512;
    Mask baseline{};
    Clock::time_point baselineAt{}, cinematicAt{};
    bool haveBaseline=false, inMission=false, cinematic=false;
    void reset() { baseline.reset();haveBaseline=false;inMission=false;cinematic=false;baselineAt={};cinematicAt={}; }
    // Keep only an already valid reference, for a short uninterrupted cinematic.
    // Never synthesize a reference during a mission or across a player/load reset.
    void suspend_cinematic(Clock::time_point now) {
        if(!haveBaseline||(!inMission&&now-baselineAt>90s)){reset();return;}
        cinematic=true;cinematicAt=now;
    }
    void resume_cinematic(Clock::time_point now) {
        if(!cinematic||now<cinematicAt||now-cinematicAt>120s){reset();return;}
        // Pause the age of a pre-mission baseline only during this bounded interval.
        if(!inMission)baselineAt+=now-cinematicAt;
        cinematic=false;cinematicAt={};
    }
    void state(int value,Clock::time_point now) {
        if(value<0){reset();return;}
        if(value==0 && inMission)reset();
        if(value==1 && !inMission) {
            inMission=true;
            if(!haveBaseline||now-baselineAt>90s)haveBaseline=false;
        }
    }
    static auto find_script(uint32_t hash) {
        return std::lower_bound(missionScripts.begin(),missionScripts.end(),hash,
            [](const MissionScript& row,uint32_t value){return row.hash<value;});
    }
    static Mask matched(const uint32_t* hashes,int count) {
        Mask result;
        for(int i=0;i<count;++i) {
            auto pos=find_script(hashes[i]);
            if(pos!=missionScripts.end()&&pos->hash==hashes[i])result.set(size_t(pos-missionScripts.begin()));
        }
        return result;
    }
    const char* observe(const uint32_t* hashes,int count,int mission,Clock::time_point now,MissionMatch* status=nullptr) {
        if(status)*status=MissionMatch::None;
        state(mission,now);
        if(count<=0||count>capacity){ if(mission==0)reset();return nullptr; }
        if(mission==0){baseline=matched(hashes,count);baselineAt=now;haveBaseline=true;if(status)*status=MissionMatch::Baseline;return nullptr;}
        if(mission!=1||!haveBaseline||cinematic){if(status)*status=MissionMatch::NoReference;return nullptr;}
        // Resolve only new, matching scripts; no second bitset or full catalogue
        // pass during the mission. Stop at the first ambiguous title.
        int title=-1;
        for(int i=0;i<count;++i){
            auto pos=find_script(hashes[i]);
            if(pos==missionScripts.end()||pos->hash!=hashes[i]||baseline.test(size_t(pos-missionScripts.begin())))continue;
            const int candidate=pos->title;
            if(title>=0&&title!=candidate){if(status)*status=MissionMatch::Ambiguous;return nullptr;}
            title=candidate;
        }
        if(status)*status=title<0?MissionMatch::NoMatch:MissionMatch::Confirmed;
        return title<0?nullptr:missionTitles[size_t(title)];
    }
};
}
