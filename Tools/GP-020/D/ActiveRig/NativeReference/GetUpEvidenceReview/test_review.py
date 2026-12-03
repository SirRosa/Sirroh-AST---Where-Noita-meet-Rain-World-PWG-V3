"""New synthetic data only: no controller or native replay."""
import copy,json,unittest
from pathlib import Path
import review as r
def example():
    e=dict(domain="SYNTHETIC",sourceCommit="a"*40,run="mock",world="isolated",actor="rig",
        role="AUTHORITY",baseline="baseline-1",preTick=8,postTick=9,limits=dict(r.LIMITS),bodyIds=["pelvis","foot"],jointIds=["joint"])
    def section(name,data):
        return dict(identity={k:e[k] for k in r.IDENTITY},preTick=e["preTick"],postTick=e["postTick"],
            phase=r.PHASES[name],origin=e["domain"],evidenceSha256="b"*64,data=data)
    s=dict(contactEnumerationComplete=True,foreignLoad=False,points=2,normalImpulseNs=.5,relativeSpeedCmS=2.,comMarginCm=.2)
    a=dict(commandId="c1",readbackComplete=True,noInterveningSolverOrWriter=True,nonzeroApplied=True,
        bodyReadbacks={"pelvis":dict(plannedImpulseJs=1.,observedImpulseJs=1.,resolutionJs=.001),
                       "foot":dict(plannedImpulseJs=-1.,observedImpulseJs=-1.,resolutionJs=.001)},
        limiter=dict(kind="NONE",reduced=False),
        planBudget=dict(origin="MODEL",globalTorqueNm=80,globalWorkJ=1,individualTorqueNm=40,individualWorkJ=.8))
    return e,{k:section(k,d) for k,d in dict(clock=dict(completed=True,confirmedTick=9),
        supportBefore=copy.deepcopy(s),supportAfter=copy.deepcopy(s),command=dict(commandId="c1",nonzeroRequested=True,targetClamped=False,requestedTorqueNmByJoint={"joint":60.}),
        actuation=a,response=dict(rootBeforeCm=0.,rootAfterCm=-1.,comBeforeCm=0.,comAfterCm=-.2,rootAngleAfterRad=.03)).items()}
def get():
    e,s=example();return e,s
