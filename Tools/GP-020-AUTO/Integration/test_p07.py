"""P07 narrow actual-code expiry, profile and failure reporting fixtures."""
import copy,json,os,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
from native_session import *
from test_p05_host import state,ACTION
def sample(seq,held,key="",action=0,mover=0,vx=0):
    s=state(seq*10,key,held,seq,mover=mover,action=action,vy=vx)
    s.update(run_id="fixture",pid=123,nonce="1"*32)
    s["state"]["input_chain"]["mover_world_input"].update(y=0,z=0)
    return s
class Test(unittest.TestCase):
    def exercise(self,rows,expected=True):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);(root/"auto-control").mkdir()
            w=Wire(root,lambda after=-1:None,lambda:None)
            w.q=1;w.t=1;w.held={"A":100};calls=[]
            def send(*args):
                calls.append(args);return {"after":sample(1,1,"A",1,-1,-350),"ack_observed_mono":10.0}
            w.send=send
            seq=iter(rows);clock=[10.0]
            def timed(after,remaining):
                delta,s=next(seq);clock[0]+=delta;return s
            w.timed_state=timed
            with patch("transport.time.monotonic",side_effect=lambda:clock[0]):
                if expected:
                    z=w.expire("A",lambda s:None,ACTION);self.assertEqual(z["release_before_cancel"]["state"]["seq"],3);self.assertEqual(z["stop_before_cancel"]["state"]["seq"],4);self.assertEqual(w.held,{})
                else:
                    with self.assertRaises(RuntimeError):w.expire("A",lambda s:None,ACTION)
                    self.assertTrue(w.held)
            self.assertEqual(calls,[("hold","A",1000)])
            self.assertTrue((root/"auto-control/expiry-000001.json").is_file())
    def test_expiry_delayed_key(self):
        self.exercise([(1,sample(2,0,"A",1,-1,-350)),(.08,sample(3,0,vx=-300)),(.8,sample(4,0,vx=4))])
    def test_deadlines(self):
        self.exercise([(2.01,sample(2,0))],False)
        self.exercise([(1.1,sample(2,0,vx=-300)),(1.01,sample(3,0))],False)
    def test_stale_epoch_reentry(self):
        bad=sample(3,0);bad["ready_epoch"]=1
        self.exercise([(1,sample(2,0,"A",1,-1,-350)),(.1,bad)],False)
        self.exercise([(1,sample(2,0,"A",1,-1,-350)),(.1,sample(2,0))],False)
        self.exercise([(1,sample(2,0,vx=-300)),(.1,sample(3,1,"A",1,-1,-350))],False)
    def test_scope(self):
        c=json.loads(Path(os.environ["P07_FIXTURE_CONFIG"]).read_text())
        config_validate(c,"preprobe");self.assertEqual(topology_scope(c),"UE_NATIVE_HOST_LEASE_CAPTURE")
        for bad in ({**c,"version":2},{**c,"version":3},{**c,"cases":list(reversed(c["cases"]))},{**c,"cases":[{**x,"capture":False} for x in c["cases"]]}):
            with self.assertRaises(RuntimeError):config_validate(bad,"preprobe")
        z={"status":"FAIL","runtime_attempted":True,"cases":[{"kind":"lease","raw_status":"PASS","visual_status":"NOT_RUN"},{"kind":"move","raw_status":"FAIL","visual_status":"FAIL"}],"focus_policy":"observed_focus_tolerated","owned_remaining":[],"cleanup_errors":[],"protected_match":True}
        g=host_gate_summary(z,True,c["cases"]);self.assertEqual(g["G5"]["status"],"PASS_SCOPED");self.assertEqual(g["G4"]["status"],"FAIL");self.assertEqual(g["G3"]["status"],"NOT_RUN")
if __name__=="__main__":unittest.main(verbosity=2)
