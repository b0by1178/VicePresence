"""Source-only checks; do not execute or compile C++."""
from pathlib import Path
p=Path("src/plugin.cpp").read_text()
d=Path("src/diag.hpp").read_text()
ini=Path("dist/VicePresence.ini").read_text()
s=Path("src/settings.hpp").read_text()
def part(start,end):
    a=p.index(start);return p[a:p.index(end,a+len(start))]
wait=part("void wait_config(","void wait_any(")
flush=part("void flush_log(","void run() noexcept")
session=part("void run_session(","static State* state")
diag=part("// Raw diagnostics","if (!enabled)")
checks={
 "independent opt-in flags, default off": "ring.on.store(p[Log]||p[Perf]);" in p and "bLog = 0" in ini and "bPerf = 0" in ini,
 "startup and successful saves report effective flags": "diagnosticos al inicio (bLog=" in p and "ajustes guardados (bLog=" in p,
 "flush before first Discord connection": session.index("flush_log(true)")<session.index("if (!connected)"),
 "reconnect services queued logs without changing deadline": "deadline=Clock::now()+d" in wait and "drain_report();" in wait and "flush_log();" in wait and "std::min(deadline,now+1s)" in wait,
 "disabled diagnostics preserve long wait": "!ring.on.load" in wait and "!logBatch.pending()" in wait,
 "failed batch remains bounded and is retained": "if (!pending()) text=ring.drain()" in d and "if (!append(std::string_view(text))) return false;" in d and "capacity = 64" in d,
 "write confirmation after stream close": flush.index("f.close()")<flush.index("diagnosticNotice.store(status)") and "return bool(f);" in flush,
 "retry even after disabling": "if(ok&&retrying&&!ring.on.load" in flush,
 "weather log independent of Discord ACK; details require full logging": "if((diagLog||(diagPerf&&filter.weather))&&enabled)" in diag and "if(diagLog)" in diag and "weather raw=" in diag and session.index("// Raw diagnostics")<session.index("if (!connected)"),
 "privacy filtering before raw diagnostics": "filter.input(raw,timer)" in diag and "!input.snap.discreet&&input.snap.mode==Mode::Playing" in diag,
 "acknowledged Discord payload opt-in": "if(workerPrefs.values[Log]&&current())" in session,
 "short first report and normal 30s window": "s.firstPerfWindow?5s:30s" in p and "firstPerfWindow=true" in p,
 "menu describes save and independent log": "Mide rendimiento y crea el log. S guarda." in s and "Registra actividad. S guarda." in s,
}
for name,ok in checks.items():print("PASS" if ok else "FAIL",name)
print(f"{sum(checks.values())}/{len(checks)} source guards")
raise SystemExit(not all(checks.values()))
