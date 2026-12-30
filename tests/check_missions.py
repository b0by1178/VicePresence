"""Static checks only; no C++ compilation or SDK execution."""
import re
from pathlib import Path
from subprocess import run
import sys
s=Path("src/settings.hpp").read_text();g=Path("src/game.hpp").read_text()
m=Path("src/mission_names.hpp").read_text();c=Path("src/core.hpp").read_text()
p=Path("src/plugin.cpp").read_text();ini=Path("dist/VicePresence.ini").read_text()
rows=re.search(r"enum Row : int \{(.*?)\};",s,re.S).group(1).split(",")
rows=[x.strip() for x in rows if x.strip()!="RowCount"]
labels=re.search(r"Words labels\[RowCount\] = \{(.*?)\};",s,re.S)
if not labels: labels=re.search(r"Words labels\[RowCount\]\s*=\s*\{(.*?)\};",s,re.S)
desc=re.search(r"Words descriptions\[RowCount\]\s*=\s*\{(.*?)\};",s,re.S)
settings=re.search(r"int rowSetting\[RowCount\]\s*=\s*\{(.*?)\};",s,re.S).group(1).split(",")
checks={
"temperature completely absent from menu/INI": "RTemperature" not in s and "RTemperature" not in Path("src/menu.hpp").read_text() and not re.search(r"temperature\s*=",ini,re.I),
"all rows have nine localized labels and descriptions": bool(labels and desc) and all(len(re.findall(r'\{[^{}]*\}',a.group(1)))==len(rows) and all(len(re.findall(r'"[^"]*"',b))==9 for b in re.findall(r'\{[^{}]*\}',a.group(1))) for a in [labels,desc]),
"row mappings retain mission and Back key": len(settings)==len(rows) and settings[rows.index("RExtraMission")].strip()=="ExtraMission" and settings[rows.index("RBackKey")].strip()=="BackKey",
"extra off in shipped INI and read flag defaults off": "bMissionName = 0" in ini and 'c.flag("extras.bMissionName",false)' in g,
"extra requires opt-in and generic mission state": "opt.missionName&&wants(Mission)&&hooks.scripts&&snap.mission>=0" in g,
"read-only optional SDK export": 'proc<ReadScripts>(mod, "scriptList")' in p and all(x not in p for x in ("scriptStatics(","scriptFunctionCall(","getFlowActiveNodes(","setFlowRunning(")),
"bounded SDK call uses budget": "uint32_t ids[MissionNames::capacity],hashes[MissionNames::capacity]" in g and "++budget.calls;\n                const auto start" in g,
"cadence fixed independently of detailed profile": "t<MissionTitle" in g and "snap.mission==0?60000:opt.interval[MissionTitle]" in g and "missionTitleEarliest=now+std::chrono::seconds(60*(1<<(missionTitleFailures-1)))" in g,
"baseline recent, ambiguous or truncated results suppressed": "now-baselineAt>90s" in m and "title!=candidate){if(status)*status=MissionMatch::Ambiguous;return nullptr;" in m and "count>capacity" in m,
"no allocation in matcher": not any(x in m for x in ("std::vector","std::string ","new ","malloc(")) and "std::bitset" in m,
"privacy/spoiler and disabled option filter title": "f.missionName=f.mission&&" in c and "if(!missionName||s.mission!=1)s.missionTitle=nullptr" in c and "if(output.privateNow)" in c,
"title included in change detection": "missionTitle == o.missionTitle" in c and "ExtraWeapon,ExtraMission,PreciseLocation" in s,
"reproducible catalogue": run([sys.executable,"tools/generate_missions.py","--check"],check=False).returncode==0,
}
for key,ok in checks.items():print("PASS" if ok else "FAIL",key)
print(f"{sum(checks.values())}/{len(checks)} static mission guards")
raise SystemExit(not all(checks.values()))
