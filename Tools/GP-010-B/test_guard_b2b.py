"""GP-010-B2b regression for the measured slow full-guard scheduling defect."""
import os,tempfile,unittest
from pathlib import Path
from unittest.mock import patch,Mock
from core import Input,metadata
from harness import Run
from b2_runtime import B2Run
from test_offline import FakeClock,FakeBackend,FakeProcess

class GuardB2bTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.p=Path(self.temp.name)
        self.clock=FakeClock()
        self.calls=[]
        self.run=object.__new__(Run)
        r=self.run
        r.root=self.p;r.project=self.p;r.deadline=300;r.children={}
        r.last_save=0.;r.last_full=0.;r.before={"saves":{},"writers":{},"metadata":{}}
        r.event=Mock();r.heartbeat=Mock()
        def protected(full):
            self.calls.append(full)
            return {}
        r.protected=protected
        def slow_metadata(project):
            self.clock.sleep(26)
            return {}
        self.addCleanup(patch.stopall)
        patch("harness.time.monotonic",self.clock.now).start()
        patch("core.time.sleep",self.clock.sleep).start()
        patch("harness.metadata",slow_metadata).start()

    def test_slow_full_guard_scheduled_from_completion(self):
        r=self.run;self.clock.t=15.1
        r.guard()
        self.assertAlmostEqual(r.last_full,41.1)
        self.assertEqual(self.calls.count(True),1)
        r.guard()
        self.assertEqual(self.calls.count(True),1)
        self.clock.sleep(15.01);r.guard()
        self.assertEqual(self.calls.count(True),2)
        r.guard(full=True)
        self.assertEqual(self.calls.count(True),3)

    def test_deadline_rechecked_after_long_scan(self):
        r=self.run;r.deadline=20;self.clock.t=15.1
        with self.assertRaisesRegex(RuntimeError,"session timeout"):
            r.guard()

    def test_held_input_aborts_before_full_scan_and_releases(self):
        r=self.run;self.clock.t=14.9
        b=FakeBackend();p=FakeProcess();events=[]
        inp=Input(b,p,99,events.append,lambda:r.guard(input_held=bool(inp.held)))
        with self.assertRaisesRegex(RuntimeError,"full integrity audit due during held input"):
            inp.hold(["D"],.4)
        self.assertEqual(b.sent,[("D",True),("D",False)])
        self.assertEqual(inp.held,[])
        self.assertEqual(self.calls.count(True),0)
        self.assertIn("emergency_up",[e["kind"] for e in events])
        r.guard()
        self.assertEqual(self.calls.count(True),1)

    def test_notice_does_not_blame_user_for_slow_scan(self):
        r=object.__new__(B2Run);r.c={"bindings":["A","D"]}
        r.backend=Mock();r.backend.idle_ms.return_value=2000;r.event=Mock()
        def guard():
            if r.backend.voice.called:self.clock.sleep(26)
        r.guard=guard
        with self.assertRaisesRegex(RuntimeError,"deadline expired during integrity check"):
            r.notice_launch("standalone")
        r.backend.idle_ms.assert_not_called()
        r.backend.pre_down.assert_not_called()
        r.event.assert_any_call("desktop_idle_timeout",role="standalone",last_idle_ms=None,guard_overran=True)

    def test_notice_success_requires_real_idle_and_unheld_keys(self):
        r=object.__new__(B2Run);r.c={"bindings":["A","D"]}
        r.backend=Mock();r.backend.idle_ms.return_value=2000;r.event=Mock()
        r.guard=Mock()
        r.notice_launch("standalone")
        self.assertEqual(r.backend.pre_down.call_count,5)
        r.event.assert_any_call("desktop_idle_confirmed",role="standalone",idle_ms=2000)

