"""Run from Prune after build.ps1 -Tests -Output build/Prune.exe.
Use --video to include independent video captures. Only one --verify instance
can run at once. Do not run this while another validation is in progress.
"""
import os,sys,json,hashlib,time,subprocess as sp
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/"verification/living"
env=dict(os.environ,PRUNE_OFFSCREEN="1",PRUNE_TEST_BUILD="1",PRUNE_LIVING_CHECK="1",PYTHONUTF8="1")
def main():
    out.mkdir(parents=True,exist_ok=True)
    path=root/"build/Prune.exe"
    manifest={"sha256":hashlib.sha256(path.read_bytes()).hexdigest(),"checks":{}}
    if "--retry" in sys.argv:
        prior=json.loads((out/"checks.json").read_text(encoding="utf8"))
        if prior["sha256"]!=manifest["sha256"]:raise SystemExit("Binary changed. Re-run all checks.")
        manifest=prior
    def run(name,args):
        if "--retry" in sys.argv and name in manifest["checks"]:
            previous=manifest["checks"][name]
            if previous["returncode"]==0:return
            manifest.setdefault("previous_failures",[]).append([name,previous])
            (out/(name+".txt")).replace(out/(name+"-initial.txt"))
        start=time.perf_counter()
        try:
            p=sp.run([sys.executable,"-B","-u",*args],cwd=root,env=env,stdout=sp.PIPE,stderr=sp.STDOUT,
                     encoding="utf-8",errors="replace",timeout=165)
            log=p.stdout.replace(str(root),".")
            rc=p.returncode
        except sp.TimeoutExpired:
            log="timeout";rc=124
        (out/(name+".txt")).write_text(log,encoding="utf8")
        manifest["checks"][name]={"returncode":rc,"seconds":round(time.perf_counter()-start,2)}
        (out/"checks.json").write_text(json.dumps(manifest,indent=2),encoding="utf8")
        print(name,rc,log.strip()[-215:],flush=True)
        if rc==124:raise RuntimeError("timeout in "+name)
    if "--video" in sys.argv:
        for name in ("record_discovery21","record_living","record_playground"):
            run(name,["tools/"+name+".py"])
        for left in (False,True):
            run("home_left" if left else "home_right",["-c",
                "import pathlib,sys;sys.path.insert(0,'tools');import world_capture as x,record_world as r;"
                "x.OUT=pathlib.Path('verification/living').resolve();s=r.prepare();"
                "r.threshold(s,"+str(left)+");s.close()"])
    for name in ("terrain_motion_test","terrain_pacing_test","terrain_clocks_test","world_join_test","world_vine_test","terrain_live_test"):
        run(name,["tests/"+name+".py"])
    if not all(c['returncode']==0 for c in manifest["checks"].values()):raise SystemExit(1)
if __name__=="__main__":main()