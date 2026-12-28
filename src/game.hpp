#pragma once
// Game sampling for VicePresence 0.9.0. Runs only on ViceHook's script tick (the thread that
// may call natives). Every query has its own interval, at most two queries run per tick and
// secondary queries wait for the next tick once the per-tick budget is spent.
#include "vicehook.hpp"
#include "locations.hpp"
#include "scheduler.hpp"
#include "extras.hpp"
#include "vise.h"
#include <cstddef>
#include <optional>
namespace vp {
inline vise_str_view_t view(std::string_view s) { return {s.data(), s.size()}; }
inline bool native_abi(const vise_host_api_v1* h) {
    return h && h->abi_major == 1 && h->abi_minor >= 1 && h->size >= offsetof(vise_host_api_v1, invoke_native) + sizeof(h->invoke_native) &&
           h->invoke_native && h->query_capability && h->register_tick && h->unregister_tick;
}
inline bool optional_abi(const vise_host_api_v1* h) { return h->abi_minor >= 2 && h->size >= offsetof(vise_host_api_v1, target_image) + sizeof(h->target_image); }

// Natives used by 0.9.0. Names and argument cells as in ViceHook 0.35.0 sdk/inc/natives.h
// (Entity and Vector3 take two cells). tests/verify_sdk.py checks every call against that file.
namespace n {
inline constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ULL;
inline constexpr uint64_t IS_SCREEN_FADED_OUT = 0x20D007B80AB8D37FULL;
inline constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077ULL;
inline constexpr uint64_t GET_PLAYER_INDEX = 0x26A8372BB81C7A4FULL;
inline constexpr uint64_t IS_PLAYER_PLAYING = 0x93551A734004CA67ULL;
inline constexpr uint64_t GET_PLAYER_WANTED_LEVEL = 0xF6740262543ACD06ULL;
inline constexpr uint64_t IS_PED_IN_ANY_VEHICLE = 0xE2DA35F466854298ULL;
inline constexpr uint64_t GET_VEHICLE_PED_IS_USING = 0xE5D157829F6B52FEULL;
inline constexpr uint64_t GET_PED_IN_VEHICLE_SEAT = 0x8F49AC9944BF22DDULL;
inline constexpr uint64_t GET_ENTITY_MODEL = 0x6DEF2C9A2589560CULL;
inline constexpr uint64_t GET_DISPLAY_NAME_FROM_VEHICLE_MODEL = 0x18E48FD30685E9FAULL;
inline constexpr uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9ULL;
inline constexpr uint64_t GET_ENTITY_SPEED = 0x5ACC207E04945AEFULL;
inline constexpr uint64_t GET_CLOCK_HOURS = 0x3D4E6E6637D30DF7ULL;
inline constexpr uint64_t GET_CLOCK_MINUTES = 0x47DC2440B1E9DDCEULL;
inline constexpr uint64_t GET_PREV_WEATHER_TYPE_HASH_NAME = 0x4358CD16B414BD51ULL;
inline constexpr uint64_t _GET_PED_CURRENT_HELD_WEAPON = 0xA8FED2547BDA3A0FULL;
inline constexpr uint64_t IS_THIS_MODEL_A_CAR = 0x53852E42645E00E9ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_BIKE = 0xDEDA33888CCE42E0ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_BOAT = 0xA48BC4EA86630383ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_HELI = 0x6241EB3F464A92E9ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_PLANE = 0x535078529427C5E3ULL;
inline constexpr uint64_t IS_THIS_MODEL_A_BICYCLE = 0xD7CA5AE9D45F5198ULL;
// VISE host money queries ("VISECAS1", "VISEBANK"), kept from 0.7.x as the fallback when
// ViceHook's moneyGet export is missing. Not part of natives.h.
inline constexpr uint64_t VISE_CASH = 0x5649534543415331ULL;
inline constexpr uint64_t VISE_BANK = 0x5649534542414E4BULL;
}

enum Task : uint8_t { Core, Wanted, Who, Vehicle, Mission, Zone, Money, Speed, VehicleType, GameClock, Weather, Weapon, DriveTime, TaskCount };
enum class Level : uint8_t { Active, Paused, Blocked, Background };

struct Hooks {
    ReadState state = nullptr;
    ReadBalance money = nullptr;
    ReadLabel label = nullptr;
    InView inView = nullptr;
    int (*mission)(void*) = nullptr; // -1 unknown, 0 no mission, 1 mission
    void* missionUser = nullptr;
};

// Settings copied out of Config once per change: the tick never touches std::map or strings.
struct Options {
    bool enabled = true, privacy = false, character = true, wanted = true, mission = true, zone = true, vehicle = true, money = false;
    bool adaptive = true, protection = true, autoPrivacy = false;
    bool speed = false, vehicleType = false, driveTime = false, gameClock = false, weather = false, weapon = false;
    int budgetUs = 500;
    int interval[TaskCount] = {1000, 2000, 3000, 3000, 5000, 10000, 30000, 3000, 3000, 30000, 30000, 5000, 15000};
    void profile(int mode){
        // Ultra light matches 0.8.0 (no more calls by default). Balanced and Detailed are explicit opt-ins.
        if(mode==0)return;
        for(int t=0;t<TaskCount;++t){
            const int divisor=mode==2?2:1;
            if(mode==1&&t<Zone)continue;
            const int lower=t==Core?250:500;
            interval[t]=std::max(lower,mode==1?interval[t]*3/4:interval[t]/divisor);
        }
    }
    static Options from(const Config& c,bool applyProfile=true) {
        Options o;
        o.enabled = c.flag("general.bEnabled"); o.privacy = c.flag("general.bPrivacyMode", false);
        o.character = c.flag("show.bCharacter")&&!c.flag("general.bSpoilerMode",false); o.wanted = c.flag("show.bWanted"); // general.bMissionMemory: 0.7.x switch, no longer in the shipped INI. An explicit 0 in an old INI is
        // still honoured so an update never starts reading game memory that the user had turned off.
        o.mission = c.flag("show.bMission") && c.flag("general.bMissionMemory") && !c.flag("general.bSpoilerMode",false);
        o.zone = c.flag("show.bZone"); o.vehicle = c.flag("show.bVehicle"); o.money = c.flag("show.bMoney", false);
        o.adaptive = c.flag("performance.bAdaptiveSampling");
        o.protection = c.flag("performance.bAdaptiveProtection");
        o.autoPrivacy = c.flag("general.bAutoPrivacy",false);
        o.speed = c.flag("extras.bSpeed",false); o.vehicleType = c.flag("extras.bVehicleType",false);
        o.driveTime = c.flag("extras.bDriveTime",false); o.gameClock = c.flag("extras.bGameClock",false);
        o.weather = c.flag("extras.bWeather",false); o.weapon = c.flag("extras.bWeapon",false);
        o.budgetUs = c.budget_us();
        static const char* keys[TaskCount] = {"performance.iStateIntervalMs", "performance.iWantedIntervalMs", "performance.iCharacterIntervalMs",
            "performance.iVehicleIntervalMs", "performance.iMissionIntervalMs", "performance.iZoneIntervalMs", "performance.iMoneyIntervalMs"};
        for (int t = 0; t <= Money; ++t) o.interval[t] = c.integer(keys[t], o.interval[t], t == Core ? 250 : 500, 300000);
        if(applyProfile)o.profile(c.integer("performance.iProfile",0,0,2));
        return o;
    }
};

// Game-thread gate: sampling runs only with the activity enabled and, unless the user opted out,
// only while Discord is connected. The menu keeps working either way (it is outside this gate).
inline bool should_sample(bool enabled, bool discordUp, bool suspendWhenDown) { return enabled && (discordUp || !suspendWhenDown); }

struct Sampler {
    const vise_host_api_v1* h = nullptr;
    Hooks hooks;
    Options opt;
    Snapshot snap;
    Level level = Level::Blocked;
    bool inView = true;
    // Plain-data cache and resumable stages. Never allocate in the sampling path.
    uint64_t pedLo=0,pedHi=0,whoLo=0,whoHi=0,carLo=0,carHi=0,nameModel=0,carModel=0;
    bool carDriver=false, missionUnavailable=false;
    char carName[48]{};
    struct ModelMemo {uint64_t key=0;char name[48]{};uint8_t type=0;Clock::time_point retry{};};
    std::array<ModelMemo,8> models{};size_t modelCursor=0;
    ModelMemo* memo(uint64_t key,bool create=false){
        if(!key)return nullptr;
        for(auto& m:models)if(m.key==key)return &m;
        if(!create)return nullptr;
        auto& m=models[modelCursor++%models.size()];m={};m.key=key;return &m;
    }
    Clock::time_point whoCheck{}, seatCheck{}, nameRetry{}, due[TaskCount]{}, nextDue{}, driveSince{};
    uint8_t stable[TaskCount]{};
    uint8_t coreStep=0, vehicleStep=0, moneyStep=0, clockStep=0, typeStep=0;
    uint64_t probeLo=0,probeHi=0; uint32_t coreKnown=0, playerIndex=0;
    uint64_t typeModel=0; uint32_t pendingLabel=0; int clockHour=-1;
    int64_t moneyParts[4]{-1,-1,-1,-1};
    TickBudget budget; Protection protection;
    uint64_t natives=0,deferred=0,spread=0,cacheHits=0,runs[TaskCount]{};
    uint64_t idleTicks=0, activeTicks=0;
    std::array<uint64_t,TaskCount> taskNs{}, taskCalls{}, taskMaxNs{};
    bool detailPerf=false;
    std::optional<vise_native_ctx_v1> call(uint64_t hash, std::initializer_list<uint64_t> args, size_t count) {
        ++natives; ++budget.calls;
        vise_native_ctx_v1 c{}; c.size = sizeof(c); c.arg_count = uint32_t(args.size()); std::copy(args.begin(), args.end(), c.args);
        if (h->invoke_native(h->ctx, hash, &c) != VISE_OK || c.return_count < count || c.return_count > VISE_NATIVE_MAX_RETURNS) return {};
        return c;
    }
    bool yes(uint64_t hash, std::initializer_list<uint64_t> args) { auto r = call(hash, args, 1); return r && uint32_t(r->returns[0]) == 1; }

