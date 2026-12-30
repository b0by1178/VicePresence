"""Static source guard (does not compile or execute C++)."""
import re
from pathlib import Path
src=Path("src")
g=(src/"game.hpp").read_text();c=(src/"core.hpp").read_text();s=(src/"settings.hpp").read_text()
p=(src/"plugin.cpp").read_text();loc=(src/"locale.hpp").read_text()
ini=Path("dist/VicePresence.ini").read_text();sdk=Path("sdk/vicehook-0.35.0/natives.h").read_text()
def part(text,a,b):return text[text.index(a):text.index(b,text.index(a)+len(a))]
move=part(g,"bool movement(","void leave_vehicle(")
vehicle=part(g,"bool vehicle(","uint8_t cachedType")
dyn=part(c,"Motion action=Motion::None;","}else if(style==1){\n                details=mission?")
native_names=["IS_PED_SWIMMING","IS_PED_SWIMMING_UNDER_WATER","IS_PED_RUNNING","IS_PED_SPRINTING","IS_PED_WALKING"]
hashes=dict(re.findall(r"inline constexpr uint64_t (\w+) = 0x([0-9A-Fa-f]{16})ULL;",g))
checks={
 "independent opt-in and legacy setting ignored": "bDynamicActivities = 0" in ini and "static_assert(!defaults[ExtraActivity]" in s and 'c.flag("extras.bDynamicActivities",false)' in g and 'options.dynamicActivity=p[ExtraActivity]' in p,
 "optional scheduler last (default task end unchanged)": "MissionTitle, Movement, TaskCount" in g and "if(dynamicActivity)return Movement+1;" in g and "return Money+1;" in g and "t<taskEnd" in g,
 "movement is gated on confirmed on-foot state": "case Movement: return opt.dynamicActivity&&motion_context();" in g and "inCar&&uint32_t(inCar->returns[0])==0" in vehicle,
 "driver uses existing confirmed seat and no additional vehicle probe": vehicle.count("call(n::IS_PED_IN_ANY_VEHICLE")==1 and "snap.driving=carDriver" in vehicle and "action=s.driving?Motion::Driving" in dyn,
 "five exact SDK BOOL predicates with two argument cells": all(re.search(r"BOOL "+n+r"\(Entity p0\).*?0x"+hashes[n]+"ull",sdk,re.I) and move.count("call(n::"+n+",{pedLo,pedHi},1)")==1 and g.count("call(n::"+n+",")==1 for n in native_names),
 "one staged native per execution with cached confirmed predicate": "switch(probe)" in move and "(motionPreferred+motionStep)%5" in move and "motionPreferred=probe" in move and "if(++motionStep==5)" in move and "return false;" in move,
 "slow or invalid result falls back and backs off": "!r||uint32_t(r->returns[0])>1" in move and "motionEarliest=now+30s" in move and "due[t]=std::max(due[t],motionEarliest)" in g,
 "fixed five/eight-second cadence outside fast profiles": "t<MissionTitle" in g and "snap.motion==Motion::Exploring?8000:opt.interval[Movement]" in g and "30000, 5000};" in g,
 "higher priority and sustained load stop on-foot probes": all(x in part(g,"bool motion_context()","void clear_movement()") for x in ("motionOnFoot","!snap.background","snap.mode==Mode::Playing","opt.wanted&&snap.wanted>0","opt.mission&&snap.mission==1","protection.tier==2")),
 "disabled or priority motion stripped before Discord": "if(!dynamicActivity||raw.background||s.driving||s.wanted>0||s.mission==1)s.motion=Motion::None;" in c,
 "dynamic renderer only changes free-roam with opt-in": '!mission&&wanted.empty()&&c.flag("extras.bDynamicActivities",false)' in dyn and "else if(style==1)" in c and "if(output.privateNow)" in c,
 "priority send rule retained; numeric-only drift coalesced": "const int gap = priority ? 4000 : numericOnly ? std::max(normalGap,30000) : normalGap;" in p and "lastInput.start!=sentStart" in p and "viewNow.motion!=" not in p,
 "menu confirmation, descriptions, settings and all styles": "RExtraActivity" in s and "||r==RExtraActivity" in s and "rowSetting[RExtraActivity]==ExtraActivity" in s and "ClockFormat,ExtraActivity" in s and "style==3" in dyn and "style==1" in dyn,
 "five localized actions with complete character templates": all(len(re.findall(r'\{[^\n]+\}',part(loc,"Words "+x+"[]=", "};")))==5 for x in ("motionOnly","motionWithCharacter")) and loc.count("{character}")>=45,
 "no allocations or extra threads in new sampler": not re.search(r"std::string|std::vector|new |std::thread|ReadProcessMemory|ofstream|lock_guard",move),
}
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} activity source guards")
raise SystemExit(not all(checks.values()))
