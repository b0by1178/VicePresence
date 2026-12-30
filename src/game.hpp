#pragma once
// Game sampling for VicePresence 0.10.5. Runs only on ViceHook's script tick (the thread that
// may call natives). Every query has its own interval, at most two queries run per tick and
// secondary queries wait for the next tick once the per-tick budget is spent.
#include "vicehook.hpp"
#include "locations.hpp"
#include "scheduler.hpp"
#include "extras.hpp"
#include "events.hpp"
#include "mission_names.hpp"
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
inline bool event_abi(const vise_host_api_v1* h) noexcept {
    return h && h->abi_major==1 && h->abi_minor>=3 &&
        h->size>=offsetof(vise_host_api_v1,unsubscribe_event)+sizeof(h->unsubscribe_event) &&
        h->subscribe_event && h->unsubscribe_event;
}


// Natives used by 0.10.5. Names and argument cells as in ViceHook 0.35.0 sdk/inc/natives.h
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
// Optional locomotion predicates: exact SDK 0.35.0 signatures, Entity (2 cells), BOOL (1).
inline constexpr uint64_t IS_PED_SWIMMING = 0xED6A4B3D621CD89CULL;
inline constexpr uint64_t IS_PED_SWIMMING_UNDER_WATER = 0xAC66D0CB3FDB7965ULL;
inline constexpr uint64_t IS_PED_RUNNING = 0xE890D75D3AD79003ULL;
inline constexpr uint64_t IS_PED_SPRINTING = 0xD3F03E97A81BA832ULL;
inline constexpr uint64_t IS_PED_WALKING = 0xD464F8E521B3E7B4ULL;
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

enum Task : uint8_t { Core, Wanted, Who, Vehicle, Mission, Zone, Money, Speed, VehicleType, GameClock, Weather, Weapon, DriveTime, MissionTitle, Movement, TaskCount };
inline constexpr std::array<const char*,TaskCount> taskNames={
    "core","wanted","character","vehicle","mission","zone","money","speed",
    "type","clock","weather","weapon","drivetime","mission_title","movement"};
enum class Level : uint8_t { Active, Paused, Blocked, Background };

struct Hooks {
    ReadState state = nullptr;
    ReadBalance money = nullptr;
    ReadLabel label = nullptr;
    InView inView = nullptr;
    int (*mission)(void*) = nullptr; // -1 unknown, 0 no mission, 1 mission
    void* missionUser = nullptr;
    ReadScripts scripts = nullptr;
    // Optional asynchronous catalogue fallback; never invokes the SDK here.
    bool (*vehicleFallback)(void*,uint64_t,char*,size_t) = nullptr;
    void* vehicleUser=nullptr;
};

