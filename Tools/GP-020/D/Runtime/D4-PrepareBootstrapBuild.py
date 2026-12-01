"""Stage exact D4 two-blob candidate; reuse D3 protected build transaction."""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D4-BootstrapBuild01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261201-GP020D3-ResetBuild01"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="430f83bcb037c96b8b2eff25913ea9e81fb5173e"
assert hashlib.sha256((old/"candidate.json").read_bytes()).hexdigest()=="27dedca7104fd13bc8278f3b7d8d963e625403e0c281f0e7ececdb56f2b8657c"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==11
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp":"7ce5918362928a2762db6b449077c5dc640c40c4",
"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.h":"37a084ab212e7109cdf1759769d45d8dac8279f7"}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
assert src.count("b3e80ac68de0292d347fa726b48b990c90a2bf0c")==1
src=src.replace("b3e80ac68de0292d347fa726b48b990c90a2bf0c",payload["commit"])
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
