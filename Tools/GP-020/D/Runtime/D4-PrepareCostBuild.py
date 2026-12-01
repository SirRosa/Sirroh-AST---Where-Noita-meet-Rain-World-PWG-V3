"""Stage exact D4 cost/reconciliation candidate; reuse D4 protected build transaction."""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D4-CostBuild01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261201-GP020D4-BootstrapBuild01"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="9a3f4d4499c86f4ff1464ad59f73de1f862ed7b2"
assert hashlib.sha256((old/"candidate.json").read_bytes()).hexdigest()=="d1883e7f51042d7d58f3d07f3638c9dd1d0f18e74591c0a84a29d5600a66ef20"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==11
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp": "56a9fafcfdbf5dbe0c0b57763a541d1ac8d18ea3",
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.cpp": "fc9ec825b6f682ca6c618e0850832ac9af3d6c5d",
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl": "e02a07433df2dc2f054361443bb6a9e285e67f8b"
}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
assert src.count("430f83bcb037c96b8b2eff25913ea9e81fb5173e")==1
src=src.replace("430f83bcb037c96b8b2eff25913ea9e81fb5173e",payload["commit"])
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
compile(src,"d4-build-restore","exec")
print("EXACT_11_SOURCE_PINS_VALIDATED",payload["commit"],flush=True)
if a.execute:
    target=root/a.run
    target.mkdir(exist_ok=False)
    shutil.copytree(old/"Stage",target/"Stage")
    for k,b in replacement.items():
        (target/"Stage"/k).write_bytes(b)
    assert all(blob((target/"Stage"/k).read_bytes())==v for k,v in pins.items())
    (target/"source-pins.json").write_text(json.dumps(pins,indent=2),encoding="utf-8")
    (target/"build_restore.py").write_text(src,encoding="utf-8")
    sys.exit(subprocess.call([sys.executable,"-B","-u",str(target/"build_restore.py")]))