    void configure(const Config& c, Clock::time_point now) {
        configure(Options::from(c),c.flag("diagnostics.bPerf",false),now);
    }
    void configure(Options options,bool detailed,Clock::time_point now){
        const Options old=opt; opt=options; detailPerf=detailed;
        if (!wants(Wanted)) snap.wanted=-1;
        if (!wants(Who)) { snap.character=Character::Other; whoLo=whoHi=0; }
        if (!wants(Mission)) snap.mission=-1;
        if (!wants(Zone)) snap.zone="";
        if (!wants(Money)) snap.money=-1;
        if (!opt.vehicle) { snap.vehicle[0]=0; carName[0]=0; nameModel=0; }
        if (!opt.speed) snap.speedKmh=-1;
        if (!opt.vehicleType) { snap.vehicleType=0; typeModel=0; typeStep=0; }
        if (!opt.gameClock) { snap.hourMinute=-1; clockStep=0; }
        if (!opt.weather) snap.weather=0;
        if (!opt.weapon) snap.weapon=0;
        if (!opt.driveTime) { driveSince={}; snap.driveMinutes=-1; }
        if(old.protection!=opt.protection)protection={};
        if (old.enabled!=opt.enabled || old.privacy!=opt.privacy || old.autoPrivacy!=opt.autoPrivacy || old.adaptive!=opt.adaptive || due[Core]==Clock::time_point{}) {
            if(old.enabled!=opt.enabled||old.privacy!=opt.privacy){forget_player();snap.mode=Mode::Uncertain;}
            schedule(now);return;
        }
        const bool changed[TaskCount]={false,old.wanted!=opt.wanted,old.character!=opt.character,
            old.vehicle!=opt.vehicle || old.vehicleType!=opt.vehicleType,old.mission!=opt.mission,old.zone!=opt.zone,old.money!=opt.money,
            old.speed!=opt.speed,old.vehicleType!=opt.vehicleType,old.gameClock!=opt.gameClock,old.weather!=opt.weather,old.weapon!=opt.weapon,old.driveTime!=opt.driveTime};
        if (changed[Vehicle]) { vehicleStep=0; nameRetry={}; }
        for(int t=0;t<TaskCount;++t) if(changed[t] || old.interval[t]!=opt.interval[t]) { due[t]=now+std::chrono::milliseconds(120*t); stable[t]=0; }
        recalc();
    }
    void forget_player() {
        whoLo=whoHi=carLo=carHi=nameModel=carModel=typeModel=0;
        carDriver=false; carName[0]=0; whoCheck=seatCheck=nameRetry=driveSince={};
        vehicleStep=moneyStep=clockStep=typeStep=0;models={};modelCursor=0;
        const auto mode=snap.mode; const bool bg=snap.background; snap={}; snap.mode=mode; snap.background=bg;
        for(auto& s:stable) s=0;
    }
    void schedule(Clock::time_point now) {
        coreStep=vehicleStep=moneyStep=clockStep=typeStep=0;
        due[Core]=now; nextDue=now;
        for(int t=1;t<TaskCount;++t) due[t]=now+std::chrono::milliseconds(120*t);
    }
    void recalc() {
        nextDue=due[Core];
        if(secondary_allowed()) for(int t=1;t<TaskCount;++t) if(wants(t)) nextDue=std::min(nextDue,due[t]);
    }
    bool wants(int t) const {
        switch (t) {
            case Wanted: return opt.wanted;
            case Who: return opt.character;
            case Vehicle: return true; // "Driving" needs it even with the vehicle name hidden.
            case Mission: return opt.mission && hooks.mission && !missionUnavailable;
            case Zone: return opt.zone;
            case Money: return opt.money;
            case Speed: return opt.speed && carDriver && (carLo||carHi);
            case VehicleType: return opt.vehicleType && !(opt.protection&&protection.tier==2) && carModel && (typeModel!=carModel || typeStep);
            case GameClock: return opt.gameClock;
            case Weather: return opt.weather;
            case Weapon: return opt.weapon && !(opt.protection&&protection.tier==2);
            case DriveTime: return opt.driveTime && carDriver;
            default: return false;
        }
    }
    int interval(int t) const {
        int ms = opt.interval[t];
        if(t>=Speed && opt.protection && protection.tier) ms*=protection.tier==2?4:2;
        if (!opt.adaptive) return ms;
        if (t == Core) return level == Level::Background ? ms * 5 : level == Level::Paused ? ms * 2 : ms;
        // Player idle: a value unchanged three reads in a row is read half as often.
        if ((t == Vehicle || t == Zone || t == Money || t == Mission) && stable[t] >= 3) ms *= 2;
        return ms;
    }
    bool secondary_allowed() const {
        return snap.mode == Mode::Playing && !opt.privacy && !(opt.autoPrivacy && snap.background) && (level == Level::Active || !opt.adaptive) && (pedLo || pedHi);
    }
    // Idle path: a deadline check, no copying, scanning or native calls.
    bool tick(Clock::time_point t0) {
        if(!opt.enabled || !h || opt.privacy) return false;
        if(t0<nextDue) { ++idleTicks; return false; }
        ++activeTicks; const Snapshot before=snap;
        budget={t0,opt.budgetUs,0};
        int ran=0; bool slow=false;
        auto execute=[&](int t) {
            auto start=detailPerf?Clock::now():Clock::time_point{}; const auto nc=natives;
            bool complete=t==Core?core(t0):run(t,t0);
            if(detailPerf) { auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count()); taskNs[t]+=ns; taskMaxNs[t]=std::max(taskMaxNs[t],ns); taskCalls[t]+=natives-nc; }
            ++ran;
            if(complete) due[t]=t0+std::chrono::milliseconds(interval(t));
            else { due[t]=t0; ++spread; }
            return complete;
        };
        if(t0>=due[Core] && budget.available()) {
            if(!execute(Core)) { recalc(); if(opt.protection && Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs)) protection.observe(true,t0); return snap!=before; }
        }
        if(secondary_allowed()) {
            uint32_t visited=0;
            while(ran<2 && budget.available()) {
                int next=-1;
                for(int t=1;t<TaskCount;++t) if(!(visited&(1u<<t)) && wants(t)&&due[t]<=t0 &&
                    (next<0 || due[t]<due[next])) next=t;
                if(next<0) break;
                visited|=1u<<next;
                if(!execute(next)) break;
            }
            slow=Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs);
            if(slow || ran>=2 || budget.calls>=2) for(int t=1;t<TaskCount;++t) if(wants(t)&&due[t]<=t0) ++(slow?deferred:spread);
        }
        if(opt.protection){protection.observe(slow,t0);if(protection.tier==2){snap.weapon=0;snap.vehicleType=0;typeModel=0;}}
        recalc(); return snap!=before;
    }
    void set_mode(Mode m, Clock::time_point now) {
        const auto old = snap.mode;
        if (m == old) return;
        snap.mode = m;
        // Back from a load, a death or a switch: the save, ped or vehicle may differ.
        if (m == Mode::Playing && (old == Mode::Loading || old == Mode::Dead || old == Mode::Switching || old == Mode::Menu || old == Mode::Uncertain)) {
            forget_player(); schedule(now); due[Core] = now + std::chrono::milliseconds(interval(Core));
        }
    }
    bool core(Clock::time_point now) {
        auto finish=[&](Mode m) {
            level=(!inView&&opt.adaptive)?Level::Background:(m==Mode::Paused||m==Mode::Map)?Level::Paused:m==Mode::Playing?Level::Active:Level::Blocked;
            snap.background=!inView;
            if(m!=Mode::Playing || snap.background) { driveSince={}; snap.driveMinutes=-1; snap.speedKmh=-1; }
            set_mode(m,now); coreStep=0; return true;
        };
        if(!coreStep) {
            ++runs[Core]; int32_t cap=0;
            if(!native_abi(h)||h->query_capability(h->ctx,view("natives"),&cap)!=VISE_OK||!cap) return finish(Mode::Uncertain);
            inView=hooks.inView?hooks.inView()!=0:true;
            int32_t menu=0;
            if(optional_abi(h)&&h->is_menu_open&&h->is_menu_open(h->ctx,&menu)==VISE_OK&&menu) return finish(Mode::ModMenu);
            coreKnown=0; auto bits=hooks.state?hooks.state(&coreKnown):0;
            auto m=state_mode(bits,coreKnown); if(m!=Mode::Playing)return finish(m);
            coreStep=1;
        } else if(hooks.state) {
            uint32_t known=0; auto bits=hooks.state(&known); auto m=state_mode(bits,known);
            if(m!=Mode::Playing) return finish(m);
        }
        while(budget.available()) {
            switch(coreStep) {
                case 1: { auto ped=call(n::PLAYER_PED_ID,{},2); if(!ped)return finish(Mode::Uncertain);
                    probeLo=ped->returns[0]; probeHi=ped->returns[1]; coreStep=2; break; }
                case 2: if(!(coreKnown&vh_state::FADED_OUT)) { auto f=call(n::IS_SCREEN_FADED_OUT,{},1); if(!f)return finish(Mode::Uncertain); if(uint32_t(f->returns[0]))return finish(Mode::Loading); }
                    if(!probeLo&&!probeHi)return finish(Mode::Menu);
                    coreStep=3; break;
                case 3: if(!(coreKnown&vh_state::DEAD)) {auto d=call(n::IS_ENTITY_DEAD,{probeLo,probeHi},1); if(!d)return finish(Mode::Uncertain); if(uint32_t(d->returns[0]))return finish(Mode::Dead);}
                    coreStep=4; break;
                case 4: if(!(coreKnown&vh_state::NOT_READY)) { auto i=call(n::GET_PLAYER_INDEX,{},1); if(!i)return finish(Mode::Uncertain); playerIndex=uint32_t(i->returns[0]); coreStep=5; break; } coreStep=6; break;
                case 5: {auto p=call(n::IS_PLAYER_PLAYING,{playerIndex},1); if(!p)return finish(Mode::Uncertain); if(!uint32_t(p->returns[0]))return finish(Mode::Loading); coreStep=6; break;}
                default: 
                    if(probeLo!=pedLo||probeHi!=pedHi){bool had=pedLo||pedHi; pedLo=probeLo;pedHi=probeHi;if(had){forget_player();schedule(now);}}
                    return finish(Mode::Playing);
            }
        }
        // Normal path with complete host state: allow finalisation without another native.
        if(coreStep==2 && (coreKnown&(vh_state::FADED_OUT|vh_state::DEAD|vh_state::NOT_READY))==(vh_state::FADED_OUT|vh_state::DEAD|vh_state::NOT_READY)) {
            if(!probeLo&&!probeHi)return finish(Mode::Menu);
            if(probeLo!=pedLo||probeHi!=pedHi){bool had=pedLo||pedHi;pedLo=probeLo;pedHi=probeHi;if(had){forget_player();schedule(now);}}
            return finish(Mode::Playing);
        }
        return false;
    }
    bool run(int t, Clock::time_point now) {
        ++runs[t];
        Snapshot before=snap;
        switch(t) {
            case Wanted:{auto w=call(n::GET_PLAYER_WANTED_LEVEL,{pedLo,pedHi},1);snap.wanted=w&&w->returns[0]<=6?int8_t(w->returns[0]):-1;break;}
            case Who:{
                if(whoLo==pedLo&&whoHi==pedHi&&now<whoCheck){++cacheHits;break;}
                snap.character=Character::Other;
                if(auto m=call(n::GET_ENTITY_MODEL,{pedLo,pedHi},1)){
                    switch(m->returns[0]){
                        case 0xfbf1dae41545b75dULL:snap.character=Character::Jason;break;
                        case 0x6b13b6b43f959856ULL:snap.character=Character::Lucia;break;
                        case 0x95460bfdb3907738ULL:snap.character=Character::Mandy;break;
                    }
                    whoLo=pedLo;whoHi=pedHi;whoCheck=now+(snap.character==Character::Other?5s:30s);
                } break;
            }
            case Vehicle: if(!vehicle(now))return false; break;
            case Mission:{int value=hooks.mission(hooks.missionUser); if(value==-2)missionUnavailable=true; snap.mission=int8_t(std::clamp(value,-1,1));break;}
            case Zone:{auto p=call(n::GET_ENTITY_COORDS,{pedLo,pedHi,1},2);snap.zone=p?locationSlot(p->returns[0],snap.zone):"";break;}
            case Money: if(!money_stage())return false;break;
            case Speed:{auto r=call(n::GET_ENTITY_SPEED,{carLo,carHi},1);snap.speedKmh=r?speed_code(r->returns[0]):-1;break;}
            case VehicleType: if(!classify())return false;break;
            case GameClock:
                if(!clockStep){auto r=call(n::GET_CLOCK_HOURS,{},1);clockHour=r&&r->returns[0]<24?int(r->returns[0]):-1;clockStep=1;if(!budget.available())return false;}
                {auto r=call(n::GET_CLOCK_MINUTES,{},1);snap.hourMinute=clockHour>=0&&r&&r->returns[0]<60?int16_t(clockHour*60+r->returns[0]):-1;clockStep=0;}break;
            case Weather:{auto r=call(n::GET_PREV_WEATHER_TYPE_HASH_NAME,{},1);snap.weather=r?weather_code(r->returns[0]):0;break;}
            case Weapon:{auto r=call(n::_GET_PED_CURRENT_HELD_WEAPON,{pedLo,pedHi},1);snap.weapon=!r?0:r->returns[0]==0||r->returns[0]==extra_hash("WEAPON_UNARMED")?2:1;break;}
            case DriveTime:
                if(driveSince==Clock::time_point{})driveSince=now;
                snap.driveMinutes=int32_t(std::chrono::duration_cast<std::chrono::minutes>(now-driveSince).count());break;
        }
        stable[t]=snap==before?uint8_t(std::min(255,stable[t]+1)):0;return true;
    }
    void leave_vehicle() {
        snap.driving=false;snap.vehicle[0]=0;snap.speedKmh=-1;snap.vehicleType=0;snap.driveMinutes=-1;
        carLo=carHi=carModel=0;carDriver=false;vehicleStep=typeStep=0;driveSince={};seatCheck={};
    }
    bool vehicle(Clock::time_point now) {
        while(budget.available()) {
            switch(vehicleStep) {
                case 0: if(!yes(n::IS_PED_IN_ANY_VEHICLE,{pedLo,pedHi,0,0,0})) {leave_vehicle();return true;} vehicleStep=1;break;
                case 1: {
                    auto car=call(n::GET_VEHICLE_PED_IS_USING,{pedLo,pedHi,0},2);
                    if(!car||(!car->returns[0]&&!car->returns[1])){leave_vehicle();return true;}
                    const auto a=car->returns[0],b=car->returns[1];
                    if(a!=carLo||b!=carHi) {leave_vehicle();carLo=a;carHi=b;carModel=0;vehicleStep=2;}
                    else {++cacheHits;vehicleStep=now>=seatCheck?2:3;}break;
                }
                case 2:{auto d=call(n::GET_PED_IN_VEHICLE_SEAT,{carLo,carHi,UINT64_MAX},2);
                    carDriver=d&&d->returns[0]==pedLo&&d->returns[1]==pedHi;
                    seatCheck=now+6s;vehicleStep=3;break;}
                case 3:
                    if((opt.vehicle||opt.vehicleType)&&!carModel) {
                        auto m=call(n::GET_ENTITY_MODEL,{carLo,carHi},1); carModel=m?m->returns[0]:0;
                    }
                    if(opt.vehicle&&carModel&&nameModel!=carModel){
                        nameModel=carModel;carName[0]=0;nameRetry={};
                        if(auto m=memo(carModel)){std::memcpy(carName,m->name,sizeof carName);nameRetry=m->retry;if(carName[0])++cacheHits;}
                    }
                    if(opt.vehicle&&carModel&&!carName[0]&&now>=nameRetry) {
                        if(!budget.available())return false;
                        nameRetry=now+15s;memo(carModel,true)->retry=nameRetry;
                        auto id=call(n::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL,{carModel},1);
                        pendingLabel=id?uint32_t(id->returns[0]):0;
                        if(pendingLabel&&hooks.label){vehicleStep=4;break;}
                    }
                    vehicleStep=5; break;
                case 4: read_name(pendingLabel); if(auto m=memo(carModel,true))std::memcpy(m->name,carName,sizeof carName);pendingLabel=0;vehicleStep=5;break;
                case 5:
                    if(!carModel || !opt.vehicle) carName[0]=0;
                    if(opt.vehicleType&&carModel&&typeModel!=carModel){if(auto m=memo(carModel);m&&m->type){typeModel=carModel;cachedType=m->type;++cacheHits;}}
                    if(opt.vehicleType&&carModel&&typeModel==carModel) snap.vehicleType=cachedType;
                    if(opt.vehicleType&&carModel&&typeModel!=carModel)due[VehicleType]=now;
                    if(opt.speed&&carDriver&&snap.speedKmh<0)due[Speed]=now;
                    if(opt.driveTime&&carDriver&&driveSince==Clock::time_point{}) {driveSince=now;due[DriveTime]=now;}
                    if(!carDriver){snap.speedKmh=-1;snap.driveMinutes=-1;driveSince={};}
                    snap.driving=carDriver;std::memcpy(snap.vehicle,carName,sizeof carName);vehicleStep=0;return true;
            }
        }
        return false;
    }
    uint8_t cachedType=0;
    bool classify() {
        if(!carModel){typeStep=0;return true;}
        // One classification probe per tick, cached per current model; never scan all types at once.
        bool result=false;
        switch(typeStep){
            case 0:result=yes(n::IS_THIS_MODEL_A_CAR,{carModel});break;
            case 1:result=yes(n::IS_THIS_MODEL_A_BIKE,{carModel});break;
            case 2:result=yes(n::IS_THIS_MODEL_A_BOAT,{carModel});break;
            case 3:result=yes(n::IS_THIS_MODEL_A_HELI,{carModel});break;
            case 4:result=yes(n::IS_THIS_MODEL_A_PLANE,{carModel});break;
            case 5:result=yes(n::IS_THIS_MODEL_A_BICYCLE,{carModel});break;
        }
        if(result||typeStep==5){cachedType=result?uint8_t(typeStep+1):7;snap.vehicleType=cachedType;typeModel=carModel;memo(carModel,true)->type=cachedType;typeStep=0;return true;}
        ++typeStep;return false;
    }
    bool money_stage(){
        if(hooks.money){
            for(int i=0;i<2&&budget.available();++i){
                const auto v=hooks.money(moneyAccounts[moneyStep]);moneyParts[moneyStep]=v>=0&&v<=999999999?v:-1;
                if(++moneyStep==4){moneyStep=0;snap.money=0;for(auto n:moneyParts){if(n<0){snap.money=-1;break;}snap.money+=n;}return true;}
            }return false;
        }
        auto safe=[](const std::optional<vise_native_ctx_v1>& c)->int64_t{return c&&c->returns[0]<=999999999ULL?int64_t(c->returns[0]):-1;};
        while(budget.available()){
            switch(moneyStep){
                case 0:moneyParts[0]=safe(call(n::VISE_CASH,{0x96f2de61,0},1));moneyStep=1;break;
                case 1:moneyParts[1]=safe(call(n::VISE_BANK,{0},1));moneyStep=moneyParts[1]>=0?3:2;break;
                case 2:moneyParts[1]=safe(call(n::VISE_CASH,{0x545aa73a,0},1));moneyStep=3;break;
                case 3:moneyParts[2]=safe(call(n::VISE_CASH,{0xa1768710,0},1));moneyStep=0;snap.money=moneyParts[0]<0||moneyParts[1]<0||moneyParts[2]<0?-1:moneyParts[0]+moneyParts[1]+moneyParts[2];return true;
            }
        }return false;
    }
    void read_name(uint32_t hash) {
        if(!hooks.label||!hash)return;
        char buf[256];
        const int len = hash ? hooks.label(hash, buf, int(sizeof buf)) : 0;
        if (len <= 0 || len >= int(sizeof buf)) return;
        sanitize(std::string_view(buf, size_t(len)), carName, 41);
        if (std::strcmp(carName,"null")==0 || std::strcmp(carName,"NULL")==0 || std::strcmp(carName,"not found")==0 || std::strcmp(carName,"NOT FOUND")==0) carName[0]=0;
    }

};
}
