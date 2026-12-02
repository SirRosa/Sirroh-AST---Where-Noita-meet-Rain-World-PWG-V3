# Reuse exact D8-generated CP85 R02 source (82 pinned paths).
# No live project operations; this script runs only in disposable CI workspace.
import json,subprocess,sys
from pathlib import Path
d8=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
h=Path(sys.argv[3]).resolve();rig=Path(sys.argv[4]).resolve()
def git(*args):return subprocess.check_output(["git","-C",str(d8),*map(str,args)],text=True).strip()
if git("rev-parse","HEAD")!="5acd07505031f7057f78d9e8c6782982d8ad39c2":raise SystemExit("D8 exact source")
# CP85 manifest.py emits actual candidate rows and validates every transform.
source=d8/"Tools/GP-020/D/J3AttachedNativeRepair/manifest.py"
if git("hash-object",source)!="5c74d8da8cbb8ee9df3d4c1ac59df759fb9a6b7c":raise SystemExit("generator pin")
log=subprocess.check_output([sys.executable,str(source),str(out),str(h),str(rig)],cwd=d8,text=True)
rows=[json.loads(line[len("CP85_ROW "):]) for line in log.splitlines() if line.startswith("CP85_ROW ")]
# The final manifest was committed after the generator source; use explicit
# independently pinned manifest file fetched in its own exact sparse checkout.
manifest=Path(sys.argv[5]).resolve()
if git("hash-object",manifest)!="38ccb4ff60301d338bfa0e8578fc80417adfa4ed":raise SystemExit("manifest pin")
want=json.loads(manifest.read_text(encoding="utf-8"))["files"]
if len(rows)!=82 or {x["path"]:x for x in rows}!={x["path"]:x for x in want}:raise SystemExit("R02 generated manifest mismatch")
print("H_NP5_EXACT_R02_82_PATHS_READY")

peer=Path(sys.argv[6]).resolve()
if git("hash-object",peer/"Tools/GP-020/D/J3AttachedNPCompactReview/NPCompact32.h")!="f0a72542534cc727e2bba8adc1618ec00ffe1e11":raise SystemExit("CP87 exact packer pin")
print("H_NP5_PEER_CP87_PACKER_READY")

# Alternate support experiment ONLY. The original verified R02 generator,
# fixture.h, source manifest and NP5 executable remain byte-identical.
# This sibling header is not a native candidate and is never deployed.
src=out/"generated/fixture.h"
s=src.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("support-only fixture anchor mismatch: "+a)
    s=s.replace(a,b)
once("bool hold=false)", "bool hold=false,uint16_t overhead=60,float hostX=0,float clientX=400)")
once("for(int row:{2,60})", "for(int row:{2,int(overhead)})")
once("w.capsule(k(1),{0,160}", "w.capsule(k(1),{hostX,160}")
once("w.capsule(k(2),{400,160}", "w.capsule(k(2),{clientX,160}")
(out/"generated/support_fixture.h").write_bytes(s.encode("utf-8"))
print("H_SUPPORT_ALTERNATE_FIXTURE_ONLY_READY")
