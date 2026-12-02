# Pinned D9 CP91 generator, exact 83 generated files. No modifications
# to peer sources beyond their own disposable generator. Never native deploy.
import json,subprocess,sys
from pathlib import Path
peer=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
h=Path(sys.argv[3]).resolve();rig=Path(sys.argv[4]).resolve()
def git(*args):
    return subprocess.check_output(["git","-C",str(peer),*map(str,args)],text=True).strip()
if git("rev-parse","HEAD")!="6aac8003af66e38e110267cede2b863597cc24cb":raise SystemExit("peer pin mismatch")
m=peer/"Docs/Stages/GP-020/Tasks/GP-020-D/J3-D9-CP91-LocalVisualManifest.json"
g=peer/"Tools/GP-020/D/J3LocalVisualReview/prepare.py"
if git("hash-object",m)!="ef34b4ce2c5be8b45d1e0752c54d1790b8d290d5" or git("hash-object",g)!="b615c2331e63c6905de57f9d10b2a42cc821608a":raise SystemExit("peer manifest/generator pin mismatch")
subprocess.check_call([sys.executable,str(g),str(out),str(h),str(rig)],cwd=peer)
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83 or any(git("hash-object",peer/x["path"])!=x["blob"] for x in rows):raise SystemExit("exact CP91 manifest mismatch")
print("H_LOCAL_VISUAL_EXACT_CP91_83_READY")
