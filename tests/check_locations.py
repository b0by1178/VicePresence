"""Independent offline geometry, repair and hierarchy validation; no compiler."""
import collections, csv, hashlib, json, math, random, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from import_locations import make_index, make_fallback, read_source, read_repairs, generate, OUT, CELL, MAX_DISTANCE

rows=read_source()
repairs=read_repairs()
labels,anchors,grid,offsets,candidates,corrections=make_index(rows)
water_flags,fallback_offsets,fallback_candidates=make_fallback(labels,anchors,rows)
assert OUT.read_text(encoding="utf-8")==generate(rows)
assert len(labels)==101 and len(anchors)==1072
byname={a[0]:a for a in labels}
rename=repairs["display_names"]
rules=repairs["local_label_repairs"]
missing=repairs["missing_parent_labels"]
names={rename.get(r["name"],r["name"]) for r in rows if r["named"]}|{r["name"] for r in missing}|{r["name"] for r in rules}
assert set(byname)==names|{""}
assert list(byname)==sorted(byname)
assert len(byname)==len(labels)
assert len(corrections)==6
assert sum(bool(a[6]) for a in anchors)==34
assert all(0<=a[6]<len(corrections) for a in anchors)
# Frozen geometry digest calculated from the audited 0.10.0 source. Label IDs
# are intentionally excluded: coordinates, radii, safe disks, grid and candidate
# arrays must remain byte-for-byte equivalent in canonical JSON.
geometry=json.dumps([[a[0],a[1],a[2],a[5]] for a in anchors]+[list(grid),offsets,candidates],separators=(",",":"))
assert hashlib.sha256(geometry.encode()).hexdigest()=="d9604bfdd245a78a6978be3e983330635af2a63949ea2a5e8757014ab6a3978f"
xmin,ymin,width,height=grid
assert len(offsets)==width*height+1
assert offsets[0]==0 and offsets[-1]==len(candidates)==5308
assert all(a<=b for a,b in zip(offsets,offsets[1:]))
assert all(0<=i<len(anchors) for i in candidates)
sizes=[b-a for a,b in zip(offsets,offsets[1:])]
assert max(sizes)==18
def nearest(x,y,ids):
    return min(((anchors[i][0]-x)**2+(anchors[i][1]-y)**2,i) for i in ids) if ids else (MAX_DISTANCE**2,len(anchors))
def bounded_nearest(x,y,ids):
    return min((MAX_DISTANCE**2,len(anchors)),nearest(x,y,ids))
