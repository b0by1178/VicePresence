"""0.10.5 source/fixture guards. No C++ compilation or execution."""
from pathlib import Path
import re
g=Path("src/game.hpp").read_text()
n=Path("src/mission_names.hpp").read_text()
l=Path("src/locations.hpp").read_text()
m=Path("src/menu.hpp").read_text()
p=Path("src/plugin.cpp").read_text()
d=Path("src/diag.hpp").read_text()
index=Path("src/location_index.hpp").read_text()
ini=Path("dist/VicePresence.ini").read_text()
def part(s,a,b):
    i=s.index(a)
    return s[i:s.index(b,i+len(a))]
tick=part(p,"static void VISE_CALL on_tick(","template <class Pred>")
title=part(g,"case MissionTitle:{","case Zone:{")
scheduler=part(g,"if(secondary_allowed()) {","slow=(opt.protection")
hold=part(l,"bool can_hold(","const char* resolve(")
draw=part(m,"void draw()","bool edge(")
values=part(m,"void values(","void preview_wrap(")
labels=[(name,int(county),int(city),int(kind)) for name,county,city,kind in re.findall(r'\{"([^"]*)", (\d+), (\d+), (\d+)\}',index.split("inline constexpr Correction")[0])]
anchors=[(float(x),float(y),int(r),int(label),int(c),int(f),int(w),int(q)) for x,y,r,label,c,f,w,q in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (\d+), (\d+), (\d+), (\d+), (\d+), (\d+)\}',index.split("inline constexpr Anchor anchors[] = {")[1].split("};")[0])]
def dist(row,x,y):return (row[0]-x)**2+(row[1]-y)**2
def nearest(x,y):return min(range(len(anchors)),key=lambda i:(dist(anchors[i],x,y),i))
def fixture(x0,y0,x1,y1,a,b,water):
    prev,new=anchors[a],anchors[b]
    return (nearest(x0,y0)==a and nearest(x1,y1)==b and
            (x0-x1)**2+(y0-y1)**2<=3600 and prev[4]==new[4] and
            prev[6]==water and not new[6] and not prev[5] and not new[5] and
            dist(prev,x1,y1)<=prev[2] and 0<dist(new,x1,y1)<=new[2] and
            dist(prev,x1,y1)<=dist(new,x1,y1)*1.2+625 and
            (water or labels[prev[3]][2]==labels[new[3]][2]))
checks={
 "short cinematics retain only existing recent baseline": "now-baselineAt>90s" in n and "now-cinematicAt>120s" in n and "if(!inMission)baselineAt+=now-cinematicAt" in n and "if(!haveBaseline||" in n,
 "title cleared during cinematic and revalidated before scripts": "if(m==Mode::Cutscene&&old==Mode::Playing)missionNames.suspend_cinematic(now)" in g and "missionNames.resume_cinematic(now)" in g and "missionAwaitingFlag=true" in g and "!missionAwaitingFlag" in g and "missionAwaitingFlag=false" in part(g,"case Mission:{","case MissionTitle:{"),
 "player reset, privacy, loading and background still invalidate reference": "missionNames.reset();missionAwaitingFlag=false" in g and "opt.privacy||!hooks.scripts" in g and "if(snap.background&&opt.missionName)" in g and "if(had){forget_player();schedule(now);}" in g and "else missionNames.reset();" in g,
 "same optional extra no scan in middle of mission without reference": "opt.missionName&&wants(Mission)&&hooks.scripts&&snap.mission>=0" in g and "(snap.mission==0||missionNames.haveBaseline)" in g,
 "free roam cadence 60 seconds and active 30 seconds": "snap.mission==0?60000:opt.interval[MissionTitle]" in g and "15000, 30000, 5000" in g,
 "scriptList isolated from all other budgeted calls": "(t!=MissionTitle||(!ran&&!budget.calls))" in scheduler and "if(!execute(next)||next==MissionTitle) break" in scheduler,
 "headroom gate yields 250ms without starving other due tasks": "Clock::now()-t0>=std::chrono::microseconds(opt.budgetUs/4)" in scheduler and "due[MissionTitle]=t0+250ms;continue" in scheduler,
 "backoff 60/120/240 seconds and success resets": "std::min(3,int(missionTitleFailures)+1)" in title and "60*(1<<(missionTitleFailures-1))" in title and "missionTitleFailures=0" in title,
 "avoid second bitset and full pass in active matcher": "baseline.test(size_t(pos-missionScripts.begin()))" in n and "title!=candidate){if(status)*status=MissionMatch::Ambiguous;return nullptr;" in n and "newScripts" not in n,
 "one raw cache separate from presentation, never indefinite hold": "GeoMatch raw{}, match{}" in l and "if(!valid||held||" in hold and "geo_resolve_match(raw.anchor" in l and "if(held){match=raw;held=false;}" in l and "held=keep" in l,
 "water/unknown/correction/fallback/exact centres do not hold land": "next.reason!=GeoReason::Anchor||next.d2<=0.f" in hold and "candidate.water" in hold and "match.reason==GeoReason::Anchor&&!previous.water" in hold and "previous.county!=candidate.county" in hold,
 "same locality or broad county when entering land, previous coverage and 60-unit limit": "geo::labels[match.label].city==geo::labels[next.label].city" in hold and "match.reason==GeoReason::WaterCounty&&previous.water&&match.label==previous.county" in hold and "movement2>3600.f" in hold and "d2<=static_cast<float>(previous.radius2)" in hold,
 "pending boundary does not lengthen adaptive interval": "if(geoCache.held)zoneStill=false" in g and "if(still)*still=valid&&!held&&movement2<=100.f" in l,
 "independent Wild Hog land fixture at nearest-centre boundary": fixture(-7492.84,3287.52,-7487.56,3284.68,50,216,0),
 "independent Kelly County water-to-land fixture": fixture(-7465.65,3420.31,-7469.35,3415.59,1070,50,1),
 "same exact 1072 anchors and 100 named labels": len(anchors)==1072 and len(labels)==101,
 "menu cache visible rows only and Save": "for(int j=first;j<std::min(count,first+7);++j)value(page[j],l);" in values and "value(RSave,l)" in values and "if(refresh||lastDrawPage!=editor.page||lastDrawFirst!=first)values(first,count,l)" in draw,
 "menu row cache invalidation by language and value": "cachedLanguages[i]!=l+1" in m and "cachedRowValues[i]==key" in m and "i==RKey?p.key:k>=0?p.values[k]:0" in m,
 "preview avoids temporary base copy and remains cached": "p.same_activity(previewPrefs)&&lastGame==previewGame" in m and "p.apply(base ? *base : emptyBase)" in m and "if(refresh)preview()" in draw,
 "banner still present, only built on later idle frame": "image(banner" in draw and "if(!up&&!dn&&!left&&!right&&!enter&&!commit){\n                if(banner==-1&&texture&&image)" in m,
 "phase timestamps only when performance active": "const bool measurePhases=s.perfOn" in tick and "if(!measurePhases)return;\n                auto end=Clock::now()" in tick and "if (s.perfOn&&measurePhases)" in tick,
 "all five stages recorded in actual order": all(tick.index("phase("+a+")")<tick.index("phase("+b+")") for a,b in zip(["PreludePhase","MenuPhase","ControlPhase","SamplePhase"],["MenuPhase","ControlPhase","SamplePhase","PublishPhase"])),
 "peak records stages of one tick and actual budget exceedances": "if(total>peakNs){peakNs=total;peak=ns;peakMenu=menu;}" in d and "if(total>=budgetNs)++overBudget" in d,
 "mission SDK and local matching measured separately only opt-in": "if(detailPerf)missionTiming.record" in title and "sdkEnd-start" in title and "Clock::now()-sdkEnd" in title,
 "phase and mission results copied/reset with existing report mailbox": "s.sampler.missionTiming,s.phaseStats,s.previousReportNs" in tick and p.count("sampler.missionTiming={};")==2 and "s.phaseStats={};" in tick and "perf peak ns=" in p,
 "no new thread, duplicate zone native, or flow scan": p.count("std::thread(")==1 and g.count("call(n::GET_ENTITY_COORDS")==1 and "getFlowState" not in p,
 "diagnostic flags and extras unchanged by default": all(re.search(r"^"+k+r"\s*=\s*0\s*$",ini,re.M) for k in ["bLog","bPerf","bMissionName","bWeather","bDynamicActivities","bMinimalIcons","bSpeed","bVehicleType","bGameClock"]),
}
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} precision/performance source guards")
raise SystemExit(not all(checks.values()))