class Cases(unittest.TestCase):
    def test_missing_observation_unknown_not_zero(self):
        e,s=get();del s["actuation"]
        x=r.classify(e,s);self.assertEqual(x["classification"],r.UNKNOWN);self.assertEqual(x["fields"]["actuation"],r.UNKNOWN)
        self.assertEqual(x["findings"],[])
    def test_wrong_frame_role_source_phase_domain_or_clock(self):
        for what in ("frame","role","source","phase","model","clock"):
            e,s=get()
            if what=="frame":s["response"]["postTick"]=10
            if what=="role":s["command"]["identity"]["role"]="CLIENT"
            if what=="source":s["response"]["identity"]["sourceCommit"]="f"*40
            if what=="phase":s["supportAfter"]["phase"]="PRE"
            if what=="model":s["supportBefore"]["origin"]="MODEL"
            if what=="clock":s["clock"]["data"]["confirmedTick"]=8
            x=r.classify(e,s);self.assertEqual(x["classification"],r.UNKNOWN);self.assertFalse(x["findings"])
    def test_absent_support_explicit_not_inferred(self):
        e,s=get();s["supportAfter"]["data"].update(points=0,normalImpulseNs=0,relativeSpeedCmS=None,comMarginCm=None)
        x=r.classify(e,s);self.assertIn("POST_SUPPORT_ABSENT",x["findings"]);self.assertNotIn("NO_RISE_DESPITE_APPLIED_COMMAND_AND_LOAD",x["findings"])
    def test_foreign_and_slip_are_distinct(self):
        e,s=get();s["supportBefore"]["data"]["foreignLoad"]=True;s["supportAfter"]["data"]["relativeSpeedCmS"]=21
        x=r.classify(e,s);self.assertEqual(x["findings"],["PRE_FOREIGN_LOAD","POST_SUPPORT_SLIPPING"])
    def test_command_not_applied_requires_explicit_readback(self):
        e,s=get();s["actuation"]["data"]["nonzeroApplied"]=False
        for row in s["actuation"]["data"]["bodyReadbacks"].values():row["observedImpulseJs"]=0.
        self.assertIn("COMMAND_NOT_APPLIED",r.classify(e,s)["findings"])
        s["actuation"]["data"]["readbackComplete"]=False
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
    def test_zero_planned_resultant_not_missed_command(self):
        e,s=get();a=s["actuation"]["data"];a["nonzeroApplied"]=False
        for row in a["bodyReadbacks"].values():row.update(plannedImpulseJs=0.,observedImpulseJs=0.)
        x=r.classify(e,s);self.assertIn("NONZERO_REQUEST_ZERO_RESULTANT_PLAN",x["findings"]);self.assertNotIn("COMMAND_NOT_APPLIED",x["findings"])
    def test_partial_application_not_complete_command(self):
        e,s=get();s["actuation"]["data"]["bodyReadbacks"]["foot"]["observedImpulseJs"]=0.
        x=r.classify(e,s);self.assertIn("COMMAND_PARTIALLY_APPLIED",x["findings"])
        self.assertNotIn("NO_RISE_DESPITE_APPLIED_COMMAND_AND_LOAD",x["findings"])
    def test_boolean_only_and_bad_resultant_unknown(self):
        e,s=get();del s["actuation"]["data"]["bodyReadbacks"]
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
        e,s=get();s["actuation"]["data"]["bodyReadbacks"]["foot"]["observedImpulseJs"]=.0001
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
        e,s=get();s["actuation"]["data"]["bodyReadbacks"]["foot"]["observedImpulseJs"]=-2
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
        e,s=get();del s["command"]["data"]["requestedTorqueNmByJoint"]
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
    def test_explicit_saturation_not_cause(self):
        e,s=get();s["actuation"]["data"]["limiter"]=dict(kind="globalTorqueNm",reduced=True,requested=120,allowed=95)
        x=r.classify(e,s);self.assertIn("ACTUATOR_SATURATION_OBSERVED_NOT_CAUSAL",x["findings"]);self.assertEqual(x["causalConclusion"],r.UNKNOWN)
        s["actuation"]["data"]["limiter"]["requested"]=95
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
    def test_target_clamp_not_actuator_saturation(self):
        e,s=get();s["command"]["data"]["targetClamped"]=True
        x=r.classify(e,s);self.assertEqual(x["fields"]["targetAngleClamp"],"OBSERVED_CLAMP")
        self.assertNotIn("ACTUATOR_SATURATION_OBSERVED_NOT_CAUSAL",x["findings"])
    def test_measured_no_rise_with_load(self):
        e,s=get();x=r.classify(e,s)
        self.assertIn("NO_RISE_DESPITE_APPLIED_COMMAND_AND_LOAD",x["findings"])
        self.assertEqual(x["causalConclusion"],r.UNKNOWN);self.assertFalse(x["nativeUEAcceptance"])
    def test_successful_rise_original_limits_no_full_getup(self):
        e,s=get();s["response"]["data"].update(rootAfterCm=4,comAfterCm=2)
        x=r.classify(e,s);self.assertIn("RISE_OBSERVED_UNDER_ORIGINAL_MODELED_LIMITS",x["findings"])
        self.assertFalse(x["fullGetUpAccepted"]);self.assertFalse(x["solverAdmission"])
        s["actuation"]["data"]["planBudget"]["globalTorqueNm"]=96
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
    def test_endpoint_below_baseline_but_rising_not_no_rise(self):
        e,s=get();s["response"]["data"].update(rootBeforeCm=-3,rootAfterCm=-2,comBeforeCm=-2,comAfterCm=-1)
        self.assertEqual(r.classify(e,s)["fields"]["response"],"PARTIAL_OR_BELOW_RISE_CRITERIA")
    def test_contact_contradiction_and_nonfinite(self):
        e,s=get();s["supportBefore"]["data"]["points"]=0
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
        e,s=get();s["response"]["data"]["rootAfterCm"]=float("nan")
        self.assertEqual(r.classify(e,s)["fields"]["response"],r.UNKNOWN)
    def test_aggregate_cannot_create_step_receipt(self):
        p=json.loads(Path(__file__).with_name("cp10a.json").read_text(encoding="utf-8"))
        for job in p["jobs"]:
            x=r.historical(job["summary"]);self.assertEqual(x["classification"],r.UNKNOWN)
            self.assertTrue(all(v==r.UNKNOWN for v in x["fields"].values()))
            self.assertEqual(x["emitted"]["saturated_targets"],"22")
            self.assertEqual(x["emitted"]["active"],"120")
            self.assertFalse(x["nativeUEAcceptance"])
            with self.assertRaises(ValueError):r.historical(job["summary"]+" active=0")
    def test_wrong_limits_or_no_authority_expected(self):
        e,s=get();e["limits"]["globalTorqueNm"]=96
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
        e,s=get();e["role"]="CLIENT"
        self.assertEqual(r.classify(e,s)["classification"],r.UNKNOWN)
if __name__=="__main__":unittest.main(verbosity=2)
