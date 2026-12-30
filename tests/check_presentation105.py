"""Source-only presentation/viewport guards and independent mathematical fixtures.
No C/C++ compilation, SDK invocation or binary execution.
"""
from pathlib import Path
import re,hashlib,math
src=Path("src")
c=(src/"core.hpp").read_text()
m=(src/"menu.hpp").read_text()
s=(src/"settings.hpp").read_text()
l=(src/"locale.hpp").read_text()
g=(src/"menu_layout.hpp").read_text()
p=(src/"plugin.cpp").read_text()
ini=Path("dist/VicePresence.ini").read_text()
def part(t,a,b):
    i=t.index(a)
    return t[i:t.index(b,i+len(a))]
def sha(t):return hashlib.sha256(t.encode()).hexdigest()
def digest(f):return hashlib.sha256((src/f).read_bytes()).hexdigest()
style=part(c,'            const int style=c.integer("custom.iTextStyle"','            // Render the original style first.')
filter_code=part(c,"struct ActivityFilter {","inline std::string money(")
renderer=part(c,"inline ActivityText activity_text(","inline Json activity(")
extra=part(c,"// Render the original style first.","return output;")
save=part(p,"bool save(","void publish(")
frame=m[m.index("void frame("):]
draw=part(m,"void draw()","bool edge(")
update=part(m,"void update_layout(","float X(")
prefs=part(s,"bool same_activity(","static Preferences load(")
def strings(t):return re.findall(r'"(?:[^"\\]|\\.)*"',t)
def words(name):
    v=re.search(r'Words '+name+r'(\[\])?\s*=\s*\{(.*?)\};',l,re.S)
    return len(strings(v.group(2))) if v else 0
