"""Generate exact R03 native peer proposal in fresh output, no peer edits."""
import argparse,hashlib,json,subprocess
from pathlib import Path
HERE=Path(__file__).resolve().parent
def blob(b):return hashlib.sha1(("blob %d\0"%len(b)).encode()+b).hexdigest()
def req(ok,why):
    if not ok:raise ValueError(why)
def git(root,*args):return subprocess.check_output(["git","-c","core.longpaths=true","-C",str(root),*args])
def prepare(root,dest):
    m=json.loads((HERE/"peer-patch.json").read_text(encoding="utf-8"));p=m["patch"]
    req(git(root,"rev-parse","HEAD").decode().strip()==m["peerSource"],"exact peer source")
    row=git(root,"ls-tree","HEAD","--",p["path"]).decode().strip()
    req(row.split("\t")==["100644 blob "+p["before"],p["path"]],"exact peer path")
    original=git(root,"cat-file","blob",p["before"]);req(blob(original)==p["before"],"peer bytes")
    source=original.decode()
    for e in p["edits"]:
        req(source.count(e["old"])==1,"unique patch anchor")
        source=source.replace(e["old"],e["new"])
    data=source.encode()
    req(blob(data)==p["after"],"exact generated output")
    # Only CaptureRig body may change. The old Pendulum/fixture startup
    # paths, shared readers, source includes and all other code are intact.
    marker="FString UGP020MeasurementLibrary::CaptureRig(USkeletalMeshComponent* Mesh)"
    req(source.split(marker)[0]==original.decode().split(marker)[0],"non-RIG code changed")
    for e in reversed(p["edits"]):
        req(source.count(e["new"])==1,"unique output edit");source=source.replace(e["new"],e["old"])
    req(source.encode()==original,"unreviewed delta")
    req(not dest.exists(),"fresh output required");dest.mkdir()
    (dest/Path(p["path"]).name).write_bytes(data)
    print("RIG_R03_PEER_PATCH",p["path"],blob(data),flush=True)
    return data
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("peer",type=Path);p.add_argument("out",type=Path);a=p.parse_args();prepare(a.peer,a.out)
