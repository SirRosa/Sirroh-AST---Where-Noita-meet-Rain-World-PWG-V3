"""Synthetic tests for the exact draft transform and outcome policy."""
import ast
import copy
import hashlib
import unittest
from unittest.mock import patch
import shutdown_control as d

PREFIX = b"""def tick(dt):
 if True:
"""
SUFFIX = b"\n return False\n"
BASE = PREFIX + d.BEFORE + SUFFIX
EXPECTED = PREFIX + d.AFTER + SUFFIX

class Trial:
    state = "READY"
    calls = 0
    abort_sent = False
    receipts = ()
    def advance(self, *a, **k):
        raise AssertionError("must not invoke native Trial")
    def exhausted_cleanup_budget(self):
        raise AssertionError("must not invoke native Trial")

class NoStart(unittest.TestCase):
    def prepared(self):
        with patch.multiple(d, BASE_SHA256=hashlib.sha256(BASE).hexdigest(), BASE_BYTES=len(BASE),
                            CANDIDATE_SHA256=hashlib.sha256(EXPECTED).hexdigest(), CANDIDATE_BYTES=len(EXPECTED)):
            return d.prepare(BASE)
    def test_exact_pins(self):
        with self.assertRaises(ValueError):d.prepare(BASE)
        self.assertEqual(d.BASE_BYTES,15819)
        self.assertEqual(d.CANDIDATE_BYTES,16376)
    def test_single_delta(self):
        changed=self.prepared()
        self.assertEqual(changed,EXPECTED)
        self.assertEqual(changed.replace(d.AFTER,d.BEFORE,1),BASE)
        ast.parse(changed.decode())
    def test_reject_duplicate_missing_changed(self):
        for raw in (b"",BASE+BASE,EXPECTED):
            with self.assertRaises(ValueError):d._replace_once(raw)
    def test_no_native_calls_and_exact_six_callbacks(self):
        state={"phase":"clock"};trial=Trial();actor=object();writes=[];finishes=[]
        ns={"MODE":"positive","state":state,"trial":trial,"owned":actor,
            "started":0,"time":type("T",(),{"monotonic":staticmethod(lambda:1)})()}
        def req(value,message):
            if not value:raise ValueError(message)
        def finish():
            self.assertIs(ns["trial"],trial);self.assertIs(ns["owned"],actor)
            finishes.append(True);state["phase"]="ending"
        ns.update(req=req,write=lambda:writes.append(copy.deepcopy(state)),finish=finish)
        # Execute only authored synthetic fixture, not the UE script.
        exec(compile(EXPECTED,"<synthetic no-start control>","exec"),ns)
        for i in range(6):
            self.assertTrue(ns["tick"](.016))
            self.assertEqual(len(finishes),int(i==5))
        self.assertEqual(len(writes),6)
        c=state["shutdown_control"]
        self.assertEqual(c["trial_calls"],0);self.assertEqual(c["trial_state"],"READY")
        self.assertTrue(c["references_retained"] and c["exposure_complete"])
        self.assertNotIn("clock_result",state)
        state["phase"]="clock"
        with self.assertRaises(ValueError):ns["tick"](.016)
    def state(self):
        return {"phase":"ended","mode":"positive","shutdown_control":{
            "schema":"GP020.ClockNoStartControl.v1","ticker_deltas_s":[.016]*6,
            "trial_calls":0,"trial_state":"READY","trial_receipt_count":0,
            "abort_sent":False,"references_retained":True,"exposure_complete":True}}
    def outcome(self, state=None, **kw):
        args=dict(clock_artifacts=[],external={k:True for k in d.REQUIRED_EXTERNAL},
                  exit_code=0,timeout=False,crash_evidence=False)
        args.update(kw)
        return d.classify(self.state() if state is None else state,**args)
    def test_clean_is_inconclusive(self):
        x=self.outcome()
        self.assertEqual(x["status"],"CONTROL_CLEAN_INCONCLUSIVE")
        self.assertFalse(x["rootCauseProven"] or x["m0aAdmitted"] or x["activationNotNecessaryForReproducedSignature"])
    def test_same_crash_only_disproves_necessity(self):
        x=self.outcome(exit_code=3,crash_evidence=True,signature=copy.deepcopy(d.R04_SIGNATURE))
        self.assertEqual(x["status"],"MATCHING_CRASH_WITHOUT_ACTIVATION")
        self.assertTrue(x["activationNotNecessaryForReproducedSignature"])
        self.assertFalse(x["rootCauseProven"] or x["m0aAdmitted"] or x["m0pMeasurementsChanged"])
    def test_other_crash_and_contradiction(self):
        for changes in ({"exit_code":3,"crash_evidence":True},
                        {"exit_code":0,"crash_evidence":True,"signature":d.R04_SIGNATURE},
                        {"exit_code":3,"crash_evidence":True,"signature":{**d.R04_SIGNATURE,"operation":"write"}}):
            x=self.outcome(**changes)
            self.assertEqual(x["status"],"CONTROL_OTHER_OR_UNRESOLVED_SHUTDOWN_FAILURE")
            self.assertFalse(x["matchingSignature"])
    def test_failed_external_or_timeout_or_native_artifacts(self):
        for k in d.REQUIRED_EXTERNAL:
            a={k2:True for k2 in d.REQUIRED_EXTERNAL};a[k]=False
            self.assertFalse(self.outcome(external=a)["validControl"],k)
        self.assertFalse(self.outcome(timeout=True)["validControl"])
        self.assertFalse(self.outcome(clock_artifacts=["clock-0001-start.json"])["validControl"])
    def test_incomplete_or_native_call_never_accepted(self):
        for key,value in (("ticker_deltas_s",[.016]*5),("ticker_deltas_s",[float("nan")]*6),
                          ("trial_calls",1),("trial_receipt_count",1),("abort_sent",True),
                          ("trial_state","PASS_SCOPED"),("references_retained",False),("exposure_complete",False)):
            s=self.state();s["shutdown_control"][key]=value
            self.assertFalse(self.outcome(s)["validControl"],key)
        s=self.state();s["clock_result"]={"status":"PASS_SCOPED"}
        self.assertFalse(self.outcome(s)["validControl"])

if __name__=="__main__":unittest.main(verbosity=2)