def query(x,y):
    if not(math.isfinite(x) and math.isfinite(y)) or (x==0 and y==0) or abs(x)>30000 or abs(y)>30000:return MAX_DISTANCE**2,len(anchors)
    if not(xmin<=x<xmin+width*CELL and ymin<=y<ymin+height*CELL):return MAX_DISTANCE**2,len(anchors)
    cell=int((y-ymin)//CELL)*width+int((x-xmin)//CELL)
    return bounded_nearest(x,y,candidates[offsets[cell]:offsets[cell+1]])
def legacy_resolved(d,i,x,y):
    if i==len(anchors):return ""
    a=anchors[i]
    if d>a[2]:return labels[a[4]][0]
    if a[6]:
        cx,cy,r2,l=corrections[a[6]]
        if (x-cx)**2+(y-cy)**2<=r2:return labels[l][0]
    return labels[a[3]][0]
assert len(fallback_offsets)==len(anchors)+1 and fallback_offsets[0]==0
assert fallback_offsets[-1]==len(fallback_candidates)
assert sum(water_flags)==66
fallback_sizes=[]
for i,a in enumerate(anchors):
    ids=fallback_candidates[fallback_offsets[i]:fallback_offsets[i+1]]
    fallback_sizes.append(len(ids))
    assert ids==sorted(set(ids))
    assert not ids or (not water_flags[i] and labels[a[4]][3]==1)
    assert all(not water_flags[j] and anchors[j][4]==a[4] and anchors[j][2]>a[2] and labels[anchors[j][3]][3]>=3 for j in ids)
assert max(fallback_sizes)<=18
def can_recover(d,i):
    return i<len(anchors) and d>anchors[i][2] and not water_flags[i] and labels[anchors[i][4]][3]==1
def alternative(i,x,y,ids):
    a=anchors[i]
    eligible=[]
    for j in ids:
        b=anchors[j]
        if water_flags[j] or b[4]!=a[4] or labels[b[3]][3]<3:continue
        d=(b[0]-x)**2+(b[1]-y)**2
        if d<=b[2]:eligible.append((d,j))
    return min(eligible)[1] if eligible else None
def resolved(d,i,x,y):
    if can_recover(d,i):
        found=alternative(i,x,y,fallback_candidates[fallback_offsets[i]:fallback_offsets[i+1]])
        if found is not None:return labels[anchors[found][3]][0]
    return legacy_resolved(d,i,x,y)
def name(x,y):
    return resolved(*query(x,y),x,y)
protected={(r["x"],r["y"]) for r in rows if r["named"] or r["water"]}
def independent_label(d,i,x,y):
    if i==len(anchors):return ""
    a=anchors[i]
    if d>a[2]:
        if can_recover(d,i):
            # Independent exhaustive reference, not the supplemental index.
            found=alternative(i,x,y,range(len(anchors)))
            if found is not None:return labels[anchors[found][3]][0]
        return labels[a[4]][0]
    base=labels[a[3]][0]
    if (a[0],a[1]) not in protected:
        # Exhaustive scan of all rules independently of the preselected ID.
        for r in rules:
            if base==r["from"] and (x-r["x"])**2+(y-r["y"])**2<=r["radius"]**2:
                return r["name"]
    return base
def format_name(n,level):
    if not n:return ""
    _,county,city,_=byname[n]
    c=labels[county][0];t=labels[city][0]
    if level==0:return n
    if level==1:return t
    if level==3:return " · ".join(dict.fromkeys([t,n]))
    return " · ".join(dict.fromkeys(["Leonida",c,t,n]))
assert format_name("Ocean Beach",1)=="Vice Beach"
assert format_name("Ocean Beach",3)=="Vice Beach · Ocean Beach"
assert format_name("Downtown",3)=="Vice City · Downtown"
assert format_name("Key Lento",3)=="Key Lento"
assert format_name("Belpoint",3)=="Belpoint"
assert format_name("Port Gellhorn",3)=="Port Gellhorn"
assert format_name("Port Vice City",3)=="Vice City · Port Vice City"
assert format_name("Ocean Beach",2)=="Leonida · Vice-Dale County · Vice Beach · Ocean Beach"
assert format_name("Key Lento",2)=="Leonida · Mariana County · Key Lento"
assert format_name("Belpoint",2)=="Leonida · Belpoint"
assert format_name("Sandbars",2)=="Leonida · Sandbars"
assert format_name("Port Vice City",2)=="Leonida · Vice-Dale County · Vice City · Port Vice City"
for n in names:
    _,county,city,kind=byname[n]
    assert 0<county<len(labels) and 0<city<len(labels)
    assert labels[county][3] in (0,1)
    assert labels[city][3] in (0,1,3)
    assert format_name(n,0)==n and format_name(n,1)==labels[city][0]
    assert format_name(n,2).endswith(n) and len(format_name(n,2).encode())<=128
    assert format_name(n,3).endswith(n) and len(format_name(n,3).encode())<=128
# Full source audit with independent ancestry, including explicit broad state
# entries and the three literally named missing parents (county unknown).
source={r["name"]:r for r in rows}
source.update({r["name"]:dict(r,named=True) for r in missing})
source.update({r["name"]:dict(r,named=True) for r in rules if r["name"] not in source})
def ancestry(r):
    seen=set()
    while r:
        assert r["name"] not in seen;seen.add(r["name"]);yield r
        parent=r["parent"] or ("Leonida" if r["name"].startswith("Leonida, ") else "")
        if parent:assert parent in source
        r=source.get(parent)
def source_names(r):
    a=[x for x in ancestry(r) if x["named"]]
    n=a[0]["name"] if a else "Leonida"
    county=next((x["name"] for x in a if x["kind"]==1),"Leonida")
    city=next((x["name"] for x in a if x["kind"]==3),county)
    return rename.get(n,n),county,rename.get(city,city)
report=[]
for r in rows:
    n,c,t=source_names(r)
    x,y=r["x"],r["y"]
    found=name(x,y)
    assert format_name(n,1)==t
    assert labels[byname[n][1]][0]==c
    if r["kind"]>=2:
        d,i=query(x,y)
        assert d==0 and i<len(anchors)
        base=labels[anchors[i][3]][0]
        assert base==(c if r["water"] else n),(r["name"],base,n,c)
        assert found==independent_label(d,i,x,y)
        if r["water"]:assert found==c
        elif r["named"]:assert found==n
    report.append([r["key"],r["name"],r["parent"],n,c,t,found,"region centroid not used as search anchor" if r["kind"]<2 else "checked"])
if "--report" in sys.argv:
    dest=Path("audit/location_review.csv")
    with dest.open("w",encoding="utf8",newline="") as f:
        w=csv.writer(f);w.writerow(["source_hash","source_name","source_parent","expected_base_label","county","city","resolved_at_centre","status"]);w.writerows(report)
    with Path("audit/label_review.csv").open("w",encoding="utf8",newline="") as f:
        w=csv.writer(f);w.writerow(["name","city_format","full_hierarchy","city_plus_area"])
        w.writerows((n,format_name(n,1),format_name(n,2),format_name(n,3)) for n in sorted(names))
rng=random.Random(100)
samples=[(a[0],a[1]) for a in anchors]
for iy in range(height):
    for ix in range(width):
        lo_x=xmin+ix*CELL;lo_y=ymin+iy*CELL
        samples.extend([(lo_x,lo_y),(lo_x+CELL-0.001,lo_y+CELL-0.001),(lo_x+rng.random()*CELL,lo_y+rng.random()*CELL)])
for x,y,*_ in anchors:samples.append((x+rng.uniform(-300,300),y+rng.uniform(-300,300)))
for x,y in samples:
    if x==0 and y==0:
        assert name(x,y)==""
        continue
    assert query(x,y)==bounded_nearest(x,y,range(len(anchors))), (x,y,query(x,y))
    assert name(x,y)==independent_label(*query(x,y),x,y)
# Sample every correction disk and both sides of its boundary. Compare
# preselected repair IDs to exhaustive repair matching, preserving other zones.
local_count=0
for r in rules:
    hits=0
    x,y,rr=r["x"],r["y"],r["radius"]
    assert name(x,y)==r["name"],(r["name"],name(x,y))
    for iy in range(-20,21):
        for ix in range(-20,21):
            qx=x+ix*rr/20;qy=y+iy*rr/20
            d,i=query(qx,qy);got=name(qx,qy)
            assert got==independent_label(d,i,qx,qy),(r["name"],qx,qy,got)
            if got==r["name"]:hits+=1
            local_count+=1
    for step in range(72):
        theta=step*math.tau/72
        for radius in (rr-1,rr+1):
            qx=x+radius*math.cos(theta);qy=y+radius*math.sin(theta)
            assert name(qx,qy)==independent_label(*query(qx,qy),qx,qy)
            local_count+=1
    print(f"PASS: {r['name']} at legacy centre; {hits} matching samples in 41x41 local grid.")
for x,y,expected in [(-2493,-6146,"Key Lento"),(1784,494,"Ocean Beach"),(2224,494,"Ocean Beach"),
    (-562.7,34.1,"Downtown"),(-1146.3,77.1,"Little Cuba"),(30000,30000,""),
    (-5646.7,2575.1,"Gellhorn"),(-6329.9,4107.5,"Port Gellhorn"),(-6164,3260,"Port Gellhorn"),
    (-5831.9,3777.1,"Port Gellhorn"),(-5769.0,4203.2,"Port Gellhorn"),
    (-8192.6,-399.1,"Belpoint"),(-9303.5,2431.6,"Sandbars"),(-7347.5,599.2,"Capri Island")]:
    assert name(x,y)==expected,(x,y,name(x,y),expected)
safe_count=0
for x,y,_,label,county,safe,correction in anchors:
    assert labels[county][3] in (0,1)
    spacing2=min((x-u)**2+(y-v)**2 for u,v,*_ in anchors if (x,y)!=(u,v))
    assert not safe or safe*4<spacing2
    if not safe:continue
    for k in range(8):
        theta=k*math.pi/4
        qx=x+math.sqrt(safe)*math.cos(theta);qy=y+math.sqrt(safe)*math.sin(theta)
        assert bounded_nearest(qx,qy,range(len(anchors)))[1]==bounded_nearest(x,y,range(len(anchors)))[1]
        assert name(qx,qy)==independent_label(*query(qx,qy),qx,qy)
        safe_count+=1
# Compare display with the legacy repair disabled inside Port Gellhorn's
# former approximate radius. The geometry digest already proves unchanged
# nearest-anchor selection; the other independently named places must survive.
transitions=collections.Counter()
for x in range(-7364,-5763,100):
    for y in range(3160,4761,100):
        if (x+6564)**2+(y-3960)**2>=840**2:continue
        d,i=query(x,y)
        a=anchors[i]
        before=labels[a[3] if d<=a[2] else a[4]][0]
        transitions[before,legacy_resolved(d,i,x,y)]+=1
assert sum(transitions.values())==221
assert transitions["Gellhorn","Port Gellhorn"]==35
assert all(a==b or (a,b)==("Gellhorn","Port Gellhorn") for (a,b) in transitions)
print("PASS: Port Gellhorn legacy circle, 221 grid samples; 35 Gellhorn -> Port Gellhorn, other 186 unchanged before supplemental recovery.")
# Reproduce the 200-unit rectangular sample from the planning review.
# Count only conservative land recoveries. Compare every result against an
# exhaustive valid-alternative scan; a nearest water point must remain broad.
minx=min(a[0] for a in anchors);maxx=max(a[0] for a in anchors)
miny=min(a[1] for a in anchors);maxy=max(a[1] for a in anchors)
recovered=[];sample_count=0;fallback_scans=0;fallback_checks=0
for ix in range(math.ceil((maxx-minx)/200)):
    for iy in range(math.ceil((maxy-miny)/200)):
        x,y=minx+200*ix,miny+200*iy;sample_count+=1
        d,i=query(x,y)
        result=resolved(d,i,x,y)
        assert result==independent_label(d,i,x,y),(x,y,result)
        old=legacy_resolved(d,i,x,y)
        if i<len(anchors) and d>anchors[i][2] and not water_flags[i]:
            fallback_scans+=1;fallback_checks+=fallback_sizes[i]
        if old!=result:
            assert can_recover(d,i) and old==labels[anchors[i][4]][0]
            assert labels[byname[result][1]][0]==old
            recovered.append((x,y,old,result))
        if i<len(anchors) and water_flags[i]:assert result==old
# Also sample both sides of each local radius; these cases exercise tight
# supplemental clipping boundaries and are independent of the regular grid.
edge_count=0
for x,y,r2,*_ in anchors:
    r=math.sqrt(r2)
    for k in range(12):
        theta=k*math.tau/12
        for margin in (-1,1):
            qx=x+(r+margin)*math.cos(theta);qy=y+(r+margin)*math.sin(theta)
            d,i=query(qx,qy)
            assert resolved(d,i,qx,qy)==independent_label(d,i,qx,qy),(qx,qy)
            edge_count+=1
assert recovered
if "--report" in sys.argv:
    with Path("audit/location_recovery_samples.csv").open("w",encoding="utf8",newline="") as f:
        w=csv.writer(f);w.writerow(["synthetic_x","synthetic_y","old_county","new_approximate_label"]);w.writerows(recovered)
print(f"PASS: {sample_count} planning-grid samples, {len(recovered)} same-county land recoveries; {edge_count} radius-boundary samples.")
print(f"PASS: supplemental index {len(fallback_candidates)} entries, max {max(fallback_sizes)} per origin; {fallback_scans} uncovered land sample queries, {fallback_checks} supplemental distance checks total.")

print(f"PASS: all {len(rows)} source records audited, {len(names)} labels and hierarchy formats; {len(protected)} protected named/water centres.")
print(f"PASS: {len(samples)} index samples including invalid origin; {local_count} repair/boundary samples; {safe_count} certified disk samples.")
print(f"PASS: {len(anchors)} anchors, {sum(bool(a[6]) for a in anchors)} repair candidates, {len(candidates)} grid entries, max {max(sizes)}, mean {sum(sizes)/len(sizes):.2f}; unchanged geometry digest.")
