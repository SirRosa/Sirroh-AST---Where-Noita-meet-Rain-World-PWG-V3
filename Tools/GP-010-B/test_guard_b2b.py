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

if __name__=="__main__":unittest.main()
