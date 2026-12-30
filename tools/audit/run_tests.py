"""Run host-independent VicePresence 0.10.8 tests, retaining real command output."""
import argparse, os, subprocess, tempfile, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
os.chdir(ROOT)
p=argparse.ArgumentParser()
p.add_argument("--dll")
p.add_argument("--sanitizers",action="store_true")
a=p.parse_args()
logs=ROOT/"audit"/"rerun";logs.mkdir(parents=True,exist_ok=True)
failed=[]
def run(label,cmd,env=None):
    r=subprocess.run(cmd,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env)
    (logs/(label+".log")).write_text("$ "+" ".join(map(str,cmd))+"\nexit="+str(r.returncode)+"\n"+r.stdout,encoding="utf8")
    print(label, "PASS" if r.returncode==0 else "FAIL")
    if r.returncode:failed.append(label)
    return r.returncode==0
with tempfile.TemporaryDirectory(prefix="vicepresence-") as tmp:
    suites=["test","menu","extended","precision","locations","efficiency","hybrid","missions","mission_sampling","cleanup","refinement","threads","lifecycle","diagnostics","activities","presentation"]
    modes={"release":["-O2"]}
    if a.sanitizers:modes.update(asan=["-O1","-g","-fsanitize=address","-fno-omit-frame-pointer"],ubsan=["-O1","-g","-fsanitize=undefined","-fno-sanitize-recover=all"],tsan=["-O1","-g","-fsanitize=thread"])
    for mode,flags in modes.items():
        for suite in suites:
            out=str(Path(tmp)/(suite+"-"+mode))
            if run(suite+"-"+mode+"-build",["g++","-std=c++17","-Wall","-Wextra","-Werror","-Ithird_party","-Isrc","-pthread",*flags,"tests/"+suite+".cpp","-o",out]):
                run(suite+"-"+mode,[out])
    for check in sorted(Path("tests").glob("check_*.py")):
        run(check.stem,[sys.executable,str(check)])
    run("verify_sdk",[sys.executable,"tests/verify_sdk.py","sdk/vicehook-0.35.0"]+([a.dll] if a.dll else []))
raise SystemExit(bool(failed))
