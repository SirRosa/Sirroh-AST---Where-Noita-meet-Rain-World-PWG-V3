"""Prepare exact Astra diagnostic candidate from verified D2 retained sources.
Does not stage the live project unless --execute is explicitly supplied.
Run only with the exclusive UE/BUILD slot.
"""
from pathlib import Path
import argparse, base64, hashlib, json, shutil, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True)
ap.add_argument("--blobs",type=Path,required=True)
ap.add_argument("--run",default="20261201-GP020D3-ResetBuild01")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
root=a.root.resolve()
old=root/"20261130-GP020D2-P2-02"
payload=json.loads(a.blobs.read_text(encoding="utf-8-sig"))
assert payload["commit"]=="b3e80ac68de0292d347fa726b48b990c90a2bf0c"
pins=json.loads((old/"source-pins.json").read_text(encoding="utf-8-sig"))
assert len(pins)==11
def blob(b):
    return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
for k,v in pins.items():
    assert blob((old/"Stage"/k).read_bytes())==v,k
expected={
"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp":"059af8e2b030a022121b163b1a777874f340563c",
"Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.h":"1248ecabbbd8911fe888f491026ea4f478cda9a5"}
assert set(payload["files"])==set(expected)
replacement={}
for k,v in payload["files"].items():
    b=base64.b64decode(v["base64"])
    assert blob(b)==v["sha"]==expected[k],k
    replacement[k]=b
pins.update(expected)
src=(old/"build_restore.py").read_text(encoding="utf-8-sig")
def rep(x,y):
    global src
    assert src.count(x)==1,x
    src=src.replace(x,y)
rep('85fe333e2be3a399918684bc883050aab71bff66',payload["commit"])
# Latest operator decision: numerical resource observations, no artificial
# threshold veto. Keep ownership, backup, exact preimages, and restoration.
rep('    assert v["commit_headroom"]>=8.5*GiB and v["physical_available"]>=9.5*GiB and v["disk_free"]>=15*GiB,"BUILD_RESOURCE_DENIED"','    # Resource telemetry only; no numeric admission veto.')
i=src.index('                if v["commit_headroom"]<3*GiB')
j=src.index('                time.sleep(1)',i)
src=src[:i]+src[j:]
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
compile(src,"d3-build-restore","exec")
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