// Settings copied out of Config once per change: the tick never touches std::map or strings.
struct Options {
    bool enabled = true, privacy = false, character = true, wanted = true, mission = true, zone = true, vehicle = true, money = false;
    bool adaptive = true, protection = true, autoPrivacy = false, zoneDiagnostics = false;
    bool speed = false, vehicleType = false, driveTime = false, gameClock = false, weather = false, weapon = false, missionName = false, dynamicActivity = false;
    // Last task index is derived only when the configuration changes.
    // With every extra off, the scheduler never visits any extra task.
    int task_end() const {
        if(dynamicActivity)return Movement+1;
        if(missionName&&mission)return MissionTitle+1;
        if(driveTime)return DriveTime+1;
        if(weapon)return Weapon+1;
        if(weather)return Weather+1;
        if(gameClock)return GameClock+1;
        if(vehicleType)return VehicleType+1;
        if(speed)return Speed+1;
        return Money+1;
    }
    int budgetUs = 500;
    int interval[TaskCount] = {1000, 2000, 3000, 3000, 5000, 10000, 30000, 3000, 3000, 30000, 30000, 5000, 15000, 30000, 5000};
    void profile(int mode){
        // Ultra light matches 0.8.0 (no more calls by default). Balanced and Detailed are explicit opt-ins.
        if(mode==0)return;
        for(int t=0;t<MissionTitle;++t){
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
        o.zone = c.flag("show.bZone");o.zoneDiagnostics=o.zone&&c.flag("diagnostics.bLog",false); o.vehicle = c.flag("show.bVehicle"); o.money = c.flag("show.bMoney", false);
        o.adaptive = c.flag("performance.bAdaptiveSampling");
        o.protection = c.flag("performance.bAdaptiveProtection");
        o.autoPrivacy = c.flag("general.bAutoPrivacy",false);
        o.speed = c.flag("extras.bSpeed",false); o.vehicleType = c.flag("extras.bVehicleType",false);
        o.driveTime = c.flag("extras.bDriveTime",false); const bool environment=c.integer("custom.iTextStyle",0,0,3)==2||c.flag("extras.bEnvironmentAllFormats",false);
        o.gameClock = environment&&c.flag("extras.bGameClock",false);
        o.weather = environment&&c.flag("extras.bWeather",false); o.weapon = c.flag("extras.bWeapon",false);
        o.missionName = o.mission && c.flag("extras.bMissionName",false);
        o.dynamicActivity=c.flag("extras.bDynamicActivities",false);
        o.budgetUs = c.budget_us();
        static constexpr const char* keys[Money+1] = {"performance.iStateIntervalMs", "performance.iWantedIntervalMs", "performance.iCharacterIntervalMs",
            "performance.iVehicleIntervalMs", "performance.iMissionIntervalMs", "performance.iZoneIntervalMs", "performance.iMoneyIntervalMs"};
        for (int t = 0; t <= Money; ++t) o.interval[t] = c.integer(keys[t], o.interval[t], t == Core ? 250 : 500, 300000);
        if(applyProfile)o.profile(c.integer("performance.iProfile",0,0,2));
        return o;
    }
};

// Game-thread gate: sampling runs only with the activity enabled and, unless the user opted out,
// only while Discord is connected. The menu keeps working either way (it is outside this gate).
inline bool should_sample(bool enabled, bool discordUp, bool suspendWhenDown) { return enabled && (discordUp || !suspendWhenDown); }

// Plain data, copied to the existing report mailbox only when diagnostics run.
struct ZoneTiming {
    uint64_t nativeNs=0,nativeMaxNs=0,resolveNs=0,resolveMaxNs=0,reads=0,cooldowns=0;
    std::array<uint64_t,size_t(GeoPath::Count)> paths{};
    GeoTrace peak{};
    void record(uint64_t native,uint64_t resolve,GeoTrace trace={}) noexcept {
        ++paths[size_t(trace.path)];
        if(resolve>resolveMaxNs)peak=trace;
        nativeNs+=native;nativeMaxNs=std::max(nativeMaxNs,native);
        resolveNs+=resolve;resolveMaxNs=std::max(resolveMaxNs,resolve);++reads;
    }
};
struct MissionTitleTiming {
    uint64_t sdkNs=0,sdkMaxNs=0,matchNs=0,matchMaxNs=0,reads=0,slow=0,invalid=0,baselines=0,confirmed=0;
    uint64_t noBaseline=0;
    std::array<uint64_t,size_t(MissionMatch::Count)> outcomes{};
    void record(uint64_t sdk,uint64_t match,bool wasSlow,bool bad,bool baseline,bool named,MissionMatch outcome=MissionMatch::None) noexcept {
        ++outcomes[size_t(outcome)];
        sdkNs+=sdk;sdkMaxNs=std::max(sdkMaxNs,sdk);matchNs+=match;matchMaxNs=std::max(matchMaxNs,match);
        ++reads;if(wasSlow)++slow;if(bad)++invalid;if(baseline)++baselines;if(named)++confirmed;
    }
};
struct Sampler {
    const vise_host_api_v1* h = nullptr;
    Hooks hooks;
    Options opt;
    Snapshot snap;
    LocationCache geoCache;
    MissionNames missionNames;
    Clock::time_point missionTitleEarliest{}, missionEarliest{}, typeEarliest{}, zoneEarliest{};
    Level level = Level::Blocked;
    bool inView = true;
    // Plain-data cache and resumable stages. Never allocate in the sampling path.
    uint64_t pedLo=0,pedHi=0,whoLo=0,whoHi=0,carLo=0,carHi=0,nameModel=0,carModel=0;
    bool carDriver=false, missionUnavailable=false;
    bool missionAwaitingFlag=false;
    uint8_t missionTitleFailures=0;
    bool motionOnFoot=false; // true only after a successful existing vehicle-presence probe
    uint8_t motionPreferred=0,motionStep=0;
    Clock::time_point motionEarliest{};
    char carName[48]{};
    struct ModelMemo {uint64_t key=0;char name[48]{};uint8_t type=0;Clock::time_point retry{};};
    // 16 four-way sets: bounded 4 probes, persistent for a plugin session.
    std::array<std::array<ModelMemo,4>,16> models{};
    std::array<uint8_t,16> modelCursor{};
    ModelMemo* memo(uint64_t key,bool create=false){
        if(!key)return nullptr;
        const size_t set=size_t((key^(key>>32)^(key>>16))&15);
        auto& entries=models[set];
        for(auto& m:entries)if(m.key==key)return &m;
        if(!create)return nullptr;
        for(auto& m:entries)if(!m.key){m.key=key;return &m;}
        auto& m=entries[modelCursor[set]++&3];m={};m.key=key;return &m;
    }
    uint32_t observedEvents=0;
    Clock::time_point whoCheck{}, seatCheck{}, nameRetry{}, due[TaskCount]{}, nextDue{}, driveSince{};
    uint8_t stable[TaskCount]{};
    uint8_t coreStep=0, vehicleStep=0, moneyStep=0, clockStep=0, typeStep=0;
    uint64_t probeLo=0,probeHi=0; uint32_t coreKnown=0, playerIndex=0;
    uint64_t typeModel=0; uint32_t pendingLabel=0; int clockHour=-1;
    int64_t moneyParts[4]{-1,-1,-1,-1};
    TickBudget budget; Protection protection;
    uint64_t natives=0,deferred=0,spread=0,cacheHits=0;
#ifdef VP_TEST_COUNTERS
    uint64_t runs[TaskCount]{}; // test-only scheduler instrumentation
#endif
    uint64_t idleTicks=0, activeTicks=0;
    std::array<uint64_t,TaskCount> taskNs{}, taskCalls{}, taskMaxNs{};
    ZoneTiming zoneTiming;
    MissionTitleTiming missionTiming;
    bool detailPerf=false;
    int taskEnd=Money+1;
    std::optional<vise_native_ctx_v1> call(uint64_t hash, std::initializer_list<uint64_t> args, size_t count) {
        ++budget.calls;
        if(detailPerf)++natives;
        vise_native_ctx_v1 c{}; c.size = sizeof(c); c.arg_count = uint32_t(args.size()); std::copy(args.begin(), args.end(), c.args);
        if (h->invoke_native(h->ctx, hash, &c) != VISE_OK || c.return_count < count || c.return_count > VISE_NATIVE_MAX_RETURNS) return {};
        return c;
    }
    bool yes(uint64_t hash, std::initializer_list<uint64_t> args) { auto r = call(hash, args, 1); return r && uint32_t(r->returns[0]) == 1; }

