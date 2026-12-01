# Review runner only. Never edit the committed shared fixture.
from pathlib import Path
import subprocess
import sys

base = Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
h = Path("h-input/Tools/GP-020/D/HybridPendulum")
fixture = Path("Tools/GP-020/D/J3Followthrough/fixture.h")

def blob(path, expected, cwd=None):
    actual = subprocess.check_output(["git", "hash-object", str(path)], cwd=cwd, text=True).strip()
    if actual != expected:
        raise SystemExit(f"pin mismatch {path}: {actual} != {expected}")

# Checkout may use CRLF; hash-object --path uses repository filters. The
# workflow disables autocrlf before checkout and validates raw byte pins.
blob(base/"GP020Topology/JointedSeed32.h", "4bd38522c8f00e40732d268c07995bf4d49e3ec9")
blob(base/"GP020Wire/TopologyWire32.h", "9b0d98aa761f35c88335aefd02edf619480f5447")
blob(base/"GP020Topology/AuthorityReceipt32.h", "b2204a70a3189b7d838d3bf5875656f33db08266")
blob(base/"GP020Terrain/J3ClientDomain32.h", "d218b9f825fb5700bdf8a4736c0005681cbabaa8")
blob(base/"GP020Terrain/JointRuntime32.h", "7f97d2bddae5d247cd6103cf90c1532acd2702f0")
blob(fixture, "81a0c9c0e422783cb959f2f1f12af4563d183506")
blob(h/"HybridPendulum.h", "19bb95d49fcb642a33d6cae0d02aa64403e39210")
patch = h/"D7-local-closure-review.patch"
blob(patch, "0c8e9a86053eead6d286847ca1607e5efc2240b4")
subprocess.run(["git","apply","--check",str(patch)],check=True)
subprocess.run(["git","apply",str(patch)],check=True)

s = fixture.read_text(encoding="utf-8")
def replace_exact(old,new):
    global s
    if s.count(old)!=1:
        raise SystemExit("fixture injection anchor mismatch")
    s=s.replace(old,new,1)
replace_exact("bool init(int64_t nativeOrigin=500){",
              "bool init(int64_t nativeOrigin=500,const std::function<bool(World&)>& staged={}){")
replace_exact("        owner=own.get();auto root=owner->diagnosticRoot();",
              "        if(staged&&!staged(w))return false;\n        owner=own.get();auto root=owner->diagnosticRoot();")
out=Path(sys.argv[1])/"generated"/"fixture.h"
out.parent.mkdir(parents=True,exist_ok=True)
out.write_text(s,encoding="utf-8")
print("J3_H_EXACT_REVIEW_INPUTS VERIFIED; disposable patch only")
