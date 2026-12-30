"""Generate VicePresence's read-only geo index; no C++ compile or game access needed.

Source: ViceMenu menu/placelist.h, MIT; see data/GEOGRAPHY.md.
Import only categories 0..6. Keep the filtered TSV so the exact index can be
regenerated without downloading or executing any upstream code.
"""
import argparse
import collections
import csv
import hashlib
import json
import math
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data/vicemenu_geography.tsv"
OUT = ROOT / "src/location_index.hpp"
REPAIRS = ROOT / "data/location_repairs.json"
CELL = 512
MAX_DISTANCE = 1800
SOURCE_SHA = "88a2a9e9a1e32c443abee0931479669878502d888c913655e04e5066f21cd843"
FIELDS = ("name", "parent", "kind", "named", "water", "hash", "x", "y")
ROW = re.compile(
    r'^\s*\{("(?:[^"\\]|\\.)*"),\s*(nullptr|"(?:[^"\\]|\\.)*"),\s*'
    r'(\d+),\s*(true|false),\s*(true|false),\s*0x([0-9A-Fa-f]+)u,\s*'
    r'(-?[\d.]+)f,\s*(-?[\d.]+)f\},\s*$', re.M
)


def import_source(source):
    raw = source.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA:
        raise ValueError("Unreviewed upstream snapshot. Inspect and update provenance before importing.")
    text = raw.decode("ascii")
    rows = ROW.findall(text)
    if len(rows) != 3276 or len(rows) != sum(l.strip().startswith('{"') for l in text.splitlines()):
        raise ValueError("Incomplete upstream table")
    with DATA.open("w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        for name, parent, k, named, water, key, x, y in rows:
            if int(k) <= 6:
                writer.writerow((json.loads(name), "" if parent == "nullptr" else json.loads(parent),
                                 k, int(named == "true"), int(water == "true"), key, x, y))


def read_source():
    with DATA.open(encoding="utf-8", newline="") as f:
        raw = list(csv.DictReader(f, delimiter="\t"))
    rows = [dict(name=r["name"], parent=r["parent"], kind=int(r["kind"]),
                 named=bool(int(r["named"])), water=bool(int(r["water"])), key=r["hash"],
                 x=float(r["x"]), y=float(r["y"])) for r in raw]
    assert collections.Counter(r["kind"] for r in rows) == {0:1, 1:5, 2:2, 3:50, 4:172, 5:790, 6:66}
    assert len({r["name"] for r in rows}) == len(rows)
    assert all(math.isfinite(r["x"]) and math.isfinite(r["y"]) and abs(r["x"]) < 30000 and abs(r["y"]) < 30000 for r in rows)
    return rows


def read_repairs():
    return json.loads(REPAIRS.read_text(encoding="utf-8"))


def make_index(rows):
    repairs = read_repairs()
    by_name = {r["name"]: r for r in rows}
    unknown_parents = {r["parent"] for r in rows if r["parent"] and r["parent"] not in by_name}
    assert {r["name"] for r in repairs["missing_parent_labels"]} == unknown_parents
    # Parent names are literally present in upstream references. Add label-only
    # nodes, never synthetic geographic anchors or invented county attribution.
    for r in repairs["missing_parent_labels"]:
        assert r["name"] not in by_name and r["parent"] in by_name
        by_name[r["name"]] = dict(r, named=True)
    for r in repairs["local_label_repairs"]:
        assert r["from"] in by_name and by_name[r["from"]]["named"]
        assert 0 < r["radius"] <= 1000
        if r["name"] not in by_name:
            assert r["parent"] in by_name
            by_name[r["name"]] = dict(r, named=True)
        else:
            assert r["name"] != r["from"] and by_name[r["name"]]["named"]
    names = repairs["display_names"]
    assert all(n in by_name and by_name[n]["named"] for n in names)
    display = lambda n: names.get(n,n)
    named = sorted((n for n,r in by_name.items() if r["named"]), key=display)
    assert len({display(n) for n in named})==len(named)
    ids = {n: i+1 for i, n in enumerate(named)}  # 0 is unknown
    assert "Leonida" in ids

    def chain(r):
        seen = set()
        while r and r["name"] not in seen:
            seen.add(r["name"])
            yield r
            parent = r["parent"] or ("Leonida" if r["name"].startswith("Leonida, ") else "")
            r = by_name.get(parent)

    for r in by_name.values():
        ancestry=list(chain(r))
        assert ancestry[-1]["name"] == "Leonida", (r["name"], ancestry[-1]["name"])

    def parents(r):
        chain_named = [p for p in chain(r) if p["named"]]
        county = next((p["name"] for p in chain_named if p["kind"] == 1), "Leonida")
        city = next((p["name"] for p in chain_named if p["kind"] == 3), county)
        label = chain_named[0]["name"] if chain_named else "Leonida"
        return ids[label], ids[county], ids[city]

    # Keep only labelled hierarchy. Unnamed subareas inherit their nearest named
    # ancestor; missing parents have no invented county (state only).
    labels = [("",0,0,0)]
    for n in named:
        r = by_name[n]
        label, county, city = parents(r)
        labels.append((display(n), county, city, r["kind"]))

    # A broad state/county centroid must not mask a precise local point.
    # County names come from actual point ancestry instead.
    points = {}
    for r in rows:
        if r["kind"] < 2:
            continue
        label, county, _ = parents(r)
        # A water anchor alone cannot prove city/neighbourhood or water state.
        # Use county, otherwise Leonida, rather than a made-up water-body label.
        if r["water"]:
            label = county
        xy = (r["x"], r["y"])
        previous = points.get(xy)
        if previous:
            assert previous[0] == label and previous[1] == county, ("ambiguous duplicate", r)
            continue
        points[xy] = (label, county)
    anchors = []
    coords = list(points)
    # Keep explicitly named source centres and water unchanged. Repairs apply
    # only to unnamed land whose original resolved locality matches the rule.
    protected = {(r["x"],r["y"]) for r in rows if r["named"] or r["water"]}
    rules = repairs["local_label_repairs"]
    corrections = [(0,0,0,0)] + [(r["x"],r["y"],r["radius"]**2,ids[r["name"]]) for r in rules]
    for x,y in coords:
        label, county = points[x,y]
        spacing = min(math.hypot(x-u,y-v) for u,v in coords if (u,v)!=(x,y))
        # Heuristic only: bounded radius from local sample spacing, not true
        # polygon boundaries. Isolated anchors cannot claim a huge locality.
        radius = int(max(250, min(1000, 150 + 1.5*spacing)))
        # A ball strictly smaller than half the nearest-neighbour distance is
        # wholly inside this anchor's Voronoi region. Reserve 2 whole units
        # for coordinate rounding and float arithmetic; also respect coverage.
        safe = max(0, min(MAX_DISTANCE-2, math.floor(spacing/2)-2))
        eligible=[]
        if (x,y) not in protected:
            for i,r in enumerate(rules,1):
                if label!=ids[r["from"]]:continue
                cx,cy,rr=r["x"],r["y"],r["radius"]
                if math.hypot(x-cx,y-cy)>radius+rr+2:continue
                # If a competitor is nearer at every point of the correction
                # disk, this anchor cannot win there. Conservative 128-unit
                # squared-distance margin + 2 coordinate units for rounding.
                d=(x-cx)**2+(y-cy)**2
                if any(d-((u-cx)**2+(v-cy)**2)>2*(rr+2)*math.hypot(x-u,y-v)+128
                       for u,v in coords if (u,v)!=(x,y)):continue
                eligible.append(i)
        assert len(eligible)<=1,(x,y,eligible)
        anchors.append((x,y,radius*radius,label,county,safe*safe,eligible[0] if eligible else 0))

    xmin = math.floor((min(x for x,y in coords)-MAX_DISTANCE)/CELL)*CELL
    ymin = math.floor((min(y for x,y in coords)-MAX_DISTANCE)/CELL)*CELL
    xmax = math.ceil((max(x for x,y in coords)+MAX_DISTANCE)/CELL)*CELL
    ymax = math.ceil((max(y for x,y in coords)+MAX_DISTANCE)/CELL)*CELL
    width,height = (xmax-xmin)//CELL,(ymax-ymin)//CELL
    offsets = [0]
    candidates = []
    for iy in range(height):
        lo_y=ymin+iy*CELL; hi_y=lo_y+CELL; cy=(lo_y+hi_y)/2
        for ix in range(width):
            lo_x=xmin+ix*CELL; hi_x=lo_x+CELL; cx=(lo_x+hi_x)/2
            px,py=min(coords,key=lambda p:(p[0]-cx)**2+(p[1]-cy)**2)
            # This anchor's farthest corner bounds the nearest distance for
            # every query in the cell. The AABB minimum is a lower bound for
            # every other anchor. Keep all that can win (including ties), plus a conservative allowance for float rounding.
            upper = min(MAX_DISTANCE**2, max((px-lo_x)**2,(px-hi_x)**2)+max((py-lo_y)**2,(py-hi_y)**2))+32
            possible=[]
            for i,(x,y) in enumerate(coords):
                dx=max(lo_x-x,0,x-hi_x); dy=max(lo_y-y,0,y-hi_y)
                if dx*dx+dy*dy<=upper:
                    possible.append(i)
            # Squared-distance difference between two anchors is affine.
            # If one anchor loses by a conservative margin at ALL four
            # corners against another, it can never win anywhere in the cell.
            corners=((lo_x,lo_y),(lo_x,hi_y),(hi_x,lo_y),(hi_x,hi_y))
            corner_d2={i:tuple((coords[i][0]-qx)**2+(coords[i][1]-qy)**2
                                for qx,qy in corners) for i in possible}
            for i in possible:
                if not any(j!=i and all(a-b>128 for a,b in zip(corner_d2[i],corner_d2[j]))
                           for j in possible):
                    candidates.append(i)
            offsets.append(len(candidates))
    assert len(labels)<256 and len(anchors)<65535 and len(candidates)<65536
    return labels, anchors, (xmin,ymin,width,height), offsets, candidates, corrections


# Conservative supplemental lookup for covered land, only when the nearest
# land anchor falls outside its own radius. The original nearest grid/digest
# stays unchanged. All geometry is generated offline; runtime gets compact
# candidate lists, not polygons. Relax halfplanes by 256 squared units and
# expand disks by 2 coordinate units to cover float/position rounding.
FALLBACK_MARGIN = 256
def _clip(poly, dx, dy, limit):
    result=[]
    prev=poly[-1]; pv=2*(dx*prev[0]+dy*prev[1])-limit
    for point in poly:
        cv=2*(dx*point[0]+dy*point[1])-limit
        if (cv<=0)!=(pv<=0):
            t=pv/(pv-cv)
            result.append((prev[0]+t*(point[0]-prev[0]),prev[1]+t*(point[1]-prev[1])))
        if cv<=0:result.append(point)
        prev,pv=point,cv
    return result

def _distance_to_convex2(poly, x, y):
    # The polygon is counterclockwise (intersection of halfplanes).
    inside=True; best=float("inf")
    for (u,v),(w,z) in zip(poly,poly[1:]+poly[:1]):
        dx=w-u;dy=z-v
        if dx*(y-v)-dy*(x-u)<0:inside=False
        length=dx*dx+dy*dy
        t=max(0,min(1,((x-u)*dx+(y-v)*dy)/length)) if length else 0
        best=min(best,(x-u-t*dx)**2+(y-v-t*dy)**2)
    return 0 if inside else best

def make_fallback(labels, anchors, rows):
    water={(r["x"],r["y"]) for r in rows if r["water"]}
    flags=[int((x,y) in water) for x,y,*_ in anchors]
    offsets=[0]; candidates=[]
    m=FALLBACK_MARGIN
    extent=MAX_DISTANCE+2
    for i,(x,y,radius2,label,county,_,_) in enumerate(anchors):
        # No promotion from water or unknown county: neither establishes
        # that a neighbouring land circle is the correct location.
        if not flags[i] and labels[county][3]==1:
            relative=[((u-x)**2+(v-y)**2,u-x,v-y,j)
                      for j,(u,v,*_) in enumerate(anchors) if j!=i]
            poly=[(-extent,-extent),(extent,-extent),(extent,extent),(-extent,extent)]
            # Clip the relaxed Voronoi region of the nearest anchor. The
            # omitted halfplanes are redundant for the entire current polygon.
            for d,dx,dy,j in sorted(relative):
                if d>4*max(u*u+v*v for u,v in poly)+4*m:break
                poly=_clip(poly,dx,dy,d+m)
                assert poly
            # If the whole possible nearest region is covered, fallback cannot occur.
            if max(u*u+v*v for u,v in poly)>=radius2-m:
                for d,dx,dy,j in relative:
                    _,_,r2,l,c,_,_=anchors[j]
                    if c!=county or labels[l][3]<3 or flags[j] or r2<=radius2:continue
                    if d>4*r2+m:continue
                    # Only a covered candidate whose circle reaches the relaxed
                    # region can ever win during the exceptional recovery.
                    if _distance_to_convex2(poly,dx,dy)<=(math.sqrt(r2)+2)**2:
                        candidates.append(j)
        offsets.append(len(candidates))
    assert len(candidates)<65536
    return flags,offsets,candidates


def generate(rows):
    labels,anchors,grid,offsets,candidates,corrections=make_index(rows)
    flags,fallback_offsets,fallback_candidates=make_fallback(labels,anchors,rows)
    def c_array(name, values):
        return "inline constexpr uint16_t "+name+"[] = {\n"+"\n".join(
            "    "+", ".join(map(str, values[i:i+20]))+"," for i in range(0,len(values),20))+"\n};\n"
    s = """// Generated by tools/import_locations.py. Do not edit.
// Geographic facts derived from ViceMenu's MIT-licensed placelist.h (Ethan Aldrich).
// See data/GEOGRAPHY.md and third_party/VICEMENU-LICENSE.txt.
// Map point centres are not real polygon boundaries.
#pragma once
#include <cstdint>
namespace vp::geo {
struct Label { const char* name; uint8_t county, city, kind; };
// Repair and water flags occupy existing padding. No larger anchor.
struct Anchor { float x,y; uint32_t radius2; uint8_t label, county, correction, water; uint32_t safeRadius2; };
static_assert(sizeof(Anchor)==20, "Unexpected geographic anchor layout");
struct Correction { float x,y; uint32_t radius2; uint8_t label; };
inline constexpr Label labels[] = {
"""
    for n,county,city,kind in labels:
        s+=f"    {{{json.dumps(n)}, {county}, {city}, {kind}}},\n"
    s+="};\ninline constexpr Correction corrections[] = {\n"
    for x,y,r2,label in corrections:
        s+=f"    {{{x:.1f}f, {y:.1f}f, {r2}, {label}}},\n"
    s+="};\ninline constexpr Anchor anchors[] = {\n"
    for (x,y,r2,label,county,safe,correction),flag in zip(anchors,flags):
        s+=f"    {{{x:.1f}f, {y:.1f}f, {r2}, {label}, {county}, {correction}, {flag}, {safe}}},\n"
    s+="};\n"
    s+=f"inline constexpr int minX={grid[0]}, minY={grid[1]}, width={grid[2]}, height={grid[3]}, cellSize={CELL};\n"
    s+=f"inline constexpr float maxDistance2={MAX_DISTANCE**2}.0f;\n"
    s+="inline constexpr uint16_t noAnchor=65535;\n"
    s+=c_array("offsets",offsets)+c_array("candidates",candidates)
    s+=c_array("fallbackOffsets",fallback_offsets)+c_array("fallbackCandidates",fallback_candidates)
    s+="} // namespace vp::geo\n"
    sizes=[b-a for a,b in zip(offsets,offsets[1:])]
    print(f"Geographic rows={len(rows)}, named labels={len(labels)-1}, unique search anchors={len(anchors)}, grid={grid[2]}x{grid[3]}, candidates={len(candidates)}, max/cell={max(sizes)}, mean/cell={sum(sizes)/len(sizes):.2f}")
    print(f"Anchors with bounded display repairs={sum(bool(a[6]) for a in anchors)}")
    needed=[b-a for a,b in zip(fallback_offsets,fallback_offsets[1:])]
    print(f"Fallback candidates={len(fallback_candidates)}, max/anchor={max(needed)}, origins={sum(bool(i) for i in needed)}, water flags={sum(flags)}")
    return s


if __name__ == "__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--upstream",type=Path,help="Import the pinned source into TSV first")
    p.add_argument("--check",action="store_true",help="Check existing generated index without changing it")
    a=p.parse_args()
    if a.upstream:
        if a.check: p.error("--check must not import")
        import_source(a.upstream)
    index=generate(read_source())
    if a.check:
        if OUT.read_text(encoding="utf-8")!=index: raise SystemExit("Index is not reproducible")
    else:
        OUT.write_text(index,encoding="utf-8",newline="\n")
