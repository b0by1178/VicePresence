"""Static guards for the source-only optimization checkpoint (not executable tests)."""
from pathlib import Path
import re
src=Path("src")
plugin=(src/"plugin.cpp").read_text()
core=(src/"core.hpp").read_text()
menu=(src/"menu.hpp").read_text()
settings=(src/"settings.hpp").read_text()
game=(src/"game.hpp").read_text()
def between(s,a,b):
    return s[s.index(a):s.index(b,s.index(a)+len(a))]
timer=between(plugin,"if(timerQueued){","if(reportPending)")
checks={
    "separate timer handoff": "sharedStart=queuedStart" in timer and "snapChanged.store(true)" in timer and "cfgVersion" not in timer,
    "worker idle lock gate": "if(!applied||cfgChanged.load()||snapChanged.load()||reportReady.load())" in plugin,
    "config copy only after revision": "if(applied!=ver)workerPrefs=sharedPrefs;" in plugin,
    "presentation-only config rebuild": "!workerPrefs.same_activity(renderPrefs)" in plugin and "++renderVer" in plugin,
    "filtered activity generation": "input!=lastInput" in plugin and "activity(conf,lastInput.snap,lastInput.start,!externalArtworkRejected)" in plugin,
    "identical JSON not queued": "if(desired==last)" in plugin and "pendingRender=false;desired=Json();" in plugin and "if (!limiter.allowed(now, gap))" in plugin and plugin.index("if (!limiter.allowed(now, gap))")<plugin.index("desired=activity(conf,lastInput.snap,lastInput.start,!externalArtworkRejected)"),
    "acknowledged JSON moved": "last = std::move(desired)" in plugin,
    "unchanged shared snapshot not published": "if(visible!=shared)" in plugin,
    "privacy checked before gameplay formatting": core.index("if(output.privateNow)")<core.index("switch (s.mode)"),
    "menu preview no JSON": "activity_text(cfg,lastGame)" in menu and "activity(cfg," not in menu,
    "menu idle preference guard": "if(!up&&!dn&&!left&&!right&&!enter&&!commit)" in menu,
    "menu labels cached by language": "if(languageChanged)" in menu and "cachedLanguages[i]!=l+1" in menu and "cachedRowValues[i]==key" in menu,
    "menu preview cache": "p.same_activity(previewPrefs)&&lastGame==previewGame" in menu,
    "bounded string normalization": "char normalized[128]" in core and "std::less<>" in core,
    "bounded UTF-8 scratch buffer": "char buffer[257]" in core and "const size_t limit=std::min(max,s.size())" in core,
    "reused IPC buffer": plugin.count("auto& body=receiveBuffer")==2,
    "retired synchronous money helper": not re.search(r"\btotal_money\s*\(",(src/"vicehook.hpp").read_text()),
    "native budget maintained": "calls < 2" in (src/"scheduler.hpp").read_text(),
    "location native remains single": game.count("call(n::GET_ENTITY_COORDS")==1,
    "IPC poll maintained": "wait_any(500ms)" in plugin and "PeekNamedPipe" in plugin,
    "legacy mission safety retained": "general.bMissionMemory" in plugin and "general.bmissionmemory" in settings,
}
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} static guards (not compiled or executed C++)")
raise SystemExit(not all(checks.values()))
