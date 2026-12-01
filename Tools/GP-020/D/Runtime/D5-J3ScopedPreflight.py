from pathlib import Path
import hashlib,json,subprocess,stat
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
R=Path(__file__).parent/"20261130-GP020C-01"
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
    # Project-specific guard, only the explicitly verified disjoint ATI pilot
    # is allowed to coexist. Never ignore an unknown or same-project editor,
    # active UBT or unidentifiable command line.
    cmd="Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor|UnrealEditor-Cmd|UnrealBuildTool)\\.exe$' -or ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -match 'UnrealBuildTool')} | Select-Object ProcessId,Name,CommandLine | ConvertTo-Json -Compress"
    raw=subprocess.check_output(["powershell","-NoProfile","-Command",cmd],text=True).strip()
    if not raw:return
    rows=json.loads(raw);rows=[rows] if isinstance(rows,dict) else rows
    approved=r'"D:\0 Sirro\ATI-H1-20261201\Pilot\ATIH1.uproject"'.lower()
    for r in rows:
        line=(r.get("CommandLine") or "").lower()
        assert r["Name"].lower() in ("unrealeditor.exe","unrealeditor-cmd.exe") and approved in line and str(P).lower() not in line,("PROJECT_BUILD_CONFLICT",r["ProcessId"],r["Name"])
        print("DISJOINT_ATI_EDITOR_OBSERVED",r["ProcessId"],flush=True)
if __name__=="__main__":
    idle()
    saves=guard()
    candidate=json.loads((A/"candidate.json").read_text())
    assert len(candidate)==64 and all(sha(P/k)==v.lower() for k,v in candidate.items()),"A candidate drift"
    assert sha(A/"candidate.json")=="e1ed25067372beba81026e114b184d7c467f967277d752d3746a1d4cfa8af128"
    (R/"preflight.json").write_text(json.dumps({"candidate":candidate,"saves":saves,"manifest":sha(A/"candidate.json"),"ue_idle":True},indent=2))
    print("GP020C_PREFLIGHT_OK 64/64 3/3 UE idle",flush=True)