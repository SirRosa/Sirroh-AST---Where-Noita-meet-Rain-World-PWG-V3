"""Stage exact D4 startup trace candidate; reuse D4 protected build transaction."""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D4-SPGateBuild01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261201-GP020D4-SPTraceBuild01"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="887075fd140b4b1e0cbe255e9403f7e5a9fe078b"
assert hashlib.sha256((old/"candidate.json").read_bytes()).hexdigest()=="8d06a1bc86d241b88091ce28775ea6fa697a190db00cf1753d9355490894491d"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==13
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.h": "cf06078aa66eb3989c7d01f70c4e544b1975f99f",
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.cpp": "4b6774f8bf78406716f67b1d94cab747c7d72774"
}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
assert src.count("91e8806f6f6c54ffe1ec1cddca4a03f9a92bb397")==1
src=src.replace("91e8806f6f6c54ffe1ec1cddca4a03f9a92bb397",payload["commit"])
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
assert src.count("assert len(pin)==13")==1
compile(src,"d4-build-restore","exec")
print("EXACT_13_SOURCE_PINS_VALIDATED",payload["commit"],flush=True)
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
