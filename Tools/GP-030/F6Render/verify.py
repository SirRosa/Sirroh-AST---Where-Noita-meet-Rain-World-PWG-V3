from pathlib import Path
import json, subprocess, sys, tempfile
import review
import run
ROOT=Path(__file__).resolve().parents[3]
T="Tools/GP-030/F6Render/"
P="Plugins/AST_PWGv3/Source/AST_PWGv3/Private/WorldField/"
def git(*args):return subprocess.check_output(["git",*args],cwd=ROOT)
def raw(path):return git("show","HEAD:"+path)
def demand(ok,why):
    if not ok:raise RuntimeError(why)
manifest=json.loads(raw(T+"manifest.json"));head=git("rev-parse","HEAD").decode().strip()
fixture=raw(P+"PWGv3TerrainF6Fixture.h").decode()
prior=raw("Tools/GP-030/F6/Fixture.h").decode()
expected=prior[prior.index("enum class Shape"):prior.index("using Unit=")].replace("F6_CHECK(c);","if(!c)return {};")
expected=expected[:expected.index("inline std::unique_ptr<FieldStore> makeStore")]+expected[expected.index("inline std::vector<Edit> edits"):]
demand(expected in fixture,"accepted F6 mask parity")
for path,h in manifest["local_source"].items():demand(run.blob(raw(path))==h,"manifest source "+path)
demand(len(manifest["local_source"])==12,"local scope")
for name,h in manifest["retained_tools"].items():demand(run.blob(raw("Tools/GP-030/A3/"+name))==h,"retained tool "+name)
mode=raw(P+"PWGv3TerrainA3GameMode.cpp").decode()
native=raw(P+"PWGv3TerrainF6Preview.h").decode()
demand(mode.index("if(!IsIsolatedPreview(GetWorld(),Why))")<mode.index('TEXT("GP030F6")'),"opt-in guard")
demand('TEXT("GP030A3")' in mode and "NM_Standalone" in mode and "wrong_saved_root" in mode,"A3 guard")
demand("Preview.Apply(" in native and "FScreenshotRequest::RequestScreenshot" in native and "Preview.InvalidateIfStale" in native and "CollectGarbage" in native,"existing preview, native capture, teardown")
with tempfile.TemporaryDirectory() as d:
    dst=Path(d)
    for name in ("run.py","review.py","manifest.json"):(dst/name).write_bytes(raw(T+name))
    for name in manifest["retained_tools"]:(dst/name).write_bytes(raw("Tools/GP-030/A3/"+name))
    payload={"commit":head,"files":{path:{"sha":h,"text":raw(path).decode()} for path,h in manifest["local_source"].items()}}
    payload_file=dst/"source-payload.json";payload_file.write_text(json.dumps(payload),encoding="utf-8")
    cmd=[sys.executable,str(dst/"run.py"),"--tested-sha",head,"--preflight-only"]
    subprocess.run(cmd,check=True)
    for mutation in ("wrong-commit","wrong-blob","missing-file","extra-file"):
        bad=json.loads(json.dumps(payload));path=next(iter(bad["files"]))
        if mutation=="wrong-commit":bad["commit"]="0"*40
        elif mutation=="wrong-blob":bad["files"][path]["text"]+=" "
        elif mutation=="missing-file":del bad["files"][path]
        else:bad["files"]["unexpected"]={"sha":"0"*40,"text":"x"}
        payload_file.write_text(json.dumps(bad),encoding="utf-8")
        demand(subprocess.run(cmd,capture_output=True).returncode!=0,"accepted bad payload "+mutation)
print("F6 R01 EXACT SOURCE AND PREFLIGHT PASS")
out=subprocess.check_output([str(Path(sys.argv[1]).resolve())],text=True);print(out,end="")
rows=[line.split() for line in out.splitlines() if line.startswith("R01 ")]
demand(len(rows)==4 and "F6_RENDER_LIFECYCLE PASS 4/4" in out,"new lifecycle tests")
seen=set()
for _,n,shape,removed,runs,before,after in rows:
    case=shape+n;demand(case in review.CASES and case not in seen,"unexpected case");seen.add(case)
    want=review.CASES[case];digest,_=review.expectation(case)
    demand((int(removed),int(runs),int(before),int(after))==(want[2],want[4],*digest),"independent digest/geometry cross-check "+case)
print("F6 R01 INDEPENDENT PYTHON DIGEST CROSSCHECK PASS 4/4")
review.selftest()
