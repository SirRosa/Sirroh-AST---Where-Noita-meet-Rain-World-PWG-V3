"""Isolated read-only commandlet, baseline/hash verification on entry and exit."""
from pathlib import Path
import os,sys,stat,subprocess,hashlib,json
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
B=Path(__file__).parent
R=B/"20261201-GP020D4-InheritedPayload02"
prior=B/"20261201-GP020D4-RemoteMotion01"
def safe(p):
    assert all(not q.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT for q in (p,*p.parents) if q.exists()),str(p)
def sha(p):
    safe(p)
    return hashlib.sha256(p.read_bytes()).hexdigest()
def idle():
    tasks=subprocess.check_output(["tasklist","/FO","CSV"],text=True)
    assert not any(n.lower() in tasks.lower() for n in ('"UnrealEditor.exe"','"UnrealEditor-Cmd.exe"','"UnrealBuildTool.exe"')),"UE/build occupied"
def check(m):
    bad=[k for k,v in m.items() if not (P/k).is_file() or sha(P/k)!=v.lower()]
    assert not bad,bad
idle()
safe(R);assert not R.exists()
receipt=json.loads((prior/"restoration.json").read_text())
assert receipt["C_files"]==66 and receipt["protected_saves"]==3 and receipt["shared"]==6 and receipt["project_metadata"]==705 and receipt["changed_metadata"]==[]
base=json.loads((prior/"baseline.json").read_text())
assert len(base["C"])==66 and len(base["saves"])==3 and len(base["shared"])==6 and len(base["meta"])==705
protected={**base["C"],**base["shared"],**base["saves"]}
check(protected)
assets=["Content/POIKit/Underground/Actors/BP_Pendulum.uasset","Content/POIKit/Underground/Actors/BP_Pushable_U_Crate.uasset","Plugins/AST_InteractionSystem/Content/Actors/PullPushObject.uasset"]
asset_hash={k:sha(P/k) for k in assets}
meta_before={k:sha(P/k) for k in base["meta"] if (P/k).is_file()}
assert meta_before==base["meta"],"metadata preflight drift"
print("PREFLIGHT C66 SAVE3 SHARED6 META705 ASSETS3",flush=True)
script=B/"D4-InspectInheritedPayload.py"
assert subprocess.check_output(["git","hash-object","--no-filters",str(script)],text=True).strip()=="ba6e70b70bd8d8fe7ab3d19fd40d51a9274f18d1"
R.mkdir()
root=R/"inspection-userdir";root.mkdir()
env=dict(os.environ,GP020_EXPECTED_SAVED=str(root/"Saved"),GP020_RESULT=str(R))
args=[r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe",str(P/"AST_V1_18.uproject"),"-run=PythonScript","-Script="+script.as_posix(),"-UserDir="+str(root),"-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer","-unattended","-nullrhi","-nosound","-nosplash","-SCCProvider=None","-stdout","-FullStdOutLogOutput","-abslog="+str(R/"inspect-ue.log"),"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]
(R/"inspect-launch.json").write_text(json.dumps(args,indent=2))
code=-1
try:
    with (R/"inspect-stdout.log").open("wb") as f:
        q=subprocess.Popen(args,cwd=P,env=env,stdout=f,stderr=subprocess.STDOUT)
        print("INSPECT_PID",q.pid,flush=True)
        try:code=q.wait(timeout=240)
        finally:
            if q.poll() is None:q.kill();q.wait()
finally:
    check(protected);check(asset_hash)
    actual={str(x.relative_to(P)):sha(x) for x in (P/"Saved/SaveGames").rglob("*") if x.is_file()}
    assert actual=={str(Path(k)):v for k,v in base["saves"].items()}
    meta_after={k:sha(P/k) for k in meta_before if (P/k).is_file()}
    changed=[k for k in meta_before if meta_after.get(k)!=meta_before[k]]
    result=dict(exit=code,C_files=66,saves=3,shared=6,asset_hashes=asset_hash,metadata_count=len(meta_before),metadata_changed=changed,descriptor=(R/"scs-descriptors.json").is_file())
    (R/"inspection-receipt.json").write_text(json.dumps(result,indent=2))
    print("INSPECT_RECEIPT",json.dumps(result),flush=True)
    idle()
sys.exit(code if code else (0 if result["descriptor"] and not changed else 2))
