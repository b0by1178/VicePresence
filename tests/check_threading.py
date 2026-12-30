"""VicePresence 0.10.1: static check of what the game thread (ViceHook tick) may do.

Usage, from the project root:  python tests/check_threading.py

plugin.cpp needs windows.h, so it is not compiled for the Linux tests. This script reads it and
checks the rules the code comments promise, with file:line output:
  1. Every function the tick reaches inside State (on_tick, save, publish, apply_runtime,
     diag_header, mission) never blocks on a mutex: no lock_guard/scoped_lock, no unique_lock
     without std::try_to_lock, no .lock(), no condition-variable wait, no join, no sleep.
  2. None of them writes files or touches the Discord pipe (ofstream, WriteFile, ReadFile,
     CreateFileW, MoveFileExW, write_prefs, store, flush_log, Pipe).
  3. The heartbeat is stored on every tick: in on_tick, right after the stop check and before
     the should_sample() gate, at the top level of the try block (not inside an if).
  4. on_tick enters the static TickGate before it dereferences the user pointer.
Exit code 0 = all rules hold.
"""
import re
import sys
from pathlib import Path

path = Path("src/plugin.cpp")
text = path.read_text(encoding="utf-8")
lines = text.splitlines()
problems = []


def body(name):
    """(first line, last line, text) of the State member function 'name' (1-based lines)."""
    pat = re.compile(r"^\s+(?:static\s+)?(?:void|bool|int)\s+(?:VISE_CALL\s+)?" + name + r"\(")
    for i, l in enumerate(lines):
        if pat.search(l):
            depth, started = 0, False
            for j in range(i, len(lines)):
                depth += lines[j].count("{") - lines[j].count("}")
                started = started or "{" in lines[j]
                if started and depth == 0:
                    return i + 1, j + 1, "\n".join(lines[i:j + 1])
    return None


game_thread = ["on_tick", "save", "publish", "apply_runtime", "diag_header", "mission", "legacy_mission", "mission_result", "on_event", "request_addon_name", "refresh_weather"]
blocking = [
    (r"lock_guard<", "lock_guard (blocking lock)"), (r"scoped_lock", "scoped_lock (blocking lock)"),
    (r"unique_lock<[^>]*>\s*\w+\((?![^)]*try_to_lock)[^)]*\)", "unique_lock without try_to_lock"),
    (r"\.lock\(\)", ".lock()"), (r"\bwait(_for|_until)?\(", "wait"), (r"\.join\(\)", "join"),
    (r"sleep_for|Sleep\(", "sleep"), (r"WaitForSingleObject", "WaitForSingleObject"),
    (r"push\([^;]*,\s*true\)", "LogRing::push(..., true) (waits for the ring)"),
    (r"\bnote\(", "note() (LogRing::push with wait=true)"),
]
io = [(r"ofstream|ifstream", "file stream"), (r"\bWriteFile\b|\bReadFile\b|CreateFileW|MoveFileExW", "Win32 file/pipe I/O"),
      (r"write_prefs\(|(?<![.\w])store\(|flush_log\(", "disk write helper"), (r"\bpipe\.|Pipe\b", "Discord pipe")]
for name in game_thread:
    found = body(name)
    if not found:
        print(f"{path}: {name}: not present in this version")
        continue
    a, b, src = found
    print(f"{path}:{a}-{b} {name}")
    for k, l in enumerate(src.splitlines()):
        code = l.split("//")[0]
        for rx, what in blocking + io:
            if re.search(rx, code):
                problems.append(f"{path}:{a + k}: {name}: {what}: {l.strip()}")

# 3. heartbeat on every tick
a, b, src = body("on_tick")
body_lines = src.splitlines()
hb = [k for k, l in enumerate(body_lines) if "heartbeat.store(" in l]
gate = [k for k, l in enumerate(body_lines) if "should_sample(" in l]
stop = [k for k, l in enumerate(body_lines) if "s.stop.load" in l]
deref = [k for k, l in enumerate(body_lines) if "static_cast<State*>(user)" in l]
scope = [k for k, l in enumerate(body_lines) if "TickGate::Scope" in l]
if len(hb) != 1 or not gate or not stop:
    problems.append(f"{path}: on_tick: expected one heartbeat.store, found {len(hb)}")
else:
    k = hb[0]
    depth = sum(l.count("{") - l.count("}") for l in body_lines[:k])
    if not (stop[0] < k < gate[0]):
        problems.append(f"{path}:{a + k}: heartbeat not between the stop check and should_sample()")
    if depth != 2:  # function body + try block
        problems.append(f"{path}:{a + k}: heartbeat at brace depth {depth} (expected 2: inside try, not inside a condition)")
    print(f"{path}:{a + k}: heartbeat.store (stop check at line {a + stop[0]}, should_sample at line {a + gate[0]}, brace depth {depth})")
# 4. gate before deref
if not scope or not deref or scope[0] > deref[0]:
    problems.append(f"{path}: on_tick: TickGate::Scope must come before the State dereference")
else:
    print(f"{path}:{a + scope[0]}: TickGate::Scope entered before the State dereference at line {a + deref[0]}")
# Every mutex acquisition in the file, for the record.
for i, l in enumerate(lines, 1):
    if re.search(r"lock_guard<|unique_lock<|scoped_lock", l.split("//")[0]):
        print(f"{path}:{i}: lock: {l.strip()[:140]}")
for p in problems:
    print("PROBLEM", p)
print(("FAIL " if problems else "PASS ") + f"game-thread rules: {len(game_thread)} functions checked, {len(problems)} problems")
sys.exit(1 if problems else 0)
