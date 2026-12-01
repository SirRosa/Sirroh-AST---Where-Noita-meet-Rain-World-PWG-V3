"""Verify exact peer source and produce review outputs in a fresh directory.
Never change peer checkout; no UE/build/host execution here.
"""
import argparse,hashlib,json,subprocess
from pathlib import Path
HERE=Path(__file__).resolve().parent
def blob(b):return hashlib.sha1(("blob %d\0"%len(b)).encode()+b).hexdigest()
def req(ok,why):
    if not ok:raise ValueError(why)
def git(root,*args):return subprocess.check_output(["git","-c","core.longpaths=true","-C",str(root),*args])
def object_bytes(root,sha):return git(root,"cat-file","blob",sha)
def path_blob(root,path):
    row=git(root,"ls-tree","HEAD","--",path).decode().strip()
    req("\t" in row,"exact tracked path")
    meta,name=row.split("\t",1);kind,typ,sha=meta.split()
    req(typ=="blob" and name==path,"exact tracked blob");return sha
def prepare(root,dest):
    m=json.loads((HERE/"peer-patch.json").read_text(encoding="utf-8"))
    req(git(root,"rev-parse","HEAD").decode().strip()==m["peerSource"],"exact source")
    req(not dest.exists(),"fresh output")
    out=[]
    for p in m["patches"]:
        req(path_blob(root,p["path"])==p["before"],"peer path preimage")
        raw=object_bytes(root,p["before"]);req(blob(raw)==p["before"],"peer blob preimage")
        s=raw.decode()
        for e in p["edits"]:
            req(s.count(e["old"])==1,"exact patch anchor")
            s=s.replace(e["old"],e["new"])
        out.append((p["path"],s.encode()))
    # Preserve the exact old Pendulum guard and implementation.
    original=object_bytes(root,m["patches"][1]["before"]).decode()
    changed=out[1][1].decode()
    def pend(s):return s[s.index("FString UGP020MeasurementLibrary::CapturePendulum"):s.index("FString UGP020MeasurementLibrary::CaptureRig")].split("AGP020RigM0PlayerController::AGP020RigM0PlayerController")[0].strip()
    req(pend(original)==pend(changed),"PENDULUM capture changed")
    # RIG receiver needs a distinct exact world; preserve Pendulum legacy map.
    receiver=out[2][1].decode();req("RIG_WORLD if p[\"mode\"]==\"RIG\" else WORLD" in receiver,"mode-specific receiver gate")
    dest.mkdir()
    for path,data in out:
        f=dest/Path(path).name;f.write_bytes(data);print("RIG_FIXTURE_PEER_PATCH",path,blob(data),flush=True)
    return out
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("peer",type=Path);p.add_argument("out",type=Path);a=p.parse_args();prepare(a.peer,a.out)
