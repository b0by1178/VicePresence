"""Static audit regression guards. No C++ build, plugin load or runtime benchmarks."""
from pathlib import Path
import re
import hashlib

p=Path("src/plugin.cpp").read_text()
g=Path("src/game.hpp").read_text()
d=Path("src/diag.hpp").read_text()
ini=Path("dist/VicePresence.ini").read_text()
def part(t,a,b):
    at=t.index(a)
    return t[at:t.index(b,at+len(a))]
save=part(p,"bool save(","void publish(")
publish=part(p,"void publish(","static int read_mission")
tick=part(p,"static void VISE_CALL on_tick(","template <class Pred>")
refresh=part(p,"void refresh_weather(","static void VISE_CALL on_tick")
worker=part(p,"void run_session(","static State* state")
send=part(worker,"auto n = nonce(); auto body=command(pid, desired, n).dump()","last = std::move(desired)")
vehicle=part(g,"bool vehicle(","uint8_t cachedType")
mission=part(g,"case Mission:{","case MissionTitle:{")
# The uncompiled draft has no binaries. A release project may carry only the
# exact ASI recorded in the release manifest; reject stale DLL/EXE/object files.
binary_paths={x.as_posix() for x in Path(".").rglob("*") if x.is_file() and x.suffix.lower() in (".asi",".dll",".exe",".o",".obj")}
verified_release=False
if binary_paths=={"dist/VicePresence.asi"}:
    manifest=Path("audit/build/BUILD_SHA256SUMS.txt")
    if manifest.is_file():
        digest=hashlib.sha256(Path("dist/VicePresence.asi").read_bytes()).hexdigest()
        verified_release=f"{digest}  dist/VicePresence.asi" in manifest.read_text().splitlines()
checks={
    "all optional extras and diagnostics remain off": all(re.search(r"^"+k+r"\s*=\s*0\s*$",ini,re.M) for k in ("bSpeed","bVehicleType","bDriveTime","bGameClock","bWeather","bWeapon","bMissionName","bDynamicActivities","bEnvironmentAllFormats","bMinimalIcons","bLog","bPerf")),
    "save and discretion invalidate unsent activity before changes": save.index("activityRevision.fetch_add(1)")<save.index("prefs=p;") and tick.index("s.activityRevision.fetch_add(1)")<tick.index("s.quickPrivacy=!s.quickPrivacy"),
    "revision and snapshot transferred together under nonblocking lock": publish.index("std::try_to_lock")<publish.index("sharedRevision=revision") and "snapChanged.store(true);notify=true" in publish and "revision=sharedRevision" in worker,
    "stale view rejected after handshake and serialization": "revision==activityRevision.load()" in worker and worker.index("if(!current())",worker.index("// A slow catalogue"))<worker.index("Snapshot viewNow") and send.index("if(!current())")<send.index("limiter.mark(sendAt)")<send.index("pipe.send(1, body"),
    "automatic privacy rechecks focus only when enabled": "if(autoPrivacy&&!filter.privacy&&!viewNow.discreet&&" in send and "viewNow.background!=(!sampler.hooks.inView())" in send,
    "logging respects revision and opt-in": "if(workerPrefs.values[Log]&&current())" in send and "if(current()&&!input.snap.discreet" in worker,
    "weather discovery limited to initialization and opt-in/menu demand": tick.count("refresh_weather(t0)")==1 and "s.menu.owner||s.prefs.values[ExtraWeather]" in tick and "t0>=s.weatherRetryAt" in tick and refresh.count("GetModuleHandleW(")==1 and "now+30s" in refresh and "if(changed&&prefs.values[ExtraWeather])" in refresh,
    "weather mapping skips unchanged hash, clears invalid result": "if(raw!=snap.weatherRaw){snap.weatherRaw=raw;snap.weather=weather_code(raw);}" in g and "const uint64_t raw=r?r->returns[0]:0" in g,
    "adaptive comparison scoped to current task": g.count("vehicleBefore.emplace(snap)")==1 and "track(snap.wanted==previousValue)" in g and "track(snap.money==previousValue)" in g and "track(zoneStill&&snap.zone==previousLabel)" in g,
    "transient mission failures back off without expanding memory access": "missionEarliest=now+60s" in mission and "else if(value<0&&value!=-2)missionEarliest=now+30s" in mission and "missionUnavailable=true" in mission and p.count("ReadProcessMemory(")==1,
    "tier two avoids optional type-only model query": "const bool typeAllowed=opt.vehicleType&&!(opt.protection&&protection.tier==2)" in vehicle and "||typeAllowed)&&!carModel" in vehicle and "if(typeAllowed&&carModel" in vehicle,
    "core-only completed ticks contribute to protection": "}\n        slow=(opt.protection||detailPerf)&&Clock::now()" in g and "protection.observe(slow,t0)" in g,
    "bounded report mailbox flags overruns": "s.reportPending?s.outReport.omitted+1:0" in tick and "if(reportReady.load())outReport.omitted+=sharedReport.omitted+1" in publish and "perf ventanas omitidas" in p,
    "shutdown drains pending reports after worker join only with idle gate": "if (idle) delete s" in p and p.index("s->worker.join()")<p.index("if(s->reportPending)s->emit_report(s->outReport)"),
    "diagnostic truncation respects UTF-8 boundaries": "if(n<s.size())while(n&&(static_cast<unsigned char>(s[n])&0xc0)==0x80)--n;" in d,
    "same urgent rate and call cap; numeric-only updates slower": "const int gap = priority ? 4000 : numericOnly ? std::max(normalGap,30000) : normalGap" in p and "calls < 2" in Path("src/scheduler.hpp").read_text(),
    "no unexpected binaries; release ASI matches recorded SHA-256": not binary_paths or verified_release,
}
for name,ok in checks.items():
    print(("PASS " if ok else "FAIL ")+name)
print(f"{sum(checks.values())}/{len(checks)} source audit guards")
raise SystemExit(not all(checks.values()))
