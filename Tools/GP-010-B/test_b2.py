"""B2a synthetic regression tests; never call native OS/input/UE."""
import tempfile,unittest,json
from pathlib import Path
from datetime import datetime,timezone,timedelta
from core import utc
from b2_bridge import *
from test_offline import config

class BridgeTests(unittest.TestCase):
    def setUp(self):
        self.c=config();self.c.update(map=MAP,scenario=SCENARIOS[0])
        self.tmp=tempfile.TemporaryDirectory();self.root=Path(self.tmp.name)
        self.s={"version":1,"run_id":self.c["run_id"],"role":"host","pid":42,"nonce":"n","map":MAP,
                "commit":"a"*40,"build_id":"fixture","seed":847,"scenario":SCENARIOS[0],"seq":10,
                "ready_epoch":0,"pawn_epoch":2,"player_id":"p","pawn_id":"p:2","utc":utc(),
                "phase":"gameplay","possessed":True,"input_enabled":True,
                "state":{"physical_probe":True,"imc_active":True,"legacy_actor_count":0,"pawn_class":PAWN,
                         "game_instance":GI,"panel_open":False,"fixture_ready":True}}
    def tearDown(self):self.tmp.cleanup()
    def read(self,s=None,prior=None):return state_record(s or self.s,self.c,"host",42,"n",prior)
    def test_share_delete_retry_policy(self):
        calls=[]
        def reader(p):
            calls.append(p)
            if len(calls)==1:raise PermissionError("synthetic sharing")
            if len(calls)==2:return b"{"
            return b'{"ok":true}'
        self.assertEqual(retry_read(self.root/"state.json",reader,sleep=lambda _:None),{"ok":True})
        self.assertEqual(len(calls),3)
        calls.clear()
        self.assertIsNone(retry_read(self.root/"state.json",lambda p:(calls.append(p),b"{")[1],sleep=lambda _:None))
        self.assertEqual(len(calls),4)
    def test_identity_even_when_stale(self):
        old=(datetime.now(timezone.utc)-timedelta(seconds=30)).isoformat()
        self.assertIsNone(self.read({**self.s,"utc":old}))
        for key,bad in [("pid",43),("role","client"),("nonce","x"),("run_id","x"),("commit","b"*40),("build_id","x"),("map","/Game/Other")]:
            with self.subTest(key=key),self.assertRaises(RuntimeError):self.read({**self.s,"utc":old,key:bad})
    def test_epoch_scene_and_connection(self):
        self.assertEqual(self.read(),self.s)
        changed={**self.s,"seq":11,"seed":1001,"scenario":SCENARIOS[1],"ready_epoch":1,"pawn_epoch":3,"pawn_id":"p:3"}
        self.assertEqual(self.read(changed,self.s),changed)
        for key,bad in [("seq",9),("ready_epoch",2),("pawn_epoch",1),("player_id","other")]:
            with self.subTest(key=key),self.assertRaises(RuntimeError):self.read({**changed,key:bad},self.s)
    def test_panel_is_not_full_ready(self):
        panel={**self.s,"phase":"panel","input_enabled":False,"state":{**self.s["state"],"panel_open":True}}
        self.assertTrue(scoped(panel,"panel"));self.assertFalse(scoped(panel))
        self.assertFalse(scoped({**self.s,"state":{**self.s["state"],"imc_active":False}}))
    def test_full_ready_requires_matching_writer_epoch_scene(self):
        saved=self.root/"Saved";saved.mkdir()
        full={**self.s,"kind":"input_ready","actual_user_dir":str(self.root),"actual_saved_dir":str(saved),
              "writer_paths":[str(saved)],"legacy_writers_active":False}
        writer={"connection_id":"p","pawn_epoch":2,"ready_epoch":0}
        args=(self.c,"host",42,self.root,"n",(847,SCENARIOS[0]),0,[saved],writer)
        self.assertTrue(full_pair(full,self.s,*args))
        for bad in [{**full,"ready_epoch":1},{**full,"pawn_epoch":1},{**full,"kind":"c_input_ready"},
                    {**full,"writer_paths":[str(self.root)]},{**full,"seed":1001}]:
            with self.assertRaises(RuntimeError):full_pair(bad,self.s,*args)
        with self.assertRaises(RuntimeError):full_pair(full,self.s,*args[:-1],{**writer,"ready_epoch":1})
        with self.assertRaises(RuntimeError):full_pair(full,{**self.s,"state":{**self.s["state"],"fixture_ready":False}},*args)
    def test_letterbox_actual_F3_geometry(self):
        p,m=canvas_point(928,1025,402,272,"mp")
        self.assertEqual(m["canvas"],[0.0,251.5,928,522.0])
        self.assertEqual(p,(300,454))
        self.assertEqual(canvas_point(1920,1080,402,272,"sp")[0],(402,272))
        with self.assertRaises(RuntimeError):canvas_point(928,1025,999,272,"mp")
    def test_storage_error_not_timeout(self):
        p={**self.s,"phase":"panel","state":{**self.s["state"],"panel":{"click_sequence":7,"last_click":"Load","status":"Load: IO_ERROR"}}}
        self.assertEqual(click_outcome(p,6,"Load"),"Load: IO_ERROR")
        self.assertIsNone(click_outcome(p,7,"Load"));self.assertIsNone(click_outcome(p,6,"Save"))
    def test_broker_cannot_execute_gameplay(self):
        f={"world_id":"a"*32}
        self.assertEqual(broker_request("host","init",42,"r","n",1,f)["op"],"init")
        for role,op in [("client","init"),("host","save"),("host","reset"),("host","load"),("host","import")]:
            with self.assertRaises(RuntimeError):broker_request(role,op,42,"r","n",1,f)
        with self.assertRaises(RuntimeError):broker_request("host","init",42,"r","n",1,{**f,"path":"x"})
    def test_preprobe_must_be_unused(self):
        root=self.root/"role";save=root/"Saved/SaveGames";save.mkdir(parents=True)
        self.c["build"]["id"]="d"*64
        v={"exit":0,"role":"host","attempt":1,"dll_sha":"d"*64,"root":str(root),"production_saves_match":True,"sha256":"e"*64,"size":2206}
        s={"root":str(root/"Saved"),"physical_file":str(save/"probe.sav"),"sha256":"e"*64,"size":2206,"save":True,"load":True,"payload":True,"delete":True}
        self.assertTrue(probe_records(v,s,root,self.c,"host",1,"e"*64))
        (root/"bridge").mkdir()
        with self.assertRaises(RuntimeError):probe_records(v,s,root,self.c,"host",1,"e"*64")

if __name__=="__main__":unittest.main(verbosity=2)
