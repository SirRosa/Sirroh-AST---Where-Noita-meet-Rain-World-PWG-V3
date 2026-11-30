"""Targeted P05 scope/config/topology/oracle fixtures; no UE."""
import json,tempfile,unittest,os
from pathlib import Path
from unittest.mock import patch
from native_session import *
G=1024**3
ACTION="/Game/Input/IA_Move.IA_Move"
def case(id,kind,key="D",capture=False):
    return {"id":id,"kind":kind,"role":"host","keys":[key],"seconds":1.8,"action":ACTION,"gait":"","target":0,"negative":"nonce" if kind=="negative" else "","capture":capture}
CASES=[case("move","move",capture=True),case("deny","negative"),case("lease","lease","A")]
def state(x=0,key="",held=0,seq=1,route=True,mover=0,action=0,vy=0):
    return {"role":"host","player_id":"player","pawn_id":"player:1","pawn_epoch":1,"ready_epoch":0,"seq":seq,
        "state":{"authority":True,"net_role":"ROLE_Authority","peers":[{"player_id":"player","pawn_epoch":1}],
        "position_cm":{"x":x,"y":0,"z":115},"velocity_cm_s":{"x":vy},"grounded":True,
        "bound_actions":[ACTION],"capsule_clearance_100cm_lift2cm":{"plus_x":{"blocked":False},"minus_x":{"blocked":False}},
        "input_chain":{"key_a":key=="A","key_d":key=="D","action_magnitudes":{ACTION:action},"mover_world_input":{"x":mover}},
        "auto_native":{"attempt":1,"input_backend":"native_key","display":"offscreen_rendered","injection_layer":"game_viewport_fkey",
        "slate_offscreen":True,"fault":False,"frame":seq,"draw_count":seq,"last_command_seq":1,"last_dispatch_seq":1,"held_count":held,"last_controller_route_observed":route}}}
class FakeWire:
    def __init__(self,fail_route=False,unchanged=False):
        self.s=state();self.q=0;self.held={};self.fail_route=fail_route;self.unchanged=unchanged;self.n=0
    def capture(self):
        self.n+=1;return {"status":"PASS_SCOPED","sha256":str(1 if self.unchanged else self.n)}
    def hold(self,keys,seconds,collect,capture):
        self.s=state(100,"D",1,2,mover=1,action=1,vy=375);collect(self.s);return [self.capture()]
    def send(self,op,key="",lease=0,negative=None):
        if negative:self.s=state(self.s["state"]["position_cm"]["x"],seq=3)
        else:self.s=state(100,seq=3,route=not self.fail_route)
        return {"after":self.s,"ack":{"accepted":not bool(negative)},"request":{"command_seq":1}}
    def cancel(self):pass
    def expire(self,key,collect,action=ACTION):
        self.s=state(50,"A",1,4,mover=-1,action=1,vy=-375);collect(self.s);self.s=state(0,seq=5);collect(self.s);return {"release_before_cancel":{"elapsed_s":1.0,"state":self.s},"stop_before_cancel":{"after_release_s":0.0,"state":self.s}}
class Tests(unittest.TestCase):
    def test_schema(self):
        c=json.loads(Path(os.environ["P05_FIXTURE_CONFIG"]).read_text())
        config_validate(c,"preprobe")
        c["preprobes"]={"host:1":{"directory":"private/host","verified_sha256":"a"*64,"result_sha256":"b"*64,"audit_sha256":"c"*64}}
        config_validate(c);self.assertEqual(roles(c),("host",))
        for bad in ({**c,"mode":"mp","version":1},{**c,"version":1},{**c,"preprobes":{}},{**c,"preprobes":{**c["preprobes"],"client:1":c["preprobes"]["host:1"]}},{**c,"cases":[{**x,"role":"client"} for x in CASES]}):
            with self.assertRaises(RuntimeError):config_validate(bad)
        mp={**c,"mode":"mp","version":1,"preprobes":{**c["preprobes"],"client:1":c["preprobes"]["host:1"]}}
        config_validate(mp);self.assertEqual(roles(mp),("host","client"))
    def test_topology(self):
        assert_host(state())
        with self.assertRaises(RuntimeError):assert_pair({"host":state()})
        s=state();s["state"]["peers"].append({"player_id":"remote","pawn_epoch":1})
        with self.assertRaises(RuntimeError):assert_host(s)
        s=state();s["state"]["authority"]=False
        with self.assertRaises(RuntimeError):assert_host(s)
    def test_host_oracle(self):
        for route,unchanged,raw,visual in ((False,False,"PASS","PASS_SCOPED"),(True,False,"FAIL","PASS_SCOPED"),(False,True,"PASS","FAIL")):
            with tempfile.TemporaryDirectory() as tmp:
                w=FakeWire(route,unchanged);sc=Scenario({"host":w},lambda r:w.s,lambda:None,Path(tmp),"UE_NATIVE_HOST_SMOKE")
                z=sc.run(CASES[0]);self.assertEqual((z["raw_status"],z["visual_status"]),(raw,visual));self.assertIsNone(z["peer_after"])
                if raw=="PASS":
                    self.assertEqual(sc.run(CASES[1])["raw_status"],"PASS")
                    self.assertEqual(sc.run(CASES[2])["raw_status"],"PASS")
    def test_resource_diagnostic(self):
        c={"mode":"host_smoke","min_available_bytes":4*G,"max_private_bytes":12*G}
        need=4*G+HOST_RSS_REFERENCE+PHYSICAL_MARGIN
        self.assertFalse(physical_forecast(c,{"available_bytes":need-1},"host")["admitted"])
        self.assertTrue(physical_forecast(c,{"available_bytes":need},"host")["admitted"])
        with tempfile.TemporaryDirectory() as tmp:
            f=Path(tmp)/"resource-stop.json";m={"available_bytes":4*G-1,"commit_headroom_bytes":3*G-1}
            with patch("native_session.system_memory",return_value=m):self.assertFalse(resource_guard(c,f))
            self.assertEqual(read(f)["reasons"],["physical_floor","commit_reserve"]);self.assertEqual(read(f)["sample"],m)
    def test_scope_report(self):
        result={"status":"COMPLETE_SCOPED","runtime_attempted":True,"cases":[{"kind":"move","raw_status":"PASS","visual_status":"PASS_SCOPED"}],"focus_policy":"strict_zero_event","owned_remaining":[],"cleanup_errors":[],"protected_match":True,"release_observed":True}
        g=host_gate_summary(result,True,CASES);self.assertEqual(g["G1"]["status"],"NOT_RUN");self.assertEqual(g["G3"]["status"],"NOT_RUN");self.assertEqual(g["G2"]["status"],"PASS_SCOPED");self.assertEqual(g["G4"]["status"],"PASS_SCOPED");self.assertEqual(g["G5"]["status"],"NOT_RUN")
if __name__=="__main__":unittest.main(verbosity=2)