class MetadataB2bTests(unittest.TestCase):
    def test_scope_and_exact_stat_values(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            selected=("Content/sub/A.uasset","Source/a.cpp","Config/a.ini","Plugins/X/Binaries/b.dll","Binaries/a.target","T.uproject")
            excluded=("Content/Intermediate/X.uasset","Content/sub/ignored.txt","Saved/SaveGames/private.sav")
            for rel in selected+excluded:
                p=root/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(rel.encode())
            expected={str(Path(rel)):[(root/rel).stat().st_size,(root/rel).stat().st_mtime_ns] for rel in selected}
            self.assertEqual(metadata(root),expected)
            (root/selected[0]).write_bytes(b"changed")
            self.assertNotEqual(metadata(root),expected)

    def test_candidate_file_symlink_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);(root/"Content").mkdir()
            target=root/"target.txt";target.write_text("test")
            link=root/"Content/link.uasset"
            try:link.symlink_to(target)
            except OSError:self.skipTest("symlink not available")
            with self.assertRaisesRegex(RuntimeError,"symlink/reparse point"):
                metadata(root)

class StatusPublicationTests(unittest.TestCase):
    def test_bounded_transient_replace_retry(self):
        from core import write_json
        import json
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"status.json";p.write_text('{"old":true}')
            real=os.replace;calls=[]
            def replace(a,b):
                calls.append(a)
                if len(calls)<3:
                    e=PermissionError("synthetic sharing failure");e.winerror=5;raise e
                real(a,b)
            with patch("core.os.replace",replace),patch("core.time.sleep"):
                write_json(p,{"new":True},status_publication=True)
            self.assertEqual(len(calls),3)
            self.assertEqual(json.loads(p.read_text()),{"new":True})
            self.assertEqual(list(p.parent.glob("status.json.tmp-*")),[])

    def test_exhaustion_preserves_failed_tmp_and_next_publish(self):
        from core import write_json
        import json
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"status.json";p.write_text('{"old":true}')
            e=PermissionError("synthetic permanent sharing failure");e.winerror=5
            with patch("core.os.replace",side_effect=e) as replace,patch("core.time.sleep"):
                with self.assertRaises(PermissionError):
                    write_json(p,{"failed":True},status_publication=True)
                self.assertEqual(replace.call_count,6)
            temps=list(p.parent.glob("status.json.tmp-*"))
            self.assertEqual(len(temps),1)
            self.assertEqual(json.loads(p.read_text()),{"old":True})
            write_json(p,{"terminal":True},status_publication=True)
            self.assertEqual(json.loads(temps[0].read_text()),{"failed":True})
            self.assertEqual(json.loads(p.read_text()),{"terminal":True})

    def test_nonsharing_error_not_retried(self):
        from core import write_json
        with tempfile.TemporaryDirectory() as d:
            e=OSError("other failure");e.winerror=87
            with patch("core.os.replace",side_effect=e) as replace:
                with self.assertRaises(OSError):
                    write_json(Path(d)/"status.json",{},status_publication=True)
                self.assertEqual(replace.call_count,1)

    @unittest.skipUnless(os.name=="nt","actual Windows sharing")
    def test_actual_windows_reader_transient_contention(self):
        from core import write_json
        from harness import load_status
        import threading,time
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"status.json"
            write_json(p,{"old":True},status_publication=True)
            handle=p.open("rb")
            release=threading.Timer(.06,handle.close)
            release.start()
            try:write_json(p,{"new":True},status_publication=True)
            finally:release.join();handle.close()
            self.assertEqual(load_status(p),{"new":True})

