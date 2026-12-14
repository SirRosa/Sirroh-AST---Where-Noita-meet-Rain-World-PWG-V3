"""Reproducible offline CP169 option and actual-receipt parser tests.
No gameplay, compilation, protected action or live save mutation.
"""
import json
from pathlib import Path
import StepCourseMP as M
import StepCourseSourceFootAB as AB
root=Path("D:/PWG/Saved/test-only")
r={"dllSHA256":"a"*64,"commit":"b"*40}
for role in ("host","client"):
    a=M.argv(role,root,"test","nonce",r,128,False,False,True,True)
    b=M.argv(role,root,"test","nonce",dict(r,sourceFootOff=True),128,False,False,True,True)
    assert AB.FLAG not in a and b.count(AB.FLAG)==1
    assert [x for x in b if x!=AB.FLAG]==a
    assert AB.normalized(a)==AB.normalized(b)
g="GP050_STEP_GAIT_SELECTION render=10 native=8 player=1 speed=75 foot_mode=0"
t="GP050_SOURCE_FOOT_TRIAL before=1 actual=0 net=2"
q=M.source_foot_observe(t+"\n"+g)
assert q["sourceFootTrials"]==[("1","0","2")] and q["sourceFootMoving"]==1 and q["sourceFootUnexpected"]==q["sourceFootMalformed"]==0
assert M.source_foot_observe(g.replace("foot_mode=0","foot_mode=1"))["sourceFootUnexpected"]==1
assert M.source_foot_observe(g.replace("speed=75","speed=nan"))["sourceFootMalformed"]==1
assert M.source_foot_observe(g.replace("speed=75","speed="))["sourceFootMalformed"]==1
assert M.source_foot_observe("Command Line: "+g)["sourceFootMoving"]==0
assert M.source_foot_observe(g.replace("native=8","native=0"))["sourceFootMoving"]==0
assert M.source_foot_observe(g.replace(" foot_mode=0",""))["sourceFootUnexpected"]==1
assert M.source_foot_observe("GP050_SOURCE_FOOT_TRIAL before=1")["sourceFootMalformed"]==1
assert AB.normalized(["ue","-abslog=one","-PWGv3Run=a",AB.FLAG])==AB.normalized(["ue","-abslog=two","-PWGv3Run=b"])
assert AB.normalized(["ue","-ResX=1280"])!=AB.normalized(["ue","-ResX=640"])
try:
    AB.load(Path("D:/PWG/Saved/ChatGPT/PWGv3/GP-010/20261214-GP050-MP-CP167-2388f65043a2/GP-010-B/roles"),False)
except ValueError as e:
    assert str(e)=="unexpected trial variant"
else:
    raise AssertionError("legacy run cannot establish this A/B contract")
print("2/2 pair option cases, 8/8 receipt cases, 3/3 comparison contract cases PASS; OFFLINE_ONLY")
