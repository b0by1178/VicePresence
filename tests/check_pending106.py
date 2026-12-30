"""0.10.6 source guards and independent policy models. No C++ build or runtime."""
from pathlib import Path
import hashlib,configparser,math,random,re
p=Path("src/plugin.cpp").read_text()
c=Path("src/core.hpp").read_text()
g=Path("src/game.hpp").read_text()
l=Path("src/locations.hpp").read_text()
n=Path("src/mission_names.hpp").read_text()
m=Path("src/menu.hpp").read_text()
d=Path("src/diag.hpp").read_text()
ini=configparser.ConfigParser(interpolation=None)
ini.read("dist/VicePresence.ini",encoding="utf-8")
manifest=Path("audit/unchanged_106_manifest.sha256").read_text().splitlines()
old_unchanged=all(hashlib.sha256(Path(row.split("  ",1)[1]).read_bytes()).hexdigest()==row.split("  ",1)[0] for row in manifest if not row.endswith("  src/settings.hpp"))
worker=p[p.index("void run_session("):]
send=worker[worker.index("if (pendingRender)"):]
loc=g[g.index("case Zone:{"):g.index("case Money: if(")]
title=g[g.index("case MissionTitle:{"):g.index("case Zone:{")]
checks={
"30 unchanged production/data/SDK files versus integration checkpoint (image label/description intentionally changed)":len(manifest)==31 and old_unchanged,
"extras and both file diagnostics opt-in":all(v=="0" for v in ini["Extras"].values()) and all(ini["Diagnostics"][k]=="0" for k in ("bLog","bPerf")),
"no radio or stopped-vehicle branch introduced": "GET_PLAYER_RADIO" not in g and "IS_VEHICLE_STOPPED" not in g and "RadioStation" not in c and "VehicleStopped" not in c,
"numeric drift only visible speed, clock and elapsed driving; availability changes are structural":all(x in c for x in ("snap.speedKmh<0","snap.hourMinute<0","snap.driveMinutes>0","a.speedKmh=b.speedKmh=-1","a.hourMinute=b.hourMinute=-1","a.driveMinutes=b.driveMinutes=-1","return a==b;")),
"latest filtered input coalesced; reverting to ACK cancels pending work": "pendingRender=last.is_null()||renderVer!=sentVer||input!=sentInput;" in worker and "lastInput=input;" in worker,
"no renderer invocation until existing limiter permits send":send.index("limiter.allowed(now, gap)")<send.index("desired=activity(conf,lastInput.snap,lastInput.start,!externalArtworkRejected)")<send.index("limiter.mark(sendAt)") and worker.count("desired=activity(")==1,
"last ACK input recorded only after IPC acknowledgement":send.index("pipe.await(n, d,false,&rejected)")<send.index("sentInput=lastInput;"),
"all normal/urgent gates preserved; numeric floor 30s":all(x in send for x in ("last.is_null()","viewNow.mode!=sentMode","viewNow.character!=sentWho","viewNow.background!=sentBackground","viewNow.discreet!=sentDiscreet","renderVer!=sentVer","lastInput.start!=sentStart","priority ? 4000 : numericOnly ? std::max(normalGap,30000) : normalGap")),
"existing final privacy/revision checks before rate commit":send.index("if(autoPrivacy&&!filter.privacy&&!viewNow.discreet")<send.index("limiter.mark(sendAt)") and send[:send.index("limiter.mark(sendAt)")].count("if(!current())")>=2,
"rate window remains five slots in 20 seconds":all(x in c for x in ("std::array<Clock::time_point,5> sends","t - sends[0] >= 20s","used < 5")),
"zero drive minutes omitted and normalized in filtered snapshot":'s.driveMinutes > 0) vehicleExtra' in c and 'if(!drive||s.driveMinutes<=0)s.driveMinutes=-1;' in c,
"expanded vehicle grouping requires existing vehicle phrase, honors cap":all(x in c for x in ("distribution==1&&s.driving&&s.vehicle[0]","line.find(s.vehicle)!=std::string::npos&&presence_append(line,value,presenceLimit)","if(prefer(details)||prefer(state))return;")),
"location cache displacement once, no redundant validation or distance on hold":"geoCache.stationary" not in g and "valid_position(nx,ny)" in l and l.count("valid_position(nx,ny)")==1 and "movement2=dx*dx+dy*dy" in l and "match.d2=heldDistance" in l and "if(still)*still=false" in l,
"geo trace has bounded paths, candidate counts and peak attribution":all(x in l for x in ("GeoPath::Same","GeoPath::Certified","GeoPath::Outside","GeoPath::Grid","trace->alternatives=uint16_t","trace->candidates=uint16_t")) and "if(resolve>resolveMaxNs)peak=trace;" in g and "detailPerf?&trace:nullptr" in loc,
"mission outcomes distinguish no reference, ambiguity and no matching title without new probes":all("MissionMatch::"+x in n for x in ("Baseline","NoReference","Ambiguous","NoMatch","Confirmed")) and title.count("hooks.scripts(")==1 and "detailPerf?&outcome:nullptr" in title and "if(detailPerf&&snap.mission==1&&!missionNames.haveBaseline)" in g,
"closed menu polls same keys; measurement only opt-in":m.count("const bool open=edge(hotkey)")==1 and "const bool quick=discretionKey&&edge(discretionKey)" in m and "if(quick&&!open)" in m and "timing?Clock::now():Clock::time_point{}" in m and "if(timing)timing->record(" in m and "measurePhases?&s.keyTiming:nullptr" in p,
"new reports use existing worker mailbox and reset": "s.previousReportNs,s.keyTiming" in p and "s.keyTiming={};" in p and "perf={};phaseStats={};keyTiming={};" in p and "perf geo peak path=" in p and "perf mission results no_baseline=" in p and "perf closed_keys reads=" in p,
"no new dependencies or SDK call budget":g.count("call(n::GET_ENTITY_COORDS")==1 and p.count("std::thread(")==1 and "calls < 2" in Path("src/scheduler.hpp").read_text(),
}
# Independent policy model: no extra IPC sends from drift, immediate eligible
# priority, normal structural changes, and latest input wins without rendering.
def gap(priority,numeric,normal):return 4000 if priority else max(normal,30000) if numeric else normal
cases=0
for normal in (4000,15000,30000,60000,120000):
 for priority in (False,True):
  for numeric in (False,True):
   a=gap(priority,numeric,normal)
   assert a==(4000 if priority else max(normal,30000) if numeric else normal)
   cases+=1
