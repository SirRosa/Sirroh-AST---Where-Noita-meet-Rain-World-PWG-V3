"""Stage exact D4 startup trace candidate; reuse D4 protected build transaction."""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D4-SPTraceBuild01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261201-GP020D4-CostBuild01"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="91e8806f6f6c54ffe1ec1cddca4a03f9a92bb397"
assert hashlib.sha256((old/"candidate.json").read_bytes()).hexdigest()=="21b4ce51bcaa18d03d020374018c716a2e7fe13173cbb639f164204cec77be4a"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==11
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.h": "98f5163ebd5cac4d64c12bcb3f57ee1a497a6e61",
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.cpp": "6fc47a4ef610c4c0ad5b5872c60d726673c12644"
}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
assert src.count("9a3f4d4499c86f4ff1464ad59f73de1f862ed7b2")==1
src=src.replace("9a3f4d4499c86f4ff1464ad59f73de1f862ed7b2",payload["commit"])
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
assert src.count("assert len(pin)==11")==1
src=src.replace("assert len(pin)==11","assert len(pin)==13").replace("STAGED_11_EXACT_BLOBS","STAGED_13_EXACT_BLOBS")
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
