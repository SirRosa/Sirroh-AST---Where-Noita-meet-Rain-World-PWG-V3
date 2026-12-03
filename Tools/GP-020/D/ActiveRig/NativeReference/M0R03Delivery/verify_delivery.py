"""Verify the R03 delivery against a pinned detached peer in hosted/offline CI.
No UE, build, paired computer or shared branch write. Apply the review
patch only to a newly created disposable copy of its one source file.
This verifies exact source bytes and patch mechanics, NOT native acceptance.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[5]

def require(ok,why):
    if not ok: raise ValueError(why)
def blob(data):
    return hashlib.sha1(("blob %d\0"%len(data)).encode()+data).hexdigest()
def git(root,*args):
    return subprocess.check_output(["git","-c","core.longpaths=true","-C",str(root),*args],stderr=subprocess.STDOUT)
def tracked(root,path,sha):
    row=git(root,"ls-tree","HEAD","--",path).decode().strip()
    require(row.split("\t")==["100644 blob "+sha,path],"tracked pin mismatch "+path)
    data=git(root,"cat-file","blob",sha)
    require(blob(data)==sha,"bytes mismatch "+path)
    return data

def verify(peer):
    m=json.loads((HERE/"delivery.json").read_text(encoding="utf-8"))
    require(m["schema"]=="GP020-RIG-M0FIXTURE-R03-DELIVERY-v1" and m["state"]=="OFFLINE_REVIEW_PACKAGE_ONLY_NOT_RUNTIME_REQUEST","scope")
    require(git(peer,"rev-parse","HEAD").decode().strip()==m["observedPeer"]["commit"],"exact peer commit")
    require(git(peer,"rev-parse","HEAD^{tree}").decode().strip()==m["observedPeer"]["tree"],"exact peer tree")
    rows=m["nativeFiles"];p=m["patch"]
    require(len(rows)==11 and len({r["sourcePath"] for r in rows})==11 and len({r["destination"] for r in rows})==11,"native source closure")
    require([r["sourcePath"] for r in rows if r["before"]!=r["after"]]==[p["path"]],"one changed source only")
    for row in rows:
        tracked(peer,row["sourcePath"],row["before"])
        require(row["after"]==(p["after"] if row["sourcePath"]==p["path"] else row["before"]),"after closure")
    print("PASS 11/11 peer source pins; 10 unchanged, 1 exact replacement",flush=True)
    rr=m["peerReceiver"];tracked(peer,rr["path"],rr["blob"])
    for row in m["rigPins"]:
        tracked(ROOT,row["path"],row["blob"])
    print("PASS unchanged receiver and exact RIG contract/tool pins",flush=True)
    proposal=json.loads((HERE.parent/"M0FixtureR03/peer-patch.json").read_text(encoding="utf-8"))
    original=tracked(peer,p["path"],p["before"])
    require(proposal["patch"]["path"]==p["path"] and proposal["patch"]["before"]==p["before"] and proposal["patch"]["after"]==p["after"],"CP10 patch linkage")
    text=original.decode()
    for e in proposal["patch"]["edits"]:
        require(text.count(e["old"])==1,"unique original hunk")
        text=text.replace(e["old"],e["new"])
    expected=text.encode()
    require(blob(expected)==p["after"],"exact output from CP10 anchors")
    print("PASS CP10 two-anchor transformation exact output",flush=True)
    patch=HERE/p["diffFile"]
    require(blob(patch.read_bytes())==p["diffBlob"],"diff bytes pin")
    require(patch.read_text(encoding="utf-8").count("diff --git ")==1,"one diff path")
    num=git(peer,"apply","--numstat",str(patch)).decode().strip().split("\t")
    require(len(num)==3 and num[2]==p["path"],"exact diff path")
    with tempfile.TemporaryDirectory(prefix="rig-r03-") as td:
        tmp=Path(td)
        target=tmp/p["path"]
        target.parent.mkdir(parents=True)
        target.write_bytes(original)
        # git apply is deliberately NOT run against the peer checkout.
        git(tmp,"apply","--check",str(patch))
        git(tmp,"apply",str(patch))
        require(target.read_bytes()==expected,"git apply output mismatch")
        require(blob(target.read_bytes())==p["after"],"git apply blob mismatch")
        git(tmp,"apply","--reverse","--check",str(patch))
        git(tmp,"apply","--reverse",str(patch))
        require(target.read_bytes()==original,"reverse did not restore exact source")
    print("PASS exact diff apply and reverse in disposable copy; output "+p["after"],flush=True)
    marker="FString UGP020MeasurementLibrary::CaptureRig(USkeletalMeshComponent* Mesh)"
    require(text.split(marker)[0]==original.decode().split(marker)[0],"non-RIG prefix changed")
    for e in reversed(proposal["patch"]["edits"]):
        require(text.count(e["new"])==1,"unique reverse hunk")
        text=text.replace(e["new"],e["old"])
    require(text.encode()==original,"unreviewed delta")
    print("PASS all non-RIG code byte-equivalent; exact reverse edit closure",flush=True)
    require(all(v is False for k,v in m["authorization"].items() if k!="offlineOnly") and m["authorization"]["offlineOnly"] is True,"no admission")
    require(m["retainedB039"]["capture"]=="NOT_RUN" and m["retainedB039"]["independentImage"]=="NOT_RUN","do not promote B039")
    require({g["id"] for g in m["gates"]}=={"B","I","N","M","V","Vd","R"} and next(g for g in m["gates"] if g["id"]=="V")["status"]=="B039_PROPERTY_FAIL_PIXELS_NOT_RUN","independent visual criterion")
    print("PASS manifest scope/evidence disposition; no runtime or visual acceptance",flush=True)
    require(not git(peer,"status","--porcelain","--untracked-files=no").strip(),"peer tracked checkout unchanged")
    print("PASS peer checkout unchanged; R03_DELIVERY_RESULT 7/7 PASS_OFFLINE",flush=True)
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("peer",type=Path)
    verify(parser.parse_args().peer.resolve())
