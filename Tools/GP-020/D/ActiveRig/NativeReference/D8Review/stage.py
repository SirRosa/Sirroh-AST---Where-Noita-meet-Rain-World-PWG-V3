"""Only detached ephemeral CI checkout: never a D8 branch update/import."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

HERE=Path(__file__).resolve().parent
def run(root,*args):
    return subprocess.check_output(["git","-C",str(root),*args])
def blob(data):
    return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
def at(root,ref,path):
    x=subprocess.run(["git","-C",str(root),"rev-parse","--verify",ref+":"+path],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
    return x.stdout.decode().strip() if x.returncode==0 else None
def req(ok,why):
    if not ok:raise RuntimeError(why)
def stage(root,accepted_root,pins):
    req(root.name=="rig-d8-review" and accepted_root.name=="rig-accepted-review","exact disposable checkout directory")
    req(run(root,"rev-parse","HEAD").decode().strip()==pins["d8"] and
        run(accepted_root,"rev-parse","HEAD").decode().strip()==pins["accepted"],"exact source pins")
    req(run(root,"status","--porcelain")==b"" and run(accepted_root,"status","--porcelain")==b"","clean checkout")
    for item in pins["protectedDependencies"]:
        req(at(root,"HEAD",item["path"])==item["d8"],"dependency preimage "+item["path"])
    prepared=[]
    for f in pins["files"]:
        path=f["path"]
        req(at(root,"HEAD",path)==f["d8"],"D8 preimage "+path)
        req(at(accepted_root,"HEAD",path)==f["accepted"],"accepted blob "+path)
        data=run(accepted_root,"show","HEAD:"+path)
        req(blob(data)==f["accepted"],"accepted source bytes")
        if f["operation"]=="ACCEPTED_ACTIVE_PLUS_D8_READY_GUARD":
            guard=pins["d8Guard"];req(path==guard["path"] and f["d8"]==guard["expectedD8Blob"],"guard path")
            old=guard["pre"].encode();new=guard["post"].encode()
            actual=run(root,"show","HEAD:"+path)
            req(data.count(old)==1 and actual.count(new)==1,"one precise guard delta")
            data=data.replace(old,new)
        else:req(f["operation"]=="EXACT_ACCEPTED_FILE" and f["d8"]==f["originalPreimage"],"approved three-header set and test files only")
        dest=root/path
        req(root in dest.resolve().parents and not dest.is_symlink(),"path escape")
        prepared.append((dest,data,path))
    for dest,data,path in prepared:
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(data)
        print("OVERLAY",path,blob(data),flush=True)
    for item in pins["protectedDependencies"]:
        dest=root/item["path"]
        if item["d8"] is None:req(not dest.exists(),"unexpected dependency")
        else:
            # Git checkout on Windows can have CRLF. Compare git-filtered
            # blob to recorded committed object (not arbitrary text hash).
            got=run(root,"hash-object",str(dest)).decode().strip()
            req(got==item["d8"],"protected dependency changed "+item["path"])
    print("D8_REVIEW_OVERLAY_ONLY; NO_IMPORT; CP38_READY_GUARD_PRESERVED",flush=True)
def main():
    p=argparse.ArgumentParser()
    p.add_argument("d8",type=Path);p.add_argument("accepted",type=Path)
    p.add_argument("manifest",type=Path);p.add_argument("--new-test",type=Path,required=True)
    args=p.parse_args()
    root=args.d8.resolve();stage(root,args.accepted.resolve(),json.loads(args.manifest.read_text(encoding="utf-8")))
    target=root/"Tools/GP-020/D/ActiveRig/review_guard.cpp"
    req(not target.exists(),"test file already exists")
    target.write_bytes(args.new_test.read_bytes())
    cmake=target.parent/"CMakeLists.txt"
    # Add a new changed-risk test to the exact accepted portable suite.
    with cmake.open("a",encoding="utf-8") as out:
        out.write("\nadd_executable(rig_d8_guard review_guard.cpp)\n"
            "target_include_directories(rig_d8_guard PRIVATE \"${PHYS}/GP020P3\" \"${PHYS}/GP020Terrain\" \"${PHYS}/GP020Topology\" \"${GP030_ROOT}/Plugins/AST_PWGv3/Source/AST_PWGv3/Public\")\n"
            "target_link_libraries(rig_d8_guard PRIVATE box2d::box2d)\n"
            "add_test(NAME rig_d8_guard COMMAND rig_d8_guard)\n")
if __name__=="__main__":main()
