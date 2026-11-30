from pathlib import Path
import hashlib,json,subprocess,stat
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
R=Path(__file__).parent
A=P/"Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-K05/GP-010-F"
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def safe(path):
    assert all(not q.lstat().st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT for q in (path,*path.parents) if q.exists()),str(path)
def guard():
    for path in (P,R):safe(path)
    saves=json.loads((A/"production-before.json").read_text())
    actual={str(x.relative_to(P)):sha(x) for x in (P/"Saved/SaveGames").rglob("*") if x.is_file()}
    assert actual=={s["path"]:s["sha256"].lower() for s in saves} and len(actual)==3
    return actual
def idle():
    tasks=subprocess.check_output(["tasklist","/FO","CSV"],text=True)
    assert not any(n.lower() in tasks.lower() for n in ('"UnrealEditor.exe"','"UnrealEditor-Cmd.exe"','"UnrealBuildTool.exe"')),"UE/build occupied"
if __name__=="__main__":
    idle()
    saves=guard()
    candidate=json.loads((A/"candidate.json").read_text())
    assert len(candidate)==64 and all(sha(P/k)==v.lower() for k,v in candidate.items()),"A candidate drift"
    assert sha(A/"candidate.json")=="e1ed25067372beba81026e114b184d7c467f967277d752d3746a1d4cfa8af128"
    (R/"preflight.json").write_text(json.dumps({"candidate":candidate,"saves":saves,"manifest":sha(A/"candidate.json"),"ue_idle":True},indent=2))
    print("GP020C_PREFLIGHT_OK 64/64 3/3 UE idle",flush=True)
