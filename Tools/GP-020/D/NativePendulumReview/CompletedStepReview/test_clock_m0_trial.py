import copy
import hashlib
import json
import unittest
from clock_m0_trial import Trial
from test_completed_step import joint_packet, EXPECTED

def life(target=256,completed=1,closed=False,abort=False):
    return {"schema":"GP020.ClockLifecycle.v1",**{k:EXPECTED[k] for k in ("world","run","nonce")},
            "target":target,"completed_updates":completed,"natural_boundaries":5 if closed else 2,
            "quiescent_snapshot":True,"scene_hooks_closed":closed,"destroyed_world_closure":False,
            "observer_registered":True,"native_initialized":True,"unregister_submitted":closed,
            "callback_destroyed":closed,"later_quiescent_boundary":closed,
            "abort_requested":abort,"explicit_abort_sent":abort,"invalidated":abort,"solver_teardown_seen":False,
            "installed_solver_mask":7,"removed_solver_mask":7 if closed else 0,
            "installed_scene_mask":15,"removed_scene_mask":15 if closed else 0,
            "installed_control_mask":3,"removed_control_mask":3 if closed else 0,
            "detach_boundary":3 if closed else 0,"release_boundary":5 if closed else 0,
            "detach_frame":20 if closed else -1,"release_frame":21 if closed else -1}
def control(status,closed,witness=None):
    p={"schema":"GP020.ClockControl.v1","status":status,"closed":closed,"admission":False,"force_free_proven":False}
    if witness is not None:p.update(lifecycle=witness,destroyed_world_closure=witness["destroyed_world_closure"])
    return json.dumps(p)
