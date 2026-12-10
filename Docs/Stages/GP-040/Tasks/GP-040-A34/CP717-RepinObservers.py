from pathlib import Path
import json, hashlib
root=Path("D:/0 Sirro/Reports/GP-040-A")
p=Path("D:/PWG")
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
dest=root/"CP716";obs=root/"CP717"
pins=json.loads((root/"CP710/build-pins.json").read_text(encoding="utf-8-sig"))
source="203b188fbfac4b6df5f7cf96f18449f4b5a48f6c"
# Actual source is set in the final, verified candidate before execution.
assert len(source)==40
old=pins["source"]
def sha(x): return hashlib.sha256(x.read_bytes()).hexdigest()
def blob(x):
    b=x.read_bytes()
    return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
latest={}
for checkpoint in (712,714,715,716):
    c=json.loads((root/f"CP{checkpoint}/candidate.json").read_text(encoding="utf-8-sig"))
    for f in c["files"]:
        if f["path"] in latest:assert latest[f["path"]]==f["pre"],f["path"]
        latest[f["path"]]=f["post"]
        if f["path"].startswith(prefix):
            rel=f["path"][len(prefix):]
            assert pins["blobs"].get(rel,f["pre"])==f["pre"],rel
            pins["blobs"][rel]=f["post"]
for rel,expected in latest.items():assert blob(p/rel)==expected,rel
for rel,expected in pins["blobs"].items():assert blob(p/prefix/rel)==expected,rel
assert b"Result: Succeeded" in (dest/"build-r1.log").read_bytes()
pins["source"]=source
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(dest/"build-r1.log")
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
files=[("ManualBody4Mutation.py","94ef9a74ec6a4d4fa7d2b51c2048c5b948ec9dbd5b288e89f2806bdcf3d90d42"),("ManualWorldAction.py","4122efad157b263c856e8a72e1ecdd5ee9b874e20f229ee6c1c1a239d314ed1c"),("ManualLegacyMotion.py","296306ace8b9bd79c14c1f85cbf65a88ca53274e349a1ba0af3593c765b83db0"),("ManualGroundAction.py","2f4a38ebd0e35af80ccbd4e0a7d10120cf5caf6a08668d6e5196fb56d69f4fbb"),("ManualLowerDrop.py","f4c9f83621ff2548f2d5eb2ee2043cbe9c66cbd19813585eaf27eb8a1c7ea26d")]
prepared=[]
for name,h in files:
    prior=root/"CP711"/name
    assert sha(prior)==h,name
    data=prior.read_bytes()
    assert data.count(old.encode()) in (1,3)
    assert b"CP710" in data
    new=data.replace(old.encode(),source.encode()).replace(b"CP710",b"CP716").replace(b"CP711",b"CP717")
    assert old.encode() not in new and b"CP710" not in new and b"CP711" not in new
    target=obs/name
    assert not target.exists(),target
    prepared.append((target,new))
witness=root/"CP711/C13Witness.py"
assert sha(witness)=="f63d4eb6cf8b3497d9956b8a77743f74a43877b48371b9ae7d99d5e0feec78f1"
prepared.append((obs/"C13Witness.py",witness.read_bytes()))
prepared.append((dest/"build-pins.json",(json.dumps(pins,indent=2)+"\n").encode()))
assert all(not f.exists() for f,data in prepared)
for f,data in prepared:
    with f.open("xb") as h:h.write(data)
    assert f.read_bytes()==data
    print("PIN",f.name,sha(f),len(data),flush=True)
print("REPINS_VERIFIED",len(pins["blobs"]),pins["source"],pins["dllSHA256"],"OBSERVERS_NOT_RUN")
