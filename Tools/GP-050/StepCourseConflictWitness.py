"""Read-only process provenance for the existing fail-closed slot check.
Records only executable name, PID, parent PID and executable path for matching
processes; no command-line content, no process termination, no guard exceptions.
"""
import json,subprocess
def witness(pids):
    ids=sorted({int(p) for p in pids if str(p).isdigit() and int(p)>0})
    if not ids:return []
    clause=" OR ".join("ProcessId = "+str(p) for p in ids)
    cmd="Get-CimInstance Win32_Process -Filter '"+clause+"' | Select-Object Name,ProcessId,ParentProcessId,ExecutablePath | ConvertTo-Json -Compress"
    try:
        r=subprocess.run(["powershell.exe","-NoProfile","-NonInteractive","-Command",cmd],capture_output=True,text=True,timeout=4)
        if r.returncode:return [{"status":"unavailable","pids":ids}]
        rows=json.loads(r.stdout) if r.stdout.strip() else []
        if isinstance(rows,dict):rows=[rows]
        # Never record full paths: engine/K2CI/runtime category only.
        out=[]
        for row in rows:
            p=(row.get("ExecutablePath") or "").replace("\\","/").lower()
            scope="PWG" if p.startswith("d:/pwg/") else "UE" if "/ue_5.8/" in p else "K2CI" if p.startswith("d:/k2c") else "other" if p else "unknown"
            out.append(dict(pid=row["ProcessId"],parent=row["ParentProcessId"],name=row["Name"],scope=scope))
        return out+[{"pid":x,"status":"exited_or_unavailable"} for x in ids if x not in {r["pid"] for r in out}]
    except (OSError,ValueError,subprocess.TimeoutExpired):
        return [{"status":"unavailable","pids":ids}]
if __name__=="__main__":
    import sys
    print(json.dumps(witness(sys.argv[1:])))
