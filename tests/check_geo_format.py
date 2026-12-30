"""Cross-component source checks; no compilation."""
from pathlib import Path
import re
s=Path("src/settings.hpp").read_text();g=Path("src/game.hpp").read_text()
c=Path("src/core.hpp").read_text();l=Path("src/locations.hpp").read_text()
m=Path("src/menu.hpp").read_text();loc=Path("src/locale.hpp").read_text()
p=Path("src/plugin.cpp").read_text();ini=Path("dist/VicePresence.ini").read_text()
gen=Path("tools/import_locations.py").read_text();idx=Path("src/location_index.hpp").read_text()
def part(text,a,b):
    at=text.index(a);return text[at:text.index(b,at+len(a))]
resolver=part(l,"GeoMatch geo_resolve_match(","inline int geo_cell_valid")
diag=part(p,"// Raw diagnostics","if (!enabled)")
levels=part(loc,"Words locationLevels[]=", "};")
checks={
 "four location choices, existing IDs and default preserved": 'if(i==PreciseLocation){p.values[i]=src.integer(key,0,0,3)' in s and '(k==TextStyle||k==PreciseLocation)?4' in s and 'iPreciseLocation = 0' in ini and 'if(level==2)' in l and 'if(level==3)' in l,
 "nine languages and actual menu lookup": len(re.findall(r'\{[^{}]+\}',levels+"}"))==4 and 'locationLevels[p.values[k]][l]' in m and '"Ciudad + zona","City + area"' in loc,
 "format produces no duplicate locality": 'if(level==3)return std::strcmp(city,zone)==0?std::string(zone):std::string(city)+" · "+zone' in l,
 "no more native calls or changed interval": g.count("call(n::GET_ENTITY_COORDS")==1 and 'iZoneIntervalMs = 10000' in ini and '10000, 30000, 3000' in g,
 "fallback only after uncovered nearest result": resolver.index('if(d2<=static_cast<float>(a.radius2))')<resolver.index('fallbackOffsets') and 'if(a.water)return' in resolver,
 "supplemental generator conservative same county and real covered land": 'labels[county][3]==1' in gen and 'c!=county or labels[l][3]<3 or flags[j] or r2<=radius2' in gen and 'FALLBACK_MARGIN = 256' in gen,
 "packed anchor and cached match sizes retained": 'static_assert(sizeof(Anchor)==20' in idx and 'static_assert(sizeof(GeoMatch)==8' in l,
 "nearest and certified-cache paths share resolver": 'return geo_resolve_match(best.anchor,best.d2,x,y,trace)' in l and 'next=geo_resolve_match(raw.anchor,d2,nx,ny,trace)' in l,
 "stabilization is bounded and conservative": 'next.reason!=GeoReason::Anchor||next.d2<=0.f' in l and 'geo::labels[match.label].city==geo::labels[next.label].city' in l and 'match.reason==GeoReason::Anchor&&!previous.water' in l and 'match.reason==GeoReason::WaterCounty&&previous.water&&match.label==previous.county' in l and 'if(!valid||held||' in l,
 "local repairs not broadened on alternative": 'return {index,geo::anchors[best].label,GeoReason::CoveredAlternative,d2}' in l,
 "reason only published when detailed log is opted in": 'options.zoneDiagnostics=options.zone&&p[Log]' in p and 'if(opt.zoneDiagnostics)snap.zoneReason=geoCache.match.reason' in g and 'if(diagLog)' in diag and 'reason="+geo_reason_name(raw.zoneReason)' in diag and 'filter.zone&&(!haveDiag' in diag,
 "no location diagnostics bypass privacy or transmit to Discord": 'filter.input(raw,timer)' in diag and '!input.snap.discreet&&input.snap.mode==Mode::Playing' in diag and 's.zoneReason=GeoReason::Unknown;' in c,
 "city-only input normalized to suppress identical area changes": 'preciseLocation==1&&*s.zone' in c and 's.zone=geo::labels[label->city].name' in c,
}
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} geographic integration guards")
raise SystemExit(not all(checks.values()))
