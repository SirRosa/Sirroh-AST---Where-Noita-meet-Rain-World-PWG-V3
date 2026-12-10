from pathlib import Path
import json, hashlib, shutil
root=Path("D:/0 Sirro/Reports/GP-040-A")
p=Path("D:/PWG")
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
dest=root/"CP710"
obs=root/"CP711"
pins=json.loads((root/"CP703/build-pins.json").read_text(encoding="utf-8-sig"))
source="177f52d1d5e61b4b2df59487e75b2f246bc5d7df"
old=pins["source"]
def sha(x): return hashlib.sha256(x.read_bytes()).hexdigest()
def blob(x):
    b=x.read_bytes()
    return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
c=json.loads((dest/"candidate.json").read_text(encoding="utf-8-sig"))
for f in c["files"]:
    assert blob(p/f["path"])==f["post"],f["path"]
    if f["path"].startswith(prefix):
        assert pins["blobs"][f["path"][len(prefix):]]==f["pre"]
        pins["blobs"][f["path"][len(prefix):]]=f["post"]
for rel,expected in pins["blobs"].items():
    assert blob(p/prefix/rel)==expected,rel
assert b"Result: Succeeded" in (dest/"build-r1.log").read_bytes()
pins["source"]=source
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(dest/"build-r1.log")
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
files=[("CP704","ManualBody4Mutation.py","445f23aafbdb86f7dfd81e89a4f8c60a57b871ce896991ad2254156abc6562fd"),("CP705","ManualWorldAction.py","3016e82e3936964340cea750c91ab597f6c7565babcf8c7f22c1c10494cda24a"),("CP706","ManualLegacyMotion.py","2d42333f3a788def248d90989dc94a31fe425b061f87d3d7df70f2227cf13826"),("CP708","ManualGroundAction.py","2ebfc5c37e41be754d5def216ee1c31cc0b469f3a59d738a860de1a46664fc9e")]
prepared=[]
for cp,name,h in files:
    prior=root/cp/name
    assert sha(prior)==h,name
    data=prior.read_bytes()
    assert data.count(old.encode()) in (1,3)
    assert b"CP703" in data
    new=data.replace(old.encode(),source.encode()).replace(b"CP703",b"CP710").replace(cp.encode(),b"CP711")
    assert old.encode() not in new and b"CP703" not in new
    target=obs/name
    assert not target.exists(),target
    prepared.append((target,new))
witness=root/"CP704/C13Witness.py"
assert sha(witness)=="f63d4eb6cf8b3497d9956b8a77743f74a43877b48371b9ae7d99d5e0feec78f1"
prepared.append((obs/"C13Witness.py",witness.read_bytes()))
prepared.append((dest/"build-pins.json",(json.dumps(pins,indent=2)+"\n").encode()))
assert all(not f.exists() for f,data in prepared)
for f,data in prepared:
    with f.open("xb") as h:h.write(data)
    assert f.read_bytes()==data
    print("PIN",f.name,sha(f),len(data),flush=True)
print("REPINS_VERIFIED",len(pins["blobs"]),pins["source"],pins["dllSHA256"],"OBSERVERS_NOT_RUN")