class InitialFixtureTests(unittest.TestCase):
    def states(self):
        from b2_bridge import PAWN,GI
        st={"physical_probe":True,"imc_active":True,"legacy_actor_count":0,"pawn_class":PAWN,
            "game_instance":GI,"panel_open":True,"fixture_ready":False,"persistence_enabled":True,
            "profile_id":"p","persistent_player_id":"i","world_id":"w","session_id":"s"}
        b={"state":st,"phase":"panel","possessed":True,"input_enabled":False,"ready_epoch":0,
           "pawn_epoch":1,"player_id":"c","seed":None,"scenario":"GP010A_Control"}
        a={**b,"state":{**st,"panel_open":False,"fixture_ready":True},"phase":"gameplay",
           "input_enabled":True,"pawn_epoch":2,"seed":1000}
        return b,a
    def verify(self,b,a,bootstrap=True,rows=(),role="standalone",profile="persistence"):
        from b2_runtime import initial_fixture_evidence
        return initial_fixture_evidence(b,a,role,{"profile":profile,"mode":"sp"},
                                       (1000,"GP010A_Control"),rows,set(),bootstrap)
    def test_initial_fixture_actual_transition(self):
        b,a=self.states()
        self.assertEqual(self.verify(b,a)["reset_interval"],"NOT_APPLICABLE")
    def test_existing_fixture_not_initial(self):
        b,a=self.states();b["state"]["fixture_ready"]=True
        with self.assertRaisesRegex(RuntimeError,"not an uninitialized fixture"):self.verify(b,a)
    def test_initial_requires_bootstrap_authority_profile(self):
        b,a=self.states()
        for opts in ({"bootstrap":False},{"role":"client"},{"profile":"ephemeral"}):
            with self.assertRaisesRegex(RuntimeError,"initial fixture scope"):self.verify(b,a,**opts)
    def test_initial_requires_same_identity_and_epoch(self):
        b,a=self.states()
        for changed in ({**a,"ready_epoch":1},{**a,"player_id":"other"},
                        {**a,"pawn_epoch":1},{**a,"state":{**a["state"],"profile_id":"other"}}):
            with self.assertRaises(RuntimeError):self.verify(b,changed)
    def test_initial_does_not_ignore_actual_reset_interval(self):
        b,a=self.states()
        with self.assertRaisesRegex(RuntimeError,"unexpected native reset interval"):
            self.verify(b,a,rows=[{"operation_id":"new","operation":"reset"}])

class PassiveObservationTests(unittest.TestCase):
    def setUp(self):
        from datetime import datetime,timezone,timedelta
        self.now=datetime(2026,11,29,12,15,50,tzinfo=timezone.utc)
        self.anchor={"version":1,"run_id":"run","session_nonce":"nonce","supervisor_pid":13056,
          "status":"READY","utc":(self.now-timedelta(seconds=35)).isoformat(),
          "roles":{"host":{"pid":22100,"attempt":1},"client":{"pid":27160,"attempt":1}}}
        self.current={**self.anchor,"utc":(self.now-timedelta(seconds=20)).isoformat()}
    def observe(self,current=None,alive=True):
        from b2_bridge import passive_observation_status
        return passive_observation_status(self.current if current is None else current,self.anchor,alive,self.now)
    def test_long_full_guard_passive_only(self):
        from b2_bridge import age
        self.assertGreater(age(self.current,self.now),5)
        self.assertTrue(self.observe())
    def test_reject_foreign_session_role_or_dead_process(self):
        for k,v in (("run_id","other"),("session_nonce","other"),("supervisor_pid",9),
                    ("roles",{**self.current["roles"],"client":{"pid":99,"attempt":2}})):
            self.assertFalse(self.observe({**self.current,k:v}))
        self.assertFalse(self.observe(alive=False))
    def test_reject_nonready_and_clock_errors(self):
        from datetime import timedelta
        for st in ("STARTING","BUSY","COMPLETE","FAIL"):self.assertFalse(self.observe({**self.current,"status":st}))
        for t in (self.now-timedelta(seconds=46),self.now+timedelta(seconds=1),self.now-timedelta(seconds=36)):
            self.assertFalse(self.observe({**self.current,"utc":t.isoformat()}))
        self.assertFalse(self.observe({**self.current,"utc":"bad"}))

if __name__=="__main__":unittest.main()
