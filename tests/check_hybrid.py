"""Static guards only. No C++ compilation, game calls or DLL execution."""
from pathlib import Path
src=Path("src")
p=(src/"plugin.cpp").read_text()
g=(src/"game.hpp").read_text()
v=(src/"vicehook.hpp").read_text()
a=(src/"vehicle_fallback.hpp").read_text()
def between(s,left,right):return s[s.index(left):s.index(right,s.index(left)+len(left))]
cb=between(p,"static void VISE_CALL on_event","void bind_events")
worker=between(p,"void resolve_addon_name","static void VISE_CALL on_event")
request=between(p,"static bool request_addon_name","void resolve_addon_name")
checks={
 "ABI 1.3 sized before optional pointers": "abi_minor>=3" in g and "offsetof(vise_host_api_v1,unsubscribe_event)" in g,
 "event gated before user dereference": cb.index("TickGate::Scope")<cb.index("static_cast<State*>"),
 "event callback bounded mailbox only": "fetch_or" in cb and not any(x in cb for x in ("invoke_native","Json","mu.","on_events","Clock::now","std::string(")),
 "explicit topics (no wildcard)": '"*"' not in (src/"events.hpp").read_text(),
 "partial subscriptions retained and removed": "eventRegistered[i]=true" in p and "unsubscribe_event(host->ctx,eventHandles[i])" in p,
 "gate closes before unregister": p.index("gate.live.store(nullptr)")<p.index("s->unbind_events()")<p.index("s->host->unregister_tick"),
 "event bursts coalesced": "eventRefreshAt=t0+250ms" in p and "eventInbox.exchange(0" in p,
 "adaptive fallback only after observed hints": "observedEvents&hint" in g and "if(!opt.adaptive) return ms" in g.replace("if (!opt.adaptive)","if(!opt.adaptive)"),
 "expensive flow query and mission event subscriptions removed": "getFlowState" not in p and "mission_started" not in (src/"events.hpp").read_text(),
 "legacy query timeout backoff": "missionEarliest=now+60s" in g and "legacy_mission()" in p,
 "legacy build verification retained": "supported_build" in p and "ReadProcessMemory" in p,
 "flow query consumes cooperative budget slot": "++budget.calls;const auto start=Clock::now();" in g,
 "no flow enumeration or mutation": all(x not in p for x in ("getFlowActiveNodes(","setFlowRunning(","flowRun(")),
 "fixed four-way model cache": "std::array<std::array<ModelMemo,4>,16>" in g,
 "no native model name query without label provider": "carName[0]&&hooks.label" in g,
 "worker-only add-on catalogue, bounded JSON": worker.count('readAddonCatalog("addon-vehicle"')==2 and "addonCatalogLimit=64*1024" in a,
 "fallback tick handoff never waits": "std::try_to_lock" in request and "addonRequest.store" in request and "readAddonCatalog(" not in request,
 "SDK gated to 0.35+": "hookVersion()>=0x00002300u" in p,
 "fallback only for missing name": "else if(!carName[0]&&hooks.vehicleFallback)" in g,
 "no dormant external catalogues": not (src/"region_index.hpp").exists() and not (src/"vehicle_catalog.hpp").exists(),
}
for name,ok in checks.items():print(("PASS " if ok else "FAIL ")+name)
print(f"{sum(checks.values())}/{len(checks)} static hybrid guards")
raise SystemExit(not all(checks.values()))