checks={
 "original four styles, dynamic branches, character/location preferences byte identical":sha(style)=="768f0bc2dc91430bc37a1b67419a533ba210a87bde1583d9b6e9c34114049b94",
 "reviewed filter, zero drive minute normalization only":sha(filter_code)=="ee5bd3a3922041179af6b1b817deb91554c720032fbc4fdfafdeb5c0fe67290b",
 "reviewed 0.10.6 sampler":digest("game.hpp")=="e76b48f87f7edd486c92648f32bee214d40d5bc5d2a71604dcdd141a7fd0c345",
 "reviewed 0.10.6 geographic resolver":digest("locations.hpp")=="c35e41e1b40f473e122ff61d5b14610e86a034dc158205514528df2f0c50e20f",
 "geographic catalogue unchanged":digest("location_index.hpp")=="33cfaaa8c7b20767b8edb66dd2fbf09e6c6ca083308e0446aff24e018adbedaa",
 "reviewed mission outcome instrumentation; catalogue unchanged":digest("mission_names.hpp")=="668433342bcb8f7a263f9149ac89c6d981a40a530e8c1882b0356963652bce63" and digest("mission_catalog.hpp")=="0d664a798aaa7a2db55266ae6269eff7c1c4f2f184d4e6ba79dc846266825ab1",
 "same banner":digest("header.hpp")=="d7c509c3f13fdd416bb247f4151cd08d30ca125a1f5ee56c3e6a3e7e98cefffb",
 "same extras/scheduler/lifecycle; reviewed diagnostics":digest("extras.hpp")=="d87949d52b27cfbea6360c0b11fc28071dc4dfb160095da485bbb371bd73f79c" and digest("diag.hpp")=="1fa7de27d0a7cdba4935b0fbb41c359cb8a36f21636e1c237fdce7c2603c1c7c" and digest("scheduler.hpp")=="0eebd9d0ba683907cabd99f8deff770c54a99a65d621ce36a9d10c44776bbee8" and digest("lifecycle.hpp")=="466062b84699a6693c36951d569f7023aacec74fc6ecc112db1cdf5b5e1dc33b",
 "distribution defaults adaptive and menu size automatic":'src.integer(key,2,0,2)' in s and 'src.integer(key,0,0,4)' in s and 'iDistribution = 2' in ini and 'iMenuScale = 0' in ini,
 "both choices stored, cycled and mapped":all(x in s for x in ['"custom.idistribution", "general.imenuscale"','rowSetting[RDistribution]==Distribution','rowSetting[RMenuScale]==MenuScale','(k==MenuScale)?5','k==PerformanceMode||k==Distribution)?3:2','RPreciseLocation,RDistribution,RBack','RBackKey,RMenuScale,RBack']),
 "nine language names, explanations, automatic label and preview hover tag":words("distributions")==27 and words("distributionDescriptions")==27 and words("autoMenuScale")==9 and words("hoverPreview")==9,
 "layout preference affects activity; size does not":'ExtraActivity,Distribution' in prefs and 'MenuScale' not in prefs,
 "size and distribution do not reconfigure the sampler; size alone does not invalidate Discord":'runtimePrefs.values[MenuScale]=prefs.values[MenuScale]' in save and 'runtimePrefs.values[Distribution]=prefs.values[Distribution]' in save and 'if(runtimeChanged||activityChanged)activityRevision.fetch_add(1)' in save and 'if(runtimeChanged)apply_runtime(Clock::now())' in save and 'outQueued=true' in save,
 "three distribution byte budgets including wanted-sensitive adaptive budget":'distribution==0||(distribution==2&&!wanted.empty())?88:distribution==1?presenceLimit:104' in extra,
 "privacy before all text generation":renderer.index("if(output.privateNow)")<renderer.index("switch (s.mode)")<renderer.index("const int distribution"),
 "mission title prioritized over environment and speed; generic mission/wanted in base":extra.index("append(s.missionTitle,true)")<extra.index("if(style==2||")<extra.index('c.flag("extras.bSpeed"') and 'if(priority)' in extra and 'presence_append(state,value,presenceLimit)' in extra,
 "priority wanted retained for oversized custom state":'!presence_has(fit_presence(state),wanted)' in extra and 'state.insert(0,wanted+' in extra,
 "weather/clock gate unchanged and location grouping":'if(style==2||c.flag("extras.bEnvironmentAllFormats",false))' in extra and 'if(!contains(hhmm))presence_append(env,hhmm,presenceLimit)' in extra and 'if(!besideZone(details)&&!besideZone(state))append(env)' in extra,
 "whole-token deduplication, no substring-only rejection":'line.substr(at-presenceSeparator.size(),presenceSeparator.size())==presenceSeparator' in c and 'line.substr(end,presenceSeparator.size())==presenceSeparator' in c and 'if(presence_has(line,value))return true;' in c,
 "byte cap and optional omission before truncation":'presenceLimit=128' in c and 'line.size()+value.size()+(line.empty()?0:presenceSeparator.size())>limit' in c and 'if(!hover(value))' in extra,
 "shared preview/IPC clipping with valid UTF-8 and full optional blocks":'fit_presence(out.details)' in m and 'fit_presence(out.state)' in m and 'max==presenceLimit?fit_presence(val,max)' in c and 'value.rfind(presenceSeparator,limit)' in c and 'shorten(value,limit-3)' in c,
 "tooltips only on available image assets":'const bool logo=showImages' in extra and 'const bool portrait=showImages' in extra and 'return portrait&&presence_append(portraitText,value,108)' in extra and 'if (assets.contains("large_image"))' in c and 'if (assets.contains("small_image"))' in c,
 "valid foreground window of current process, bounded client area, optional system bindings":'pid!=GetCurrentProcessId()' in m and 'GetModuleHandleW(L"user32.dll")' in m and 'clientRect(hwnd,&area)' in m and 'width>32768||height>32768' in m and 'LoadLibrary' not in m,
 "no geometry operation in closed branch":'if(!open)return;' in frame and 'update_layout(Clock::now());' in draw and 'update_layout(' not in frame and 'nextViewportCheck={};' in frame,
 "once per second only while drawing, invalid viewport keeps cache":'now>=nextViewportCheck' in update and 'nextViewportCheck=now+1s' in update and 'MenuLayout::valid(candidateW,candidateH)' in update,
 "uniform pixel scale including banner, rects, labels, round corners":all(x in m for x in ['layout.dx(w), layout.dy(h)','layout.dy(radius)','layout.dy(size)','layout.dx(478), layout.dy(104)']) and 'pixels*scale/width' in g and 'pixels*scale/height' in g,
 "bounded size choices and safe panel fit":'constexpr float factors[]={1.f,.8f,1.f,1.2f,1.4f}' in g and 'w/574.f,h/811.f' in g and 'if(!valid(w,h)){w=width;h=height;}' in g,
 "width metrics optional with fallback and bounded binary search":'VP_API(textWidth,"getTextWidth")' in m and 'if(textWidth)' in m and 'std::isfinite(width)&&width>0' in m and 'while(lo<hi)' in m and 'shorten(full,mid)+"…"' in m,
 "language values drop decoration before being clipped":'if(!fits_width(v,l>=3?15:18,146))v=name;' in m,
 "location grammar suffix stays intact before environment":'line.find(presenceSeparator,end)' in extra and 'boundary==std::string::npos?line.size():boundary' in extra,
 "cache invalidation only on geometry/metric changes; bounded rows and preview":'if(changed||metricChange)' in update and 'cachedLanguages.fill(0);previewLayoutDirty=true;refresh=true' in update and 'if(!languageChanged&&cachedRowValues[i]==key)return;' in m and 'if(previewLayoutDirty)preview_wrap();' in draw and 'add(line1,2,15);add(line2,2,15)' in m and 'std::array<std::string,5> previewLines' in m,
 "no extra thread, callback or game memory access":p.count("std::thread(")==1 and 'register_hud' not in m and 'ReadProcessMemory' not in m and 'call(n::' not in m and 'std::thread' not in m,
}
# Independent geometry model: check the proposed mathematical envelope for
# typical display sizes, a small window, portrait, and all five size settings.
dims=[(1280,720),(1920,1080),(2560,1440),(3840,2160),(2560,1080),(3440,1440),(5120,1440),(1024,768),(900,600),(720,1280),(320,200),(7680,4320)]
matrix=[]
for w,h in dims:
    for idx,factor in enumerate([1.,.8,1.,1.2,1.4]):
        sc=min(min(w/1920,h/1080)*factor,w/574,h/811)
        bx,by=70*sc/w,106*sc/h
        panel_w,panel_h=478*sc/w,678*sc/h
        assert math.isclose(panel_w*w/(panel_h*h),478/678)
        assert bx+484*sc/w<1 and by+685*sc/h<1 and sc>0
        matrix.append((w,h,idx,sc,bx,by,panel_w,panel_h))
checks["independent 60-case geometry model keeps aspect and all edges in viewport"]=len(matrix)==60
# Independent reference for whole-field UTF-8 capacities, not C++ execution.
cases=0
for value in ["Port Gellhorn","☀︎ Despejado · 14:35","界"*45,"🚨 ★★★☆☆☆","Corriendo con Lucía"]:
    for cap in [88,104,128]:
        for count in [0,30,75,110,128]:
            existing="x"*count
            n=len(existing.encode())+(len(" · ".encode()) if existing else 0)+len(value.encode())
            result=(existing+" · "+value if existing else value) if n<=cap else existing
            assert n>cap or len(result.encode())<=cap
            assert result==existing or result.endswith(value)
            cases+=1
checks["independent byte-cap model: 75 full-token UTF-8 cases"]=cases==75
with Path("audit/menu_geometry_model.csv").open("w") as f:
    f.write("width,height,size_id,pixel_scale,x_norm,y_norm,panel_w_norm,panel_h_norm\n")
    for row in matrix:f.write(",".join(str(x) for x in row)+"\n")
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} presentation guards; {len(matrix)} geometry fixtures; {cases} UTF-8 fixtures (Python model, not C++ execution)")
raise SystemExit(not all(checks.values()))
