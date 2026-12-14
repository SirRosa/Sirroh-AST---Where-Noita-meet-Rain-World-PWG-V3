"""Offline regression: final parsing must use the exact stopped-writer bytes."""
import hashlib, json, tempfile
from pathlib import Path
from unittest.mock import patch
from types import SimpleNamespace
import StepCourseMP as M

TRIAL = "GP050_SOURCE_FOOT_TRIAL before=1 actual=0 net=2\n"
PREFIX = "GP050_STEP_GAIT_SELECTION render=10 native=8 player=1 speed="
TAIL = "75 foot_mode=0\n"
FIXED = ("GP050_STEP_COURSE_NATIVE_WRITER\n"
         "J2_VIEWPORT_OBSERVED result=1 x=1 tx=1 x=1\n"
         "GP040_NP_AGREED epoch=1 protocol=11\n"
         "GP050_STEP_AUTO_RESULT complete=1 phase=10\n" +
         "GP050_STEP_AUTO_ROUTE phase=1\n"*4 + TRIAL)

def run_case(complete_tail):
    with tempfile.TemporaryDirectory() as td:
        root=Path(td)
        launched=[]
        class Proc:
            def __init__(self,args,**kwargs):
                self.pid=9000+len(launched)
                self.returncode=None
                self.log=Path(args[0])/"UE.log"
                self.log.write_text(FIXED+PREFIX,encoding="utf-8")
                launched.append(self)
            def poll(self): return self.returncode
            def terminate(self):
                if complete_tail:
                    with self.log.open("a",encoding="utf-8") as f: f.write(TAIL)
                self.returncode=1
            def wait(self,timeout): return self.returncode
        class Monitor:
            def __init__(self,path): pass
            def poll(self):
                return SimpleNamespace(bad=[],phase=10,seen={"initialized":True,"routes":True,"interactive":True})
        with patch.object(M,"ROOT",root),patch.object(M,"Monitor",Monitor), \
             patch.object(M,"argv",side_effect=lambda role,directory,*args:[str(directory)]), \
             patch.object(M.SP,"conflicts",return_value=[]), \
             patch.object(M.SP,"safe"),patch.object(M.SP,"protected",return_value=M.SP.PROTECTED), \
             patch.object(M.subprocess,"Popen",Proc),patch.object(M.socket,"socket"):
            rc=M.start({"commit":"offline","sourceFootOff":True},128,"OFFLINE",False,False,False,True)
        receipt=json.loads(next(root.rglob("result.json")).read_bytes())
        assert len(launched)==2
        for role,row in receipt["role"].items():
            log=next(p.log for p in launched if p.log.parent.parent.name==role)
            assert row["logSHA256"]==hashlib.sha256(log.read_bytes()).hexdigest()
            assert row["sourceFootMalformed"]==int(not complete_tail)
        assert rc==int(not complete_tail)
        assert receipt["status"]==("OBSERVATION_ONLY" if complete_tail else "INCOMPLETE")

run_case(True)
run_case(False)
print("2/2 final writer/immutable receipt regression PASS; OFFLINE_ONLY")
