"""Source-only audit: Python/static data checks, never builds or executes C++."""
import os
import subprocess
import sys
from pathlib import Path

root=Path(__file__).resolve().parents[2]
os.chdir(root)
env=dict(os.environ,PYTHONDONTWRITEBYTECODE="1")
out=root/"audit"
out.mkdir(exist_ok=True)
checks=[(p.stem,[str(p)]+(["--report"] if p.stem=="check_locations" else []))
        for p in sorted(Path("tests").glob("check_*.py"))]
checks.append(("verify_sdk",["tests/verify_sdk.py","sdk/vicehook-0.35.0"]))
fail=[]
for name,args in checks:
    result=subprocess.run([sys.executable,*args],env=env,stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT,text=True,encoding="utf-8",errors="replace")
    (out/(name+".log")).write_text(result.stdout,encoding="utf-8")
    print(f'{name}: {"PASS" if result.returncode==0 else "FAIL"}',flush=True)
    if result.returncode:
        fail.append(name)
        print(result.stdout,flush=True)
print(f"Source-only checks: {len(checks)-len(fail)}/{len(checks)}; C++ compiled/executed: 0")
raise SystemExit(bool(fail))
