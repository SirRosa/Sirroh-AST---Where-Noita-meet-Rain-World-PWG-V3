from preflight import *
import argparse,shutil
ap=argparse.ArgumentParser()
ap.add_argument("--apply",action="store_true",help="ONLY after conductor approval and exclusive idle slot")
a=ap.parse_args()
guard()
original=json.loads((R/"preflight.json").read_text())["candidate"]
current=json.loads((R/"candidate-05.json").read_text())
restore=json.loads((R/"rollback-A.json").read_text())
backup=R/"A-Preimage"
for k,v in restore.items():
    p=Path(k);safe(P/p);safe(backup/p)
    assert p.as_posix().startswith("Plugins/AST_PWGv3/")
    if v:
        assert sha(backup/p)==v and original[p.as_posix()]==v
    else:
        assert p.as_posix() not in original and p.as_posix() in current
assert all(sha(P/k)==v for k,v in current.items())
print("Rollback A preimages verified; exact candidate C 66/66; production 3/3")
if a.apply:
    idle()
    for k,v in restore.items():
        p=Path(k)
        assert sha(P/p)==current[p.as_posix()]
        if v:shutil.copy2(backup/p,P/p)
        else:(P/p).unlink()
    assert len(original)==64 and all(sha(P/k)==v for k,v in original.items())
    guard()
    print("A rollback applied, 64/64 and 3/3")
