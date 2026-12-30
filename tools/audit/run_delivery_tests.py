"""Reproduce release and selected sanitizer runs for 0.10.8. Pass sanitizers to run the latter."""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import os, subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]
os.chdir(root)
modes={"release":["-O2"]}
suites=["test","menu","extended","precision","locations","efficiency","hybrid","missions","mission_sampling","cleanup","refinement","threads","lifecycle","diagnostics","activities","presentation"]
jobs=[(suite,"release",modes["release"]) for suite in suites]
def execute(job):
    suite,mode,flags=job
    logs=root/"audit"/("tests" if mode=="release" else "sanitizers")
    logs.mkdir(parents=True,exist_ok=True) # source-only ZIP may omit empty directories
    with tempfile.TemporaryDirectory(prefix="vp108-test-") as tmp:
        exe=Path(tmp)/suite
        cmd=["g++","-std=c++17","-Wall","-Wextra","-Werror","-Ithird_party","-Isrc","-pthread",*flags,"tests/"+suite+".cpp","-o",str(exe)]
        cp=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        run_env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0:halt_on_error=1", UBSAN_OPTIONS="halt_on_error=1", TSAN_OPTIONS="halt_on_error=1")
        out="$ "+" ".join(cmd)+"\nbuild exit="+str(cp.returncode)+"\n"+cp.stdout
        if cp.returncode==0:
            rp=subprocess.run([str(exe)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,env=run_env,timeout=120)
            out+="run exit="+str(rp.returncode)+"\n"+rp.stdout
            rc=rp.returncode
        else: rc=cp.returncode
        (logs/(suite+("-"+mode if mode!="release" else "")+".log")).write_text(out)
        return suite,mode,rc,out[-450:]
if len(sys.argv)>1:
    jobs=[]
    for suite in ["cleanup","diagnostics","activities","locations","mission_sampling","refinement","menu","lifecycle","threads","presentation"]:
        jobs.append((suite,"asan-ubsan",["-O1","-g","-fsanitize=address,undefined","-fno-omit-frame-pointer","-fno-sanitize-recover=all","-no-pie"]))
    for suite in ["threads","lifecycle"]:
        jobs.append((suite,"tsan",["-O1","-g","-fsanitize=thread","-fno-omit-frame-pointer","-no-pie"]))
failed=[]
with ThreadPoolExecutor(max_workers=3 if len(sys.argv)==1 else 2) as pool:
    for future in as_completed([pool.submit(execute,j) for j in jobs]):
        suite,mode,rc,tail=future.result()
        print(f"{suite} {mode}: {'PASS' if not rc else 'FAIL'}",flush=True)
        if rc:
            failed.append((suite,mode))
            print(tail,flush=True)
print(f"{len(jobs)-len(failed)}/{len(jobs)} suites passed",flush=True)
sys.exit(bool(failed))