class ClockTrial(unittest.TestCase):
    def make(self,start,polls,aborts=(),scenario="positive"):
        self.calls=[];self.archives=[]
        expected=copy.deepcopy(EXPECTED)
        expected["solver_token"]="s1";expected["body_tokens"]={"rod":"b2","payload":"b3"}
        self.expected=expected
        def fn(name,values):
            it=iter(values)
            def call(*args):
                self.calls.append((name,args));return next(it)
            return call
        def archive(*a):
            self.archives.append(a)
            # Synthetic tests rehash archived bytes, never claim native IO.
            return hashlib.sha256(self.archives[-1][2]).hexdigest()
        return Trial(start=fn("start",[start]),poll=fn("poll",polls),abort=fn("abort",aborts),
                     archive=archive,expected=expected,
                     target=8 if scenario=="positive" else 256,scenario=scenario)
    def packet(self):
        p=joint_packet()
        p["solver_token"]="s1";p["body_tokens"]={"rod":"b2","payload":"b3"}
        u=p["updates"];w=p["force_contact_witness"]
        # Extend synthetic fixture only; no fabricated native evidence.
        dt=u[0]["events"][0]["outer_dt_s"];t=u[0]["events"][0]["time_s"];f=u[0]["events"][0]["frame"]
        allu=[];allw=[]
        for i in range(8):
            x=copy.deepcopy(u[i%3]);y=copy.deepcopy(w[i%3]);x["sequence"]=i;y["sequence"]=i;y["frame"]=f+i
            for j,e in enumerate(x["events"]):
                e["solver_token"]="s1";e["frame"]=f+i+int(j>=4);e["time_s"]=t+(i+int(j>=4))*dt;e["outer_dt_s"]=dt
                for body,token in zip(e.get("bodies",[]),("b2","b3")):body["body_token"]=token
            for field in ("pre_integrate","post_integrate"):
                for body,token in zip(y[field],("b2","b3")):body["body_token"]=token;body["frame"]=f+i
            y["post_solve"]["frame"]=f+i
            for j,row in enumerate(y["joint_post_solve"]["rows"]):row["frame"]=f+i;row["a"]="b2";row["b"]="b4" if j==0 else "b3"
            allu.append(x);allw.append(y)
        p.update(updates=allu,force_contact_witness=allw,recorded_updates=8)
        return json.dumps(p)
    def test_positive_one_shot(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False),self.packet(),control("PACKET_ALREADY_TAKEN",True,life(8,8,True))])
        for expected in ("RECORDING","RECORDING","VERIFY_ONE_SHOT","PASS_SCOPED"):self.assertEqual(t.advance(),expected)
        self.assertEqual(len(self.archives),4)
        self.assertTrue(all(hashlib.sha256(a[2]).hexdigest()==a[3] for a in self.archives))
        self.assertEqual(t.result()["review"]["completedIntervals"],8);self.assertFalse(t.result()["admission"])
    def test_early_abort(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False),control("OBSERVATION_OR_CLEANUP_PENDING",False,life()),control("CLOSED_WITHOUT_PACKET",True,life(256,2,True,True))],[control("ABORT_CLEANUP_PENDING",False)],"early_abort")
        for expected in ("RECORDING","RECORDING","ATTACHED_READY","ABORTING","PASS_SCOPED"):self.assertEqual(t.advance(),expected)
        self.assertEqual([x[0] for x in self.calls],["start","poll","poll","abort","poll"])
        self.assertTrue(t.result()["abortLifecycleReceiptConsistent"])
        self.assertIsNone(t.result()["review"])
        self.assertFalse(t.result()["nativeAbortRegistrationProven"])
        self.assertFalse(t.result()["nativeAbortRemovalProven"])
    def test_deadline_requests_abort_once(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("CLOSED_WITHOUT_PACKET",True)],[control("ABORT_CLEANUP_PENDING",False)])
        self.assertEqual(t.advance(),"RECORDING")
        self.assertEqual(t.advance(deadline=True),"ABORTING")
        self.assertEqual(t.advance(deadline=True),"FAIL_CLOSED")
    def test_no_session_start_denied(self):
        t=self.make(control("START_DENIED_NO_NATIVE_SESSION",True),[])
        self.assertEqual(t.advance(),"FAIL_CLOSED")
        self.assertEqual(len(self.calls),1)
    def test_partial_install_cleanup(self):
        t=self.make(control("START_FAILED_CLEANUP_PENDING",False),[],[control("CLOSED_WITHOUT_PACKET",True)])
        self.assertEqual(t.advance(),"FAIL_CLEANUP_PENDING")
        self.assertEqual(t.advance(),"FAIL_CLOSED")
    def test_unresolved_not_success(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False)], [control("ABORT_CLEANUP_PENDING",False)],"early_abort")
        t.advance();t.advance();t.advance(deadline=True)
        self.assertEqual(t.exhausted_cleanup_budget(),"FAIL_UNRESOLVED")
        self.assertFalse(t.result()["admission"])
    def test_bad_packet_archived_and_abort_requested(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),['{"schema":"GP020.CompletedStepReview.v1"}'],[control("CLOSED_WITHOUT_PACKET",True)])
        t.advance();self.assertEqual(t.advance(),"FAIL_CLEANUP_PENDING");self.assertEqual(len(self.archives),2)
        self.assertEqual(t.advance(),"FAIL_CLOSED")
    def test_archive_mismatch_not_pass(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[],[control("CLOSED_WITHOUT_PACKET",True)])
        archive=t.archive
        t.archive=lambda *a:"bad" if a[0]==1 else archive(*a)
        self.assertEqual(t.advance(),"FAIL_CLEANUP_PENDING")
        self.assertEqual(t.advance(),"FAIL_CLOSED")
        self.assertFalse(t.result()["controlReceiptConsistencyChecked"])
    def test_abort_without_prior_attachment_never_passes(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("CLOSED_WITHOUT_PACKET",True,life(256,2,True,True))],
                    [control("ABORT_CLEANUP_PENDING",False)],"early_abort")
        t.advance();self.assertEqual(t.advance(deadline=True),"ABORTING")
        self.assertEqual(t.advance(),"FAIL_CLOSED");self.assertFalse(t.result()["abortLifecycleReceiptConsistent"])
    def test_closed_status_alone_insufficient(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False,life())],
                    [control("CLOSED_WITHOUT_PACKET",True)],"early_abort")
        t.advance();self.assertEqual(t.advance(),"ATTACHED_READY")
        self.assertEqual(t.advance(),"FAIL_CLOSED")
    def test_abort_missing_exact_removal_or_later_frame(self):
        for key,val in (("removed_solver_mask",3),("removed_scene_mask",7),("removed_control_mask",1),
                        ("callback_destroyed",False),("release_frame",20),("invalidated",False),
                        ("solver_teardown_seen",True),("destroyed_world_closure",True),("completed_updates",256)):
            w=life(256,2,True,True);w[key]=val
            t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False,life())],
                        [control("CLOSED_WITHOUT_PACKET",True,w)],"early_abort")
            t.advance();t.advance();self.assertEqual(t.advance(),"FAIL_CLOSED",key)
    def test_lifecycle_identity_and_type_rejected(self):
        for key,val in (("run","foreign"),("target",8),("native_initialized",1),("quiescent_snapshot",False),("removed_solver_mask",8)):
            w=life();w[key]=val
            t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False,w)],[], "early_abort")
            t.advance();self.assertEqual(t.advance(),"FAIL_CLEANUP_PENDING",key)
    def test_lifecycle_regression_rejected(self):
        x=life(completed=2);y=life(completed=1)
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False,x)],
                    [control("ABORT_CLEANUP_PENDING",False,y)],"early_abort")
        t.advance();t.advance();self.assertEqual(t.advance(),"FAIL_UNRESOLVED")
    def test_positive_without_normal_lifecycle_fails(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[self.packet(),control("PACKET_ALREADY_TAKEN",True)])
        t.advance();t.advance();self.assertEqual(t.advance(),"FAIL_CLOSED")
    def test_reflection_exception_requests_one_abort(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[],[control("CLOSED_WITHOUT_PACKET",True)])
        def fail(*args):raise RuntimeError("actual reflected call failed")
        t.poll=fail
        t.advance();self.assertEqual(t.advance(),"FAIL_CLEANUP_PENDING")
        self.assertIn("RuntimeError",t.reason)
        self.assertEqual(t.advance(),"FAIL_CLOSED")
    def test_abort_exception_keeps_native_closure_unknown(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False,life())],[],"early_abort")
        def fail(*args):raise OSError("abort call failed")
        t.abort=fail;t.advance();t.advance()
        self.assertEqual(t.advance(),"FAIL_UNRESOLVED")
        self.assertIn("OSError",t.reason)
        self.assertEqual(t.advance(),"FAIL_UNRESOLVED")
if __name__=="__main__":unittest.main(verbosity=2)
