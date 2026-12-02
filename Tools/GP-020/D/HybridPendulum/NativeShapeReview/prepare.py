# Dedicated CI-only change of the existing alternate support fixture.
# Actual B037 capsule dimensions, no change of solver, body mass, input,
# authoring or current R06. The same source passes/fails without adaptation.
from pathlib import Path
import sys
p=Path(sys.argv[1])/"generated"/"support_fixture.h"
s=p.read_text(encoding="utf-8")
def once(a,b):
    global s
    if s.count(a)!=1:raise SystemExit("native-shape fixture anchor mismatch "+a)
    s=s.replace(a,b)
once("Participant{256,1,k(1),30,80,80}","Participant{256,1,k(1),30,86,80}")
once("Participant{257,1,k(2),30,80,80}","Participant{257,1,k(2),30,86,80}")
once("w.capsule(k(1),{hostX,160},30,80,80)","w.capsule(k(1),{hostX,126},30,86,80)")
once("w.capsule(k(2),{clientX,160},30,80,80)","w.capsule(k(2),{clientX,126},30,86,80)")
p.write_bytes(s.encode("utf-8"))
print("H_NATIVE_CAPSULE_FIXTURE radius=30 half=86 mass=80 start_z=126 row=48 alternate_starts=-390,-890")
