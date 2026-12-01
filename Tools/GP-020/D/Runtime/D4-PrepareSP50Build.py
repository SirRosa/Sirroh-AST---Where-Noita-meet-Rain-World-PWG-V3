"""Stage exact D4 startup trace candidate; reuse D4 protected build transaction."""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D4-SP50Build01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261201-GP020D4-SPGateBuild01"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="388ba348cf4a677bb0b0efbd1b6cde72295578bd"
assert hashlib.sha256((old/"candidate.json").read_bytes()).hexdigest()=="2463315ff1ff3389848fc078bc452f9f21b9b5d952252320834e21507323923b"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==13
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
  "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3D4SPTraceSubsystem.cpp": "9deffda419f5fba7d14de4a6fa165b440703fad3"
}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
assert src.count("887075fd140b4b1e0cbe255e9403f7e5a9fe078b")==1
src=src.replace("887075fd140b4b1e0cbe255e9403f7e5a9fe078b",payload["commit"])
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
