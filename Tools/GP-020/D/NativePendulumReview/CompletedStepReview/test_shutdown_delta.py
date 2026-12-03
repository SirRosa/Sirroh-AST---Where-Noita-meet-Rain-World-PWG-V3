"""Only synthetic local Python fixtures; no UE/process/host activity."""
import ast
import hashlib
import unittest
from unittest.mock import patch
import shutdown_delta as d

# Match the retained tick's nesting/one-space indentation convention.
PREFIX = b"""def tick(status):
 global owned,trial
 if True:
  if True:
   if status in ('PASS_SCOPED','FAIL_CLOSED','FAIL_UNRESOLVED'):
"""
SUFFIX = b"\n   return True\n"
BASE = PREFIX + d.BEFORE + SUFFIX
EXPECTED = PREFIX + d.AFTER + SUFFIX

class Trial:
    def result(self):
        return {"status":"fixture","receipts":[{"sha256":"synthetic"}]}

class ShutdownDelta(unittest.TestCase):
    def prepared(self):
        # Exercise exact production prepare logic with synthetic identity;
        # never claim this fixture is the actual R04 retained script.
        with patch.multiple(d, BASE_SHA256=hashlib.sha256(BASE).hexdigest(), BASE_BYTES=len(BASE),
                            CANDIDATE_SHA256=hashlib.sha256(EXPECTED).hexdigest(), CANDIDATE_BYTES=len(EXPECTED)):
            return d.prepare(BASE)
    def test_exact_pins_not_synthetic(self):
        with self.assertRaises(ValueError):d.prepare(BASE)
        self.assertEqual(d.BASE_BYTES,15819)
        self.assertEqual(d.CANDIDATE_BYTES,16245)
    def test_one_delta_and_syntax(self):
        data=self.prepared()
        self.assertEqual(data,EXPECTED)
        self.assertEqual(data.replace(d.AFTER,d.BEFORE,1),BASE)
        ast.parse(data.decode())
    def test_reject_duplicate_and_already_changed(self):
        for raw in (b"",BASE+BASE,EXPECTED,BASE.replace(d.BEFORE,b"    finish()")):
            with self.assertRaises(ValueError):d._replace_once(raw)
    def test_wrong_candidate_hash_fails(self):
        with patch.multiple(d, BASE_SHA256=hashlib.sha256(BASE).hexdigest(), BASE_BYTES=len(BASE),
                            CANDIDATE_SHA256="0"*64, CANDIDATE_BYTES=len(EXPECTED)):
            with self.assertRaises(ValueError):d.prepare(BASE)
    def test_terminal_abort_preserves_result_before_reference_release(self):
        self.run_fixture("early_abort","PASS_SCOPED",True)
    def test_positive_path_unchanged(self):
        self.run_fixture("positive","PASS_SCOPED",False)
    def test_failed_or_unresolved_abort_not_promoted(self):
        for status in ("FAIL_CLOSED","FAIL_UNRESOLVED"):
            self.run_fixture("early_abort",status,False)
    def run_fixture(self,mode,status,release):
        state={};events=[];trial=Trial();actor=object()
        ns={"MODE":mode,"trial":trial,"owned":actor,"state":state}
        def record(name):
            events.append((name,ns["trial"] is None,ns["owned"] is None,state.copy()))
        ns.update(write=lambda:record("write"),finish=lambda:record("finish"))
        # Execute only the authored synthetic function above, never the
        # retained UE script or any input bytes.
        exec(compile(EXPECTED,"<synthetic terminal fixture>","exec"),ns)
        self.assertTrue(ns["tick"](status))
        self.assertEqual(events[0][0:3],("write",False,False))
        self.assertEqual(events[0][3]["clock_result"],trial.result())
        self.assertEqual(events[-1][0:3],("finish",release,release))
        self.assertEqual(state["clock_result"],trial.result())
        self.assertEqual(state["completed"],status=="PASS_SCOPED")
        self.assertEqual("python_ref_release" in state,release)
        if release:
            self.assertEqual(events[1][0:3],("write",True,True))
            self.assertTrue(all(state["python_ref_release"].values()))
        else:self.assertEqual(len(events),2)

if __name__=="__main__":unittest.main(verbosity=2)
