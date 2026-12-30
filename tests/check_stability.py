"""Static checks for the live-log follow-up; no C++ is compiled or executed."""
from pathlib import Path
import re

g=Path("src/game.hpp").read_text()
p=Path("src/plugin.cpp").read_text()
c=Path("src/core.hpp").read_text()
w=Path("src/extras.hpp").read_text()
ini=Path("dist/VicePresence.ini").read_text()

def part(s,a,b):
    i=s.index(a)
    return s[i:s.index(b,i+len(a))]

def joaat(text):
    h=0
    for x in text.lower().encode("ascii"):
        h=(h+x)&0xffffffff
        h=(h+(h<<10))&0xffffffff
        h^=h>>6
    h=(h+(h<<3))&0xffffffff
    h^=h>>11
    return (h+(h<<15))&0xffffffff

families=dict((name,int(code)) for name,code in re.findall(r'\{"([a-z_]+)",([1-5])\}',part(w,"kWeatherFamilies[]","constexpr auto weather_candidates")))
expected=dict((name,code) for code,names in enumerate([
    "sunny clear clear_cool clear_cooln highpressure highpressure_cool highpressure_cooln",
    "clouds overcast overcast_bright scattered_clouds mixed mixed_heavy",
    "rain drizzle shower heavyrain",
    "thunder thunder_storm tropical_storm hurricane",
    "fog veryfoggy misty"],1) for name in names.split())
hashes={}
duplicates=[]
for base,code in families.items():
    for suffix in ("","_sp","_su","_au","_w"):
        name="am_"+base+suffix
        h=joaat(name)
        if h in hashes:duplicates.append((name,h))
        hashes[h]=code
observed={0x8a3bc54c:3,0xa981634b:2,0x73e28c8a:1,0xeb89e1ab:2,0x43f7d610:2}
diag=part(p,"// Raw diagnostics","if (!enabled)")
zone=part(g,"case Zone:{","case Money:")
tick=part(p,"static void VISE_CALL on_tick(","template <class Pred>")
resolve=part(p,"int legacy_mission()","static bool request_addon_name")
checks={
    "all old seasonal families retain their classification": all(families.get(k)==v for k,v in expected.items()),
    "unknown observed shower and four prior observed values mapped": all(hashes.get(k)==v for k,v in observed.items()),
    "all seasonal hashes unique and lookup is sorted and bounded": not duplicates and "unique_weather_hashes()" in w and "std::lower_bound" in w,
    "climate unchanged sampling rate and one native": g.count("call(n::GET_PREV_WEATHER_TYPE_HASH_NAME")==1 and "if(raw!=snap.weatherRaw)" in g,
    "raw mission state corrected, Discord presentation filter retained": "diagnostic_mission_state(raw)" in diag and "rawMission!=lastDiag.mission" in diag and "lastDiag.mission=int8_t(diagnostic_mission_state(raw))" in diag and "if(!mission||s.mission!=1)s.mission=-1" in c,
    "raw mission only with opt-in, privacy guard, filtered title": "if(diagLog)" in diag and "if(filter.mission&&" in diag and "if(current()&&!input.snap.discreet&&input.snap.mode==Mode::Playing)" in diag and 'filter.missionName?"(unconfirmed)":"(disabled)"' in diag,
    "no flow heap scan or mission event subscription": "getFlowState" not in p and "mission_started" not in Path("src/events.hpp").read_text(),
    "legacy read unchanged in scope, failures revalidate and remain unknown": p.count("ReadProcessMemory(")==1 and "missionAddr=0;missionRetry=Clock::now()+30s;" in resolve and "if(b>1)return mission_result(-1" in resolve and "supported_build" in resolve,
    "cinematic transition coalesces existing mission check and respects cooldown": "m==Mode::Playing&&old==Mode::Cutscene&&wants(Mission)" in g and "due[Mission]=std::max(now,missionEarliest)" in g,
    "zone has one native and stage counters only under perf": g.count("call(n::GET_ENTITY_COORDS")==1 and "beforeNative=detailPerf?Clock::now()" in zone and "afterNative=detailPerf?Clock::now()" in zone and "if(detailPerf)zoneTiming.record(" in zone,
    "zone cooldown after task overrun only with protection and real call": "t==Zone&&opt.protection&&budget.calls>bc&&elapsed>=std::chrono::microseconds(opt.budgetUs)" in g and "zoneEarliest=t0+30s" in g and "if(now<zoneEarliest)return true;" in zone,
    "cooldown respected by due scheduling and event wake": "due[Zone]=std::max(due[Zone],zoneEarliest)" in g and "if(t==Zone)due[t]=std::max(due[t],zoneEarliest)" in g and "if(old.protection!=opt.protection)" in g,
    "zone timing carried through existing mailbox, reset at window/config": "ZoneTiming zone;" in p and "omitted,s.sampler.zoneTiming" in tick and p.count("sampler.zoneTiming={};")==2 and "perf zone native_ns=" in p,
    "startup first real tick begins the perf window": tick.index("heartbeat.store")<tick.index("if(!s.firstTickSeen)")<tick.index("s.perf.hist.add") and "if(s.perfOn)s.perfStart=t0;" in tick,
    "startup diagnostic only once on existing worker loop": "else if(!startupWaitLogged&&heartbeat.load(std::memory_order_relaxed)==0&&now-initAt>=30s)" in p and "startupWaitLogged=true" in p and "if(!startupTickLogged)" in p and "startupTickLogged=true" in p,
    "first-tick diagnostic publishes only a timestamp on the game thread": "s.firstTickDelayMs.store(" in tick and "primer tick del host tras" not in tick and "firstTickDelayMs.load(std::memory_order_relaxed)" in p,
    "init errors returned instead of silent success": 'no se encuentra VicePresence.ini junto al ASI")); return VISE_ERR_NOT_FOUND' in p and 'Application ID invalido")); return VISE_ERR_INVALID_ARG' in p and "register_tick fallo" in p,
    "all opt-in extras and diagnostics stay disabled": all(re.search(r"^"+k+r"\s*=\s*0\s*$",ini,re.M) for k in ("bSpeed","bVehicleType","bDriveTime","bGameClock","bWeather","bMissionName","bDynamicActivities","bLog","bPerf")),
}
for name,ok in checks.items():print(("PASS " if ok else "FAIL ")+name)
print(len(expected), "original seasonal families retained;",len(families),"total families;",len(hashes),"generated seasonal hashes")
print(f"{sum(checks.values())}/{len(checks)} static guards")
raise SystemExit(not all(checks.values()))