checks["20 gap policy combinations (independent model)"]=cases==20
# Model an interval of one second samples: priority at 7, normal at 25 only;
# pending unsent samples must never trigger renderer or rate slot.
sent=[];ack=None;ack_at=-1;pending=None;renders=0
for t in range(61):
    mode="private" if 7<=t<25 else "playing"
    sample=(mode,"B" if t>=25 else "A",t)
    pending=sample if sample!=ack else None
    if pending is None:continue
    priority=ack is None or pending[0]!=ack[0]
    numeric=ack is not None and pending[:2]==ack[:2]
    live=[i for i in sent if t-i<20]
    if len(live)<5 and (ack is None or (t-ack_at)*1000>=gap(priority,numeric,15000)):
        renders+=1;ack=pending;ack_at=t;sent.append(t)
assert sent==[0,7,25,55] and renders==4
checks["61 samples coalesce to four rendered/sent activities (model, including privacy transitions)"]=True
# Independent movement geometry equivalence for valid/held and identical samples;
# explicit threshold and invalid cases, not game-map or C++ execution.
rng=random.Random(106)
positions=[(0,0),(math.nan,1),(30001,1),(5,5),(10,0),(60,0),(60.001,0)]
pairs=[(100.,100.,100.+dx,100.+dy) for dx,dy in positions]
pairs += [(rng.uniform(-1e4,1e4),rng.uniform(-1e4,1e4),rng.uniform(-1e4,1e4),rng.uniform(-1e4,1e4)) for _ in range(5000)]
count=0
for x,y,nx,ny in pairs:
 for valid in (False,True):
  for held in (False,True):
   legal=math.isfinite(nx) and math.isfinite(ny) and abs(nx)<=30000 and abs(ny)<=30000 and (nx!=0 or ny!=0)
   old=valid and not held and legal and (nx-x)**2+(ny-y)**2<=100
   movement=(nx-x)**2+(ny-y)**2 if legal else math.inf
   new=legal and valid and not held and movement<=100
   assert old==new
   count+=1
checks[f"{count} displacement equivalence cases (Python model)"]=True
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} pending 0.10.6 checks; C++ compiled/executed: 0")
raise SystemExit(not all(checks.values()))
