// Source checkpoint: compile/execute only when the release build is authorized.
#include "mock.hpp"
#include "settings.hpp"
#include <iostream>
#include <stdexcept>
using namespace vp;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(#x);}while(false)
static int movement_calls() {
    using namespace vp::n;
    return mock::calls[IS_PED_SWIMMING]+mock::calls[IS_PED_SWIMMING_UNDER_WATER]+
           mock::calls[IS_PED_RUNNING]+mock::calls[IS_PED_SPRINTING]+mock::calls[IS_PED_WALKING];
}
static void simulate(Sampler& s,Clock::time_point& now,int seconds){
    for(int i=0;i<seconds*30;++i){
        const auto before=mock::total+mock::moneyCalls+mock::labels;
        const auto motionBefore=movement_calls();
        s.tick(now);
        CHECK(mock::total+mock::moneyCalls+mock::labels-before<=2);
        CHECK(movement_calls()-motionBefore<=1);
        now+=33ms;
    }
}
static int cycle(Sampler& s,Clock::time_point now){
    int before=movement_calls();bool done=false;
    for(int i=0;i<5&&!done;++i){
        s.budget={now,500,0};
        done=s.movement(now);
        CHECK(s.budget.calls<=1);
    }
    CHECK(done);return movement_calls()-before;
}
int main(){
    auto p=Preferences::load(Config{});
    CHECK(!p.values[ExtraActivity]);
    CHECK(!Options::from(Config{}).dynamicActivity);
    CHECK(Options{}.task_end()==Money+1);
    Config legacy;legacy.v["show.bdynamic"]="1";
    CHECK(!Preferences::load(legacy).values[ExtraActivity]);
    Editor e;e.begin(p);e.page=5;
    while(e.id()!=RExtraActivity)e.move(1);
    e.change(1);CHECK(e.confirmExtra&&!e.draft.values[ExtraActivity]);
    e.change(1);CHECK(!e.confirmExtra&&e.draft.values[ExtraActivity]);
    p=e.draft;CHECK(!p.same_activity(Preferences::load(Config{})));
    CHECK(Preferences::load(Config{},p.apply(Config{})).values[ExtraActivity]);
    Snapshot snap;snap.mode=Mode::Playing;snap.character=Character::Lucia;snap.zone="Port Gellhorn";
    snap.motion=Motion::Walking;
    for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style){
        p.values[Lang]=l;p.values[TextStyle]=style;
        p.values[ExtraActivity]=0;
        const auto off=p.apply(Config{});
        const auto a=activity_text(off,snap);
        auto without=snap;without.motion=Motion::None;
        const auto b=activity_text(off,without);
        CHECK(a.details==b.details&&a.state==b.state);
        CHECK(ActivityFilter::from(off).input(snap,0).snap.motion==Motion::None);
        p.values[ExtraActivity]=1;auto on=p.apply(Config{});
        for(auto motion:{Motion::Walking,Motion::Running,Motion::Swimming,Motion::Exploring,Motion::Driving}){
            auto x=snap;x.motion=motion==Motion::Driving?Motion::None:motion;x.driving=motion==Motion::Driving;
            const auto act=activity_text(on,x);
            const auto phrase=std::string(motionWithCharacter[size_t(motion)-1][l]);
            const auto expected=format(phrase,{{"character","Lucia"}});
            CHECK((act.details+" "+act.state).find(expected)!=std::string::npos);
            CHECK((act.details+" "+act.state).find("Port Gellhorn")!=std::string::npos);
        }
        // Existing police/mission and privacy output must be byte-for-byte unchanged.
        auto priority=snap;priority.wanted=3;
        auto old=activity_text(off,priority),now=activity_text(on,priority);
        CHECK(old.details==now.details&&old.state==now.state);
        priority.wanted=0;priority.mission=1;old=activity_text(off,priority);now=activity_text(on,priority);
        CHECK(old.details==now.details&&old.state==now.state);
        priority.discreet=true;now=activity_text(on,priority);
        CHECK(now.privateNow&&now.state.empty()&&now.character.empty());
        p.values[ShowCharacter]=0;now=activity_text(p.apply(Config{}),snap);
        CHECK((now.details+" "+now.state).find("Lucia")==std::string::npos);
        p.values[ShowCharacter]=1;
    }
    // Actual scheduler with fake host: defaults make zero new native calls.
    mock::reset();auto host=mock::host();Sampler s;s.h=&host;s.hooks=mock::hooks();
    mock::stateKnown=mock::allKnown;
    auto t=Clock::now();Options opt;opt.money=false;opt.adaptive=false;
    s.configure(opt,false,t);simulate(s,t,20);
    CHECK(movement_calls()==0);
    opt.dynamicActivity=true;s.configure(opt,false,t);
    mock::pedMotion=Motion::Walking;simulate(s,t,15);
    CHECK(s.snap.motion==Motion::Walking&&movement_calls()>0);
    // Preferred confirmed predicate needs exactly one call in a stable state.
    CHECK(cycle(s,t)==1);
    mock::pedMotion=Motion::Swimming;mock::underwater=true;cycle(s,t);CHECK(s.snap.motion==Motion::Swimming);
    CHECK(cycle(s,t)==1);
    mock::pedMotion=Motion::Running;mock::sprinting=true;cycle(s,t);CHECK(s.snap.motion==Motion::Running);
    mock::pedMotion=Motion::None;cycle(s,t);CHECK(s.snap.motion==Motion::Exploring);
    mock::movementFails=true;cycle(s,t);CHECK(s.snap.motion==Motion::None&&s.motionEarliest==t+30s);
    mock::movementFails=false;
    // Event hints are not truth: invalidate immediately, confirm vehicle next.
    mock::inVehicle=true;s.on_events(EventVehicle,t);CHECK(!s.motionOnFoot);
    simulate(s,t,15);CHECK(s.snap.driving&&s.snap.motion==Motion::None);
    const int drivingCalls=movement_calls();simulate(s,t,15);CHECK(movement_calls()==drivingCalls);
    mock::passenger=true;simulate(s,t,15);CHECK(!s.snap.driving&&s.snap.motion==Motion::None);
    mock::inVehicle=false;mock::vehiclePresenceFails=true;simulate(s,t,10);CHECK(!s.motionOnFoot);
    mock::vehiclePresenceFails=false;mock::pedMotion=Motion::Walking;simulate(s,t,10);CHECK(s.snap.motion==Motion::Walking);
    mock::wanted=3;simulate(s,t,10);CHECK(s.snap.motion==Motion::None&&!s.wants(Movement));
    mock::wanted=0;mock::mission=1;simulate(s,t,10);CHECK(s.snap.motion==Motion::None&&!s.wants(Movement));
    opt.dynamicActivity=false;s.configure(opt,false,t);const int offCalls=movement_calls();
    simulate(s,t,15);CHECK(movement_calls()==offCalls&&s.taskEnd==Money+1);
    std::cout<<"PASS "<<checks<<" activity checks\n";
}