    void configure(const Config& c, Clock::time_point now) {
        configure(Options::from(c),c.flag("diagnostics.bPerf",false),now);
    }
    void configure(Options options,bool detailed,Clock::time_point now){
        const Options old=opt; opt=options; detailPerf=detailed; taskEnd=opt.task_end();
        if (!wants(Wanted)) snap.wanted=-1;
        if (!wants(Who)) { snap.character=Character::Other; whoLo=whoHi=0; }
        if (!wants(Mission)) snap.mission=-1;
        if(!opt.missionName||!opt.mission||!opt.enabled||opt.privacy||!hooks.scripts){missionNames.reset();snap.missionTitle=nullptr;missionAwaitingFlag=false;}
        if (!wants(Zone)) { snap.zone=""; geoCache.clear(); zoneEarliest={}; }
        snap.zoneReason=opt.zoneDiagnostics&&geoCache.valid?geoCache.match.reason:GeoReason::Unknown;
        if (!wants(Money)) snap.money=-1;
        if (!opt.vehicle) { snap.vehicle[0]=0; carName[0]=0; nameModel=0; }
        if (!opt.speed) snap.speedKmh=-1;
        if (!opt.vehicleType) { snap.vehicleType=0; typeModel=0; typeStep=0; }
        if (!opt.gameClock) { snap.hourMinute=-1; clockStep=0; }
        if (!opt.weather) {snap.weather=0;snap.weatherRaw=0;}
        if (!opt.weapon) snap.weapon=0;
        if (!opt.driveTime) { driveSince={}; snap.driveMinutes=-1; }
        if(old.dynamicActivity!=opt.dynamicActivity){
            motionOnFoot=false;clear_movement();motionEarliest={};
            if(opt.dynamicActivity)vehicleStep=0;
        }
        if(old.protection!=opt.protection){
            protection={};zoneEarliest={};
            if(wants(Zone))due[Zone]=now;
        }
        if (old.enabled!=opt.enabled || old.privacy!=opt.privacy || old.autoPrivacy!=opt.autoPrivacy || old.adaptive!=opt.adaptive || due[Core]==Clock::time_point{}) {
            if(old.enabled!=opt.enabled||old.privacy!=opt.privacy){forget_player();snap.mode=Mode::Uncertain;}
            if(old.adaptive!=opt.adaptive)for(auto& value:stable)value=0;
            schedule(now);return;
        }
        const bool changed[TaskCount]={false,old.wanted!=opt.wanted,old.character!=opt.character,
            old.vehicle!=opt.vehicle || old.vehicleType!=opt.vehicleType,old.mission!=opt.mission,old.zone!=opt.zone,old.money!=opt.money,
            old.speed!=opt.speed,old.vehicleType!=opt.vehicleType,old.gameClock!=opt.gameClock,old.weather!=opt.weather,old.weapon!=opt.weapon,old.driveTime!=opt.driveTime,old.missionName!=opt.missionName||old.mission!=opt.mission,old.dynamicActivity!=opt.dynamicActivity};
        if (changed[Vehicle]) { vehicleStep=0; nameRetry={}; }
        for(int t=0;t<TaskCount;++t) if(changed[t] || old.interval[t]!=opt.interval[t]) { due[t]=now+std::chrono::milliseconds(120*t); stable[t]=0; }
        if(opt.dynamicActivity&&!old.dynamicActivity)due[Vehicle]=now;
        recalc();
    }
    void forget_player() {
        geoCache.clear();
        missionNames.reset();missionAwaitingFlag=false;
        motionOnFoot=false;clear_movement();
        whoLo=whoHi=carLo=carHi=nameModel=carModel=typeModel=0;
        carDriver=false; carName[0]=0; whoCheck=seatCheck=nameRetry=driveSince={};
        vehicleStep=moneyStep=clockStep=typeStep=0;
        const auto mode=snap.mode; const bool bg=snap.background; snap={}; snap.mode=mode; snap.background=bg;
        for(auto& s:stable) s=0;
    }
    void schedule(Clock::time_point now) {
        if(opt.dynamicActivity)motionStep=0;
        coreStep=vehicleStep=moneyStep=clockStep=typeStep=0;
        due[Core]=now; nextDue=now;
        for(int t=1;t<TaskCount;++t) due[t]=now+std::chrono::milliseconds(120*t);
        due[Zone]=std::max(due[Zone],zoneEarliest);
    }
    // Host events are hints, not a second source of truth. Recheck through the
    // existing scheduler; never call a native, parse JSON or emit IPC here.
    void on_events(uint32_t flags,Clock::time_point now) {
        observedEvents|=flags;
        if(!opt.enabled||opt.privacy)return;
        auto wake=[&](Task t){due[t]=std::min(due[t],now);stable[t]=0;};
        if(flags&EventPlayer){
            coreStep=0;wake(Core);
            if(opt.dynamicActivity)set_motion_foot(false,now);
            vehicleStep=0;wake(Vehicle);
            whoCheck={};if(wants(Who))wake(Who);
            if(wants(Mission)){wake(Mission);due[Mission]=std::max(due[Mission],missionEarliest);}
            if(wants(Zone)){wake(Zone);due[Zone]=std::max(due[Zone],zoneEarliest);}
            if(wants(Wanted))wake(Wanted);
        }
        if(flags&EventVehicle){if(opt.dynamicActivity)set_motion_foot(false,now);vehicleStep=0;wake(Vehicle);}
        if((flags&EventWanted)&&wants(Wanted))wake(Wanted);
        
        recalc();
    }
    void recalc() {
        nextDue=due[Core];
        if(secondary_allowed()) for(int t=1;t<taskEnd;++t) if(wants(t)) nextDue=std::min(nextDue,due[t]);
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
            case Movement: return opt.dynamicActivity&&motion_context();
            case MissionTitle: return opt.missionName&&wants(Mission)&&hooks.scripts&&snap.mission>=0&&!missionAwaitingFlag&&(snap.mission==0||missionNames.haveBaseline)&&!snap.background&&!(opt.protection&&protection.tier==2);
            default: return false;
        }
    }
    int interval(int t) const {
        if(t==Movement){
            // Never accelerate the optional probes in faster profiles; relax idle
            // exploration and defer under moderate protection.
            const int ms=snap.motion==Motion::Exploring?8000:opt.interval[Movement];
            return ms*(opt.protection&&protection.tier?2:1);
        }
        if(t==MissionTitle){
            const int ms=snap.mission==0?60000:opt.interval[MissionTitle]; // half as many free-roam scans
            return ms*(opt.protection&&protection.tier?2:1);
        }
        int ms = opt.interval[t];
        if(t>=Speed && opt.protection && protection.tier) ms*=protection.tier==2?4:2;
        if (!opt.adaptive) return ms;
        if (t == Core) return level == Level::Background ? ms * 5 : level == Level::Paused ? ms * 2 : ms;
        // Player idle: a value unchanged three reads in a row is read half as often.
        if ((t == Vehicle || t == Zone || t == Money || t == Mission) && stable[t] >= 3) ms *= 2;
        // Only relax periodic checks after observing a real event in this class.
        // Even if a host stops delivering events the bounded poll repairs state.
        if(stable[t]>=3) {
            const uint32_t hint=t==Wanted?EventWanted:t==Vehicle?EventVehicle:0u;
            if(observedEvents&hint)ms=std::max(ms,std::min(ms*2,t==Vehicle?12000:6000));
        }
        return ms;
    }
    bool secondary_allowed() const {
        return snap.mode == Mode::Playing && !opt.privacy && !(opt.autoPrivacy && snap.background) && (level == Level::Active || !opt.adaptive) && (pedLo || pedHi);
    }
    // Idle path: a deadline check, no copying, scanning or native calls.
    bool tick(Clock::time_point t0) {
        if(!opt.enabled || !h || opt.privacy) return false;
        if(t0<nextDue) { if(detailPerf)++idleTicks; return false; }
        if(detailPerf)++activeTicks;
        const Snapshot before=snap;
        budget={t0,opt.budgetUs,0};
        int ran=0; bool slow=false;
        auto execute=[&](int t) {
            const bool measureTask=detailPerf||(t==Zone&&opt.protection);
            auto start=measureTask?Clock::now():Clock::time_point{}; const int bc=budget.calls;
            bool complete=t==Core?core(t0):run(t,t0);
            if(measureTask) {
                const auto elapsed=Clock::now()-start;
                if(detailPerf){const auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()); taskNs[t]+=ns; taskMaxNs[t]=std::max(taskMaxNs[t],ns); taskCalls[t]+=uint64_t(budget.calls-bc);}
                if(t==Zone&&opt.protection&&budget.calls>bc&&elapsed>=std::chrono::microseconds(opt.budgetUs)){
                    zoneEarliest=t0+30s;
                    if(detailPerf)++zoneTiming.cooldowns;
                }
            }
            ++ran;
            if(complete) {
                due[t]=t0+std::chrono::milliseconds(interval(t));
                if(t==MissionTitle)due[t]=std::max(due[t],missionTitleEarliest);
                if(t==Mission)due[t]=std::max(due[t],missionEarliest);
                if(t==Zone)due[t]=std::max(due[t],zoneEarliest);
                if(t==VehicleType)due[t]=std::max(due[t],typeEarliest);
                if(t==Movement)due[t]=std::max(due[t],motionEarliest);
            }
            else { due[t]=t==VehicleType?std::max(t0,typeEarliest):t0; if(detailPerf)++spread; }
            return complete;
        };
        if(t0>=due[Core] && budget.available()) {
            if(!execute(Core)) { recalc(); if(opt.protection && Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs)) protection.observe(true,t0); return snap!=before; }
        }
        if(secondary_allowed()) {
            uint32_t visited=0;
            while(ran<2 && budget.available()) {
                int next=-1;
                for(int t=1;t<taskEnd;++t) if(!(visited&(1u<<t)) && wants(t)&&due[t]<=t0 &&
                    (t!=MissionTitle||(!ran&&!budget.calls)) &&
                    (next<0 || due[t]<due[next])) next=t;
                if(next<0) break;
                visited|=1u<<next;
                if(next==MissionTitle&&Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs/4)){
                    due[MissionTitle]=t0+250ms;continue; // yield without spinning every tick
                }
                if(!execute(next)||next==MissionTitle) break; // scriptList has an isolated budgeted tick
            }
        }
        slow=(opt.protection||detailPerf)&&Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs);
        if(detailPerf&&(slow || ran>=2 || budget.calls>=2)&&secondary_allowed())
            for(int t=1;t<taskEnd;++t) if(wants(t)&&due[t]<=t0) ++(slow?deferred:spread);
        if(opt.protection){
            const auto previousTier=protection.tier;
            protection.observe(slow,t0);
            if(protection.tier==2){
                snap.weapon=0;snap.vehicleType=0;typeModel=0;
                if(opt.missionName&&(previousTier!=2||snap.missionTitle||missionNames.haveBaseline||missionNames.inMission)){snap.missionTitle=nullptr;missionNames.reset();}
            }
        }
        if(opt.dynamicActivity&&!motion_context()&&(snap.motion!=Motion::None||motionStep))clear_movement();
        recalc(); return snap!=before;
    }
    void set_mode(Mode m, Clock::time_point now) {
        const auto old = snap.mode;
        if (m == old) return;
        snap.mode = m;
        if(opt.missionName){
            if(m!=Mode::Playing){
                snap.missionTitle=nullptr;missionAwaitingFlag=false;
                if(m==Mode::Cutscene&&old==Mode::Playing)missionNames.suspend_cinematic(now);
                else missionNames.reset();
            }else if(old==Mode::Cutscene){
                missionNames.resume_cinematic(now);
                missionAwaitingFlag=true; // the cheap mission flag must be read before scriptList
            }
        }
        if(m==Mode::Loading || m==Mode::Menu){models={};modelCursor={};}
        // Back from a load, a death or a switch: the save, ped or vehicle may differ.
        if (m == Mode::Playing && (old == Mode::Loading || old == Mode::Dead || old == Mode::Switching || old == Mode::Menu || old == Mode::Uncertain)) {
            forget_player(); schedule(now); due[Core] = now + std::chrono::milliseconds(interval(Core));
        }
        // A cinematic can begin or end a mission. Refresh the existing cheap
        // flag when gameplay resumes; honor the existing failure/slow cooldown.
        if(m==Mode::Playing&&old==Mode::Cutscene&&wants(Mission)){
            stable[Mission]=0;due[Mission]=std::max(now,missionEarliest);
        }
    }
    bool core(Clock::time_point now) {
        auto finish=[&](Mode m) {
            const bool wasActive=opt.dynamicActivity&&snap.mode==Mode::Playing&&!snap.background;
            level=(!inView&&opt.adaptive)?Level::Background:(m==Mode::Paused||m==Mode::Map)?Level::Paused:m==Mode::Playing?Level::Active:Level::Blocked;
            snap.background=!inView;
            if(opt.dynamicActivity){
                if(m!=Mode::Playing||snap.background)set_motion_foot(false,now);
                else if(!wasActive){vehicleStep=0;due[Vehicle]=now;}
            }
            if(snap.background&&opt.missionName){snap.missionTitle=nullptr;missionNames.reset();}
            if(m!=Mode::Playing || snap.background) { driveSince={}; snap.driveMinutes=-1; snap.speedKmh=-1; }
            set_mode(m,now); coreStep=0; return true;
        };
        if(!coreStep) {
#ifdef VP_TEST_COUNTERS
            ++runs[Core];
#endif
            int32_t cap=0;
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
#ifdef VP_TEST_COUNTERS
        ++runs[t];
#endif
        // Adaptive polling tracks only fields the current task can change.
        // Vehicle is multi-field (including optional motion) and keeps the full
        // comparison. Scalar tasks don't copy the entire snapshot; diagnostic
        // location metadata does not affect the stable polling interval.
        std::optional<Snapshot> vehicleBefore;
        int64_t previousValue=0;
        const char* previousLabel=nullptr;
        if(opt.adaptive) switch(t){
            case Wanted: previousValue=snap.wanted;break;
            case Mission: previousValue=snap.mission;previousLabel=snap.missionTitle;break;
            case Zone: previousLabel=snap.zone;break;
            case Money: previousValue=snap.money;break;
            case Vehicle: vehicleBefore.emplace(snap);break;
        }
        bool zoneStill=false;
        switch(t) {
            case Wanted:{auto w=call(n::GET_PLAYER_WANTED_LEVEL,{pedLo,pedHi},1);snap.wanted=w&&w->returns[0]<=6?int8_t(w->returns[0]):-1;break;}
            case Who:{
                if(whoLo==pedLo&&whoHi==pedHi&&now<whoCheck){if(detailPerf)++cacheHits;break;}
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
            case Movement: if(!movement(now))return false;break;
            case Mission:{
                if(now<missionEarliest)break;
                ++budget.calls;const auto start=Clock::now();
                int value=hooks.mission(hooks.missionUser);
                if(Clock::now()-start>=std::chrono::microseconds(opt.budgetUs))missionEarliest=now+60s;
                else if(value<0&&value!=-2)missionEarliest=now+30s;
                if(value==-2)missionUnavailable=true;
                const auto previous=snap.mission;
                snap.mission=int8_t(std::clamp(value,-1,1));
                if(opt.missionName&&(previous!=snap.mission||missionAwaitingFlag)){
                    snap.missionTitle=nullptr;missionNames.state(snap.mission,now);
                    if(detailPerf&&snap.mission==1&&!missionNames.haveBaseline)++missionTiming.noBaseline;
                    if(previous!=snap.mission||snap.mission==1||!missionNames.haveBaseline)
                        due[MissionTitle]=std::max(now,missionTitleEarliest);
                }
                missionAwaitingFlag=false;
                break;}
            case MissionTitle:{
                // One bounded read; no flow enumeration, statics, native hooks or allocations.
                if(now<missionTitleEarliest)break;
                uint32_t ids[MissionNames::capacity],hashes[MissionNames::capacity];
                ++budget.calls;
                const auto start=Clock::now();
                const int count=hooks.scripts(ids,hashes,MissionNames::capacity);
                const auto sdkEnd=Clock::now();
                const bool slow=sdkEnd-start>=std::chrono::microseconds(opt.budgetUs);
                const bool invalid=count<=0||count>MissionNames::capacity;
                MissionMatch outcome=MissionMatch::None;
                if(slow||invalid){
                    // No immediate retry or processing of expensive/incomplete data.
                    // Retain a valid in-mission reference for a later bounded retry.
                    missionTitleFailures=uint8_t(std::min(3,int(missionTitleFailures)+1));
                    missionTitleEarliest=now+std::chrono::seconds(60*(1<<(missionTitleFailures-1)));
                    if(snap.mission==0)missionNames.reset();
                    snap.missionTitle=nullptr;
                }else{
                    missionTitleFailures=0;missionTitleEarliest=now+5s;
                    snap.missionTitle=missionNames.observe(hashes,count,snap.mission,now,detailPerf?&outcome:nullptr);
                }
                if(detailPerf)missionTiming.record(
                    uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(sdkEnd-start).count()),
                    uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-sdkEnd).count()),
                    slow,invalid,!slow&&!invalid&&snap.mission==0,snap.missionTitle!=nullptr,outcome);
                break;}
            case Zone:{
                if(now<zoneEarliest)return true;
                const auto beforeNative=detailPerf?Clock::now():Clock::time_point{};
                auto p=call(n::GET_ENTITY_COORDS,{pedLo,pedHi,1},2);
                const auto afterNative=detailPerf?Clock::now():Clock::time_point{};
                GeoTrace trace;
                if(!p){geoCache.clear();snap.zone="";snap.zoneReason=GeoReason::Unknown;}
                else {
                    float x,y;unpack_location(p->returns[0],x,y);
                    bool hit=false;snap.zone=geoCache.resolve(x,y,detailPerf?&hit:nullptr,opt.adaptive?&zoneStill:nullptr,detailPerf?&trace:nullptr);
                    if(geoCache.held)zoneStill=false; // do not lengthen a pending boundary check
                    if(opt.zoneDiagnostics)snap.zoneReason=geoCache.match.reason;
                    if(detailPerf&&hit)++cacheHits;
                }
                if(detailPerf)zoneTiming.record(
                    uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(afterNative-beforeNative).count()),
                    uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-afterNative).count()),trace);
                break;
            }
            case Money: if(!money_stage())return false;break;
            case Speed:{auto r=call(n::GET_ENTITY_SPEED,{carLo,carHi},1);snap.speedKmh=r?speed_code(r->returns[0]):-1;break;}
            case VehicleType:{
                if(now<typeEarliest)break;
                const auto start=Clock::now();const bool done=classify();
                if(Clock::now()-start>=std::chrono::microseconds(opt.budgetUs)){typeEarliest=now+30s;snap.vehicleType=0;typeModel=0;typeStep=0;return true;}
                if(!done)return false;
                break;}
            case GameClock:
                if(!clockStep){auto r=call(n::GET_CLOCK_HOURS,{},1);clockHour=r&&r->returns[0]<24?int(r->returns[0]):-1;clockStep=1;if(!budget.available())return false;}
                {auto r=call(n::GET_CLOCK_MINUTES,{},1);snap.hourMinute=clockHour>=0&&r&&r->returns[0]<60?int16_t(clockHour*60+r->returns[0]):-1;clockStep=0;}break;
            case Weather:{
                auto r=call(n::GET_PREV_WEATHER_TYPE_HASH_NAME,{},1);
                const uint64_t raw=r?r->returns[0]:0;
                if(raw!=snap.weatherRaw){snap.weatherRaw=raw;snap.weather=weather_code(raw);}
                break;}
            case Weapon:{auto r=call(n::_GET_PED_CURRENT_HELD_WEAPON,{pedLo,pedHi},1);snap.weapon=!r?0:r->returns[0]==0||r->returns[0]==extra_hash("WEAPON_UNARMED")?2:1;break;}
            case DriveTime:
                if(driveSince==Clock::time_point{})driveSince=now;
                snap.driveMinutes=int32_t(std::chrono::duration_cast<std::chrono::minutes>(now-driveSince).count());break;
        }
        if(opt.adaptive){
            auto track=[&](bool same){stable[t]=same?uint8_t(std::min(255,stable[t]+1)):0;};
            switch(t){
                case Wanted: track(snap.wanted==previousValue);break;
                case Mission: track(snap.mission==previousValue&&snap.missionTitle==previousLabel);break;
                case Zone: track(zoneStill&&snap.zone==previousLabel);break;
                case Money: track(snap.money==previousValue);break;
                case Vehicle: track(snap==*vehicleBefore);break;
            }
        }
        return true;
    }
    bool motion_context() const {
        return motionOnFoot&&!snap.background&&snap.mode==Mode::Playing&&
            !(opt.wanted&&snap.wanted>0)&&!(opt.mission&&snap.mission==1)&&
            !(opt.protection&&protection.tier==2);
    }
    void clear_movement() {
        snap.motion=Motion::None;motionPreferred=motionStep=0;
    }
    void set_motion_foot(bool onFoot,Clock::time_point now) {
        if(motionOnFoot==onFoot)return;
        motionOnFoot=onFoot;clear_movement();
        if(onFoot)due[Movement]=std::max(now,motionEarliest);
    }
    bool movement(Clock::time_point now) {
        // Only reached by the existing two-slot cooperative scheduler; one
        // native per execution, even when the previous motion has changed.
        if(!opt.dynamicActivity||!motion_context()||now<motionEarliest)return true;
        const uint8_t probe=uint8_t((motionPreferred+motionStep)%5);
        static constexpr Motion result[]={Motion::Swimming,Motion::Swimming,Motion::Running,Motion::Running,Motion::Walking};
        const auto start=Clock::now();
        std::optional<vise_native_ctx_v1> r;
        switch(probe){
            case 0:r=call(n::IS_PED_SWIMMING,{pedLo,pedHi},1);break;
            case 1:r=call(n::IS_PED_SWIMMING_UNDER_WATER,{pedLo,pedHi},1);break;
            case 2:r=call(n::IS_PED_RUNNING,{pedLo,pedHi},1);break;
            case 3:r=call(n::IS_PED_SPRINTING,{pedLo,pedHi},1);break;
            case 4:r=call(n::IS_PED_WALKING,{pedLo,pedHi},1);break;
        }
        if(!r||uint32_t(r->returns[0])>1||Clock::now()-start>=std::chrono::microseconds(opt.budgetUs)){
            clear_movement();motionEarliest=now+30s;return true;
        }
        if(uint32_t(r->returns[0])==1){
            snap.motion=result[probe];motionPreferred=probe;motionStep=0;return true;
        }
        if(++motionStep==5){
            snap.motion=Motion::Exploring;motionPreferred=motionStep=0;return true;
        }
        return false;
    }
    void leave_vehicle() {
        snap.driving=false;snap.vehicle[0]=0;snap.speedKmh=-1;snap.vehicleType=0;snap.driveMinutes=-1;
        carLo=carHi=carModel=nameModel=typeModel=0;carName[0]=0;carDriver=false;vehicleStep=typeStep=0;driveSince={};seatCheck={};
    }
    bool vehicle(Clock::time_point now) {
        const bool typeAllowed=opt.vehicleType&&!(opt.protection&&protection.tier==2);
        while(budget.available()) {
            switch(vehicleStep) {
                case 0:{
                    auto inCar=call(n::IS_PED_IN_ANY_VEHICLE,{pedLo,pedHi,0,0,0},1);
                    if(opt.dynamicActivity)set_motion_foot(inCar&&uint32_t(inCar->returns[0])==0&&!snap.background,now);
                    if(!inCar||uint32_t(inCar->returns[0])!=1){leave_vehicle();return true;}
                    vehicleStep=1;break;
                }
                case 1: {
                    auto car=call(n::GET_VEHICLE_PED_IS_USING,{pedLo,pedHi,0},2);
                    if(!car||(!car->returns[0]&&!car->returns[1])){leave_vehicle();return true;}
                    const auto a=car->returns[0],b=car->returns[1];
                    if(a!=carLo||b!=carHi) {leave_vehicle();carLo=a;carHi=b;carModel=0;vehicleStep=2;}
                    else {if(detailPerf)++cacheHits;vehicleStep=now>=seatCheck?2:3;}break;
                }
                case 2:{auto d=call(n::GET_PED_IN_VEHICLE_SEAT,{carLo,carHi,UINT64_MAX},2);
                    carDriver=d&&d->returns[0]==pedLo&&d->returns[1]==pedHi;
                    seatCheck=now+6s;vehicleStep=3;break;}
                case 3:
                    if(((opt.vehicle&&(hooks.label||hooks.vehicleFallback))||typeAllowed)&&!carModel) {
                        auto m=call(n::GET_ENTITY_MODEL,{carLo,carHi},1); carModel=m?m->returns[0]:0;
                    }
                    if(opt.vehicle&&carModel&&nameModel!=carModel){
                        nameModel=carModel;carName[0]=0;nameRetry={};
                        if(auto m=memo(carModel)){std::memcpy(carName,m->name,sizeof carName);nameRetry=m->retry;if(detailPerf&&carName[0])++cacheHits;}
                    }
                    if(opt.vehicle&&carModel&&!carName[0]&&hooks.label&&now>=nameRetry) {
                        if(!budget.available())return false;
                        nameRetry=now+15s;memo(carModel,true)->retry=nameRetry;
                        auto id=call(n::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL,{carModel},1);
                        pendingLabel=id?uint32_t(id->returns[0]):0;
                        if(pendingLabel){vehicleStep=4;break;}
                    }
                    vehicleStep=5; break;
                case 4: read_name(pendingLabel); if(auto m=memo(carModel,true))std::memcpy(m->name,carName,sizeof carName);pendingLabel=0;vehicleStep=5;break;
                case 5:
                    if(!carModel || !opt.vehicle) carName[0]=0;
                    else if(!carName[0]&&hooks.vehicleFallback) {
                        hooks.vehicleFallback(hooks.vehicleUser,carModel,carName,sizeof carName);
                        if(carName[0])std::memcpy(memo(carModel,true)->name,carName,sizeof carName);
                    }
                    if(typeAllowed&&carModel&&typeModel!=carModel){if(auto m=memo(carModel);m&&m->type){typeModel=carModel;cachedType=m->type;if(detailPerf)++cacheHits;}}
                    if(typeAllowed&&carModel&&typeModel==carModel) snap.vehicleType=cachedType;
                    if(typeAllowed&&carModel&&typeModel!=carModel)due[VehicleType]=now;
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
                ++budget.calls;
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
        ++budget.calls;
        const int len = hooks.label(hash, buf, int(sizeof buf));
        if (len <= 0 || len >= int(sizeof buf)) return;
        sanitize_vehicle_name(std::string_view(buf,size_t(len)),carName);
    }

};
}
