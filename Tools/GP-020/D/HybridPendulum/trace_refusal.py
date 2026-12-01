"""Failure-only CI instrumentation; never imported, staged or run on user host.
Preserve exact refusal logic. Label only returns in the two existing validators.
"""
from pathlib import Path
import hashlib
root = Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Topology")
receipt = root / "AuthorityReceipt32.h"
raw = receipt.read_bytes()
assert hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest() == "b2204a70a3189b7d838d3bf5875656f33db08266", "Unexpected AuthorityReceipt preimage"
def annotate(lines, pattern, label, active=lambda n: True):
    result=[]
    for n,line in enumerate(lines,1):
        if active(n) and pattern in line:
            line=line.replace(pattern, '{std::cerr<<"H_REFUSAL '+label+':'+str(n)+'\\n";'+pattern+'}')
        result.append(line)
    return "#include <iostream>\n"+"\n".join(result)+"\n"
receipt.write_text(annotate(raw.decode().splitlines(),"return {};","AuthorityReceipt"),encoding="utf-8")
seed=root/"JointedSeed32.h"
source=seed.read_text(encoding="utf-8").splitlines()
assert any("Assembly::HybridPendulum" in l for l in source), "Expected already-applied review overlay"
start=next(i for i,l in enumerate(source,1) if l.startswith("inline bool valid(const Seed&"))
end=next(i for i,l in enumerate(source,1) if l.startswith("class FrozenDomain"))
seed.write_text(annotate(source,"return false;","JointedSeed32-overlay",lambda n:start<=n<end),encoding="utf-8")
print("Instrumented disposable CI source only; original CTest outcome remains failure")
