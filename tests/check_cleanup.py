"""Static cleanup checks: no C++ execution or compilation."""
from pathlib import Path
import re
src=Path("src")
g=(src/"game.hpp").read_text();p=(src/"plugin.cpp").read_text()
s=(src/"settings.hpp").read_text();c=(src/"core.hpp").read_text()
l=(src/"locations.hpp").read_text();d=(src/"diag.hpp").read_text()
f=(src/"vehicle_fallback.hpp").read_text()
all_src="\n".join(x.read_text() for x in src.glob("*") if x.name!="header.hpp")
def section(text,start,end):
    ix=text.index(start); return text[ix:text.index(end,ix+len(start))]
task=section(g,"int task_end()","int budgetUs")
run=section(g,"bool run(int t","void leave_vehicle()")
budget=section(g,"bool money_stage()","void read_name")
checks={
    "no empty polygon/static-vehicle runtime or importer": all(x not in all_src for x in ("region_data::","geo_polygon_label","polygon_contains","vehicle_catalog_name","vehicle_catalog_count")) and all(not Path(x).exists() for x in ("src/region_index.hpp","src/vehicle_catalog.hpp","tools/import_catalogs.py","data/regions_authorized.json","data/vehicles_authorized.json")),
    "geographic lookup uses existing grid and cache": "geo_nearest_valid(nx,ny,trace)" in l and "geo::candidates[j]" in l and g.count("call(n::GET_ENTITY_COORDS")==1,
    "real addon fallback retained": "hooks.vehicleFallback(hooks.vehicleUser,carModel" in g and 'readAddonCatalog("addon-vehicle"' in p,
    "no task scan beyond configured extras": "return Money+1;" in task and "taskEnd=opt.task_end()" in g and g.count("t<taskEnd") == 3,
    "adaptive stability uses scalar fields, full snapshot only for vehicles": "std::optional<Snapshot> vehicleBefore;" in run and run.count("vehicleBefore.emplace(snap)")==1 and "case Vehicle: vehicleBefore.emplace(snap)" in run and "case Zone: track(zoneStill&&snap.zone==previousLabel)" in run,
    "unused task counters excluded from release": "#ifdef VP_TEST_COUNTERS\n    uint64_t runs[TaskCount]" in g and g.count("#ifdef VP_TEST_COUNTERS")==3 and "VP_TEST_COUNTERS" not in p and "#define VP_TEST_COUNTERS 1" in Path("tests/mock.hpp").read_text(),
    "diagnostics pay counters only when enabled": "if(detailPerf)++idleTicks" in g and "if(detailPerf)++activeTicks" in g and "if(detailPerf)++natives" in g and "if(detailPerf&&(slow || ran>=2 || budget.calls>=2)&&secondary_allowed())" in g and all("detailPerf" in line for line in g.splitlines() if "++cacheHits" in line),
    "no extra slow-clock measurement with both consumers off": "slow=(opt.protection||detailPerf)&&Clock::now()" in g,
    "money and label calls share cooperative budget": "++budget.calls;\n                const auto v=hooks.money" in budget and "++budget.calls;\n        const int len = hooks.label" in g and "calls < 2" in (src/"scheduler.hpp").read_text(),
    "task diagnostics use actual budget slots": "taskCalls[t]+=uint64_t(budget.calls-bc)" in g and "budget_calls=" in p,
    "duplicate diagnostics tick count removed": "hist.n" in d and "++s.perf.ticks" not in p and "uint32_t ticks =" not in d,
    "shared label sanitation": "sanitize_vehicle_name" in c and "sanitize_vehicle_name" in g and "sanitize_vehicle_name" in f,
    "single task name table": g.count("taskNames={")==1 and "taskNames[]=" not in p and "taskNames[t]" in Path("tools/audit/migrate.cpp").read_text(),
    "avoid allocation for preference key scans": "const std::string_view key = keys[i]" in s and "const bool hasOverride" in s and "const std::string_view k=keys[i]" in s,
    "obsolete base keys removed, legacy safety retained": "it=base.v.erase(it)" in p and "general.bMissionMemory" in p and "legacyMask" in s and "general.bmissionmemory" in s,
}
for name,ok in checks.items():print(("PASS " if ok else "FAIL ")+name)
print(f"{sum(checks.values())}/{len(checks)} static cleanup guards")
raise SystemExit(not all(checks.values()))
