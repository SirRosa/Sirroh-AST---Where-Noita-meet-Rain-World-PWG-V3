from pathlib import Path
import json,re,hashlib
root=Path("D:/0 Sirro/Reports/GP-040-A");p=Path("D:/PWG");report=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
pins=json.loads((root/"CP743/build-pins.json").read_text())
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
for f in json.loads((root/"CP744/candidate.json").read_text())["files"]:
 rel=f["path"][len(prefix):];assert pins["blobs"][rel]==f["pre"];pins["blobs"][rel]=f["post"]
for rel,h in pins["blobs"].items():assert blob(p/prefix/rel)==h,rel
assert b"Result: Succeeded" in (root/"CP744/build-r1.log").read_bytes()
pins["source"]="8d377a06bb7adb4b40dc4e383081fcdec209981c"
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(root/"CP744/build-r1.log")
for rel,h in pins["beamAssets"].items():assert sha(p/rel)==h,rel
for rel,h in pins["panelInputs"].items():assert sha(p/rel)==h,rel
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
log=root/"CP744/beam-reverse-loss-r2.log"
lines=log.read_text(encoding="utf-8-sig",errors="strict").splitlines()
formal=[l for l in lines if "Test Completed." in l and "AuthoredBeamReverseLoss" in l]
assert len(formal)==1 and "Result={Success}" in formal[0],formal
def records(marker):
 return [dict(re.findall(r"(\w+)=([^\s]+)",l.split(marker,1)[1])) for l in lines if marker in l]
cases=records("BEAM_REVERSE_LOSS_PASS ")
approaches=records("BEAM_REVERSE_APPROACH ")
losses=records("BEAM_ACTIVE_LOSS_REACQUIRE ")
transitions=records("BEAM_TECH_TRANSITION ")
ids={(str(profile),str(player)) for profile in (128,256) for player in (1,2)}
assert len(cases)==len(approaches)==len(losses)==4
assert {(x["profile"],x["recipient"]) for x in cases}==ids
assert len(transitions)==16
for profile,player in sorted(ids):
 pick=lambda r:[x for x in r if (x["profile"],x["recipient"])==(profile,player)]
 c,=pick(cases);a,=pick(approaches);l,=pick(losses);ts=pick(transitions)
 assert [(x["transition"],x["support"],x["end"]) for x in ts]==[("1","1","0"),("2","0","0"),("1","1","0"),("2","1","1")]
 assert all(int(x["frame"])<int(y["frame"]) for x,y in zip(ts,ts[1:]))
 assert int(c["entries"])==int(c["exits"])==2 and int(c["steps"])==int(c["receipts"])
 assert float(a["max_z"])-float(a["min_z"])<2 and abs(float(a["final_x"])-350)<12 and abs(float(a["final_vx"]))<1
 assert int(l["unsupported"])>0 and abs(float(ts[1]["x"])-float(a["final_x"]))<2
 print("CASE",profile,player,"steps",c["steps"],"receipts",c["receipts"],"approach_unsupported",a["unsupported"],"height_range_cm",float(a["max_z"])-float(a["min_z"]),"active_loss_ticks",l["unsupported"],"peak",l["peak"],flush=True)
result=dict(formal=formal[0],cases=cases,approaches=approaches,losses=losses,transitions=transitions,logSHA256=sha(log),pins=pins)
with (report/"build-pins.json").open("x") as f:json.dump(pins,f,indent=2)
with (report/"technical-result.json").open("x") as f:json.dump(result,f,indent=2)
print("FORMAL",formal[0])
print("VERIFIED",len(pins["blobs"]),pins["dllSHA256"],pins["logSHA256"],sha(log),sha(report/"technical-result.json"),sha(report/"build-pins.json"),sum(int(c["steps"]) for c in cases),flush=True)
