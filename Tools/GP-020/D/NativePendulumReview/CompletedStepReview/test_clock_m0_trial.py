import copy
import hashlib
import json
import unittest
from clock_m0_trial import Trial
from test_completed_step import joint_packet, EXPECTED

def control(status,closed):
    return json.dumps({"schema":"GP020.ClockControl.v1","status":status,"closed":closed,"admission":False,"force_free_proven":False})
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
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("OBSERVATION_OR_CLEANUP_PENDING",False),self.packet(),control("PACKET_ALREADY_TAKEN",True)])
        for expected in ("RECORDING","RECORDING","VERIFY_ONE_SHOT","PASS_SCOPED"):self.assertEqual(t.advance(),expected)
        self.assertEqual(len(self.archives),4)
        self.assertTrue(all(hashlib.sha256(a[2]).hexdigest()==a[3] for a in self.archives))
        self.assertEqual(t.result()["review"]["completedIntervals"],8);self.assertFalse(t.result()["admission"])
    def test_early_abort(self):
        t=self.make(control("START_ACCEPTED_PENDING",False),[control("CLOSED_WITHOUT_PACKET",True)],[control("ABORT_CLEANUP_PENDING",False)],"early_abort")
        for expected in ("RECORDING","ABORTING","PASS_SCOPED"):self.assertEqual(t.advance(),expected)
        self.assertEqual([x[0] for x in self.calls],["start","abort","poll"])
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
        t=self.make(control("START_ACCEPTED_PENDING",False),[],[control("ABORT_CLEANUP_PENDING",False)],"early_abort")
        t.advance();t.advance()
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
if __name__=="__main__":unittest.main(verbosity=2)
