"""Driver for the EXISTING Tester neutral PIE post-frame callback.
No process launch, UE import, actor search, timer/tick generation, mutation
or file write. The Tester binds independently verified original actors,
exact reflected UFUNCTION calls and its existing owned evidence archive.
Every returned native string is archived before validation. Only a scoped
passive observation may be accepted, never calibration/gameplay admission.
"""
from completed_step import strict_load, validate_native_packet, require
import hashlib

CONTROL="GP020.ClockControl.v1"
CLOCK="GP020.CompletedStepReview.v1"
PENDING={"OBSERVATION_OR_CLEANUP_PENDING","ABORT_CLEANUP_PENDING"}

class Trial:
    def __init__(self, *, start, poll, abort, archive, expected, target, scenario):
        require(scenario in ("positive","early_abort"),"scenario")
        require(type(target) is int and target==(8 if scenario=="positive" else 256),"predeclared target")
        require(expected.get("solver_token")=="s1" and expected.get("body_tokens")=={"rod":"b2","payload":"b3"},"independent receipt-local tokens")
        self.start,self.poll,self.abort,self.archive=start,poll,abort,archive
        self.expected=expected.copy();self.expected["body_tokens"]=expected["body_tokens"].copy()
        self.target,self.scenario=target,scenario
        self.state="READY";self.calls=0;self.abort_sent=False;self.deadline=False
        self.review=None;self.reason=None;self.receipts=[]
    def _invoke(self, fn, label, *args):
        self.calls+=1
        raw=fn(*args)
        require(type(raw) is str,"exact native reflected FString")
        data=raw.encode("utf-8")
        sha=hashlib.sha256(data).hexdigest()
        # Archive callback must return an independently read-back SHA256 of
        # persisted raw bytes, not simply echo the digest supplied here.
        observed=self.archive(self.calls,label,data,sha)
        self.receipts.append({"call":self.calls,"operation":label,"sha256":sha,"archiveSha256":observed})
        require(observed==sha,"raw archive read-back mismatch")
        p=strict_load(data)
        if p.get("schema")==CONTROL:
            require(type(p.get("status")) is str and type(p.get("closed")) is bool and
                    p.get("force_free_proven") is False and p.get("admission") is False,
                    "invalid native control receipt")
        else:require(p.get("schema")==CLOCK,"unexpected native schema")
        return data,sha,p
    def _fail(self,reason,closed=False):
        self.reason=reason
        self.state="FAIL_CLOSED" if closed else "FAIL_CLEANUP_PENDING"
    def advance(self, *, deadline=False):
        """One invocation per existing natural Tester callback. Deadline is
        an external bound, never a physics timestep. A timed-out observation
        requests abort once then keeps cleanup unproven until real closure.
        """
        if self.state in ("PASS_SCOPED","FAIL_CLOSED","FAIL_UNRESOLVED"):return self.state
        self.deadline=self.deadline or bool(deadline)
        try:
            if self.state=="READY":
                if self.deadline:
                    self._fail("deadline before start",True);return self.state
                _,_,p=self._invoke(self.start,"start",self.target,self.expected["run"],self.expected["nonce"])
                require(p.get("schema")==CONTROL,"start must return control status")
                if p["status"]=="START_ACCEPTED_PENDING" and p["closed"] is False:
                    self.state="RECORDING";return self.state
                self._fail("native start: "+p["status"],p["closed"]);return self.state
            if (self.scenario=="early_abort" or self.deadline or self.state=="FAIL_CLEANUP_PENDING") and not self.abort_sent:
                self.abort_sent=True
                self.state="ABORTING"
                _,_,p=self._invoke(self.abort,"abort",self.expected["run"],self.expected["nonce"])
                return self._abort_result(p)
            raw,sha,p=self._invoke(self.poll,"poll",self.expected["run"],self.expected["nonce"])
            if self.state=="ABORTING" or self.abort_sent:return self._abort_result(p)
            if self.state=="VERIFY_ONE_SHOT":
                if p.get("schema")==CONTROL and p["status"]=="PACKET_ALREADY_TAKEN" and p["closed"] is True:
                    self.state="PASS_SCOPED"
                else:self._fail("one-shot closure not verified",p.get("schema")==CONTROL and p.get("closed") is True)
                return self.state
            if p.get("schema")==CONTROL:
                if p["status"] in PENDING and p["closed"] is False:return self.state
                self._fail("native poll: "+p["status"],p["closed"]);return self.state
            require(not self.deadline and self.scenario=="positive","unexpected packet")
            self.review=validate_native_packet(raw,self.expected,self.target,sha,
                                                require_force_contact=True,expected_anchor_token="b4")
            self.state="VERIFY_ONE_SHOT"
            return self.state
        except (ValueError,TypeError,KeyError,UnicodeError) as exc:
            self._fail("invalid native receipt: "+str(exc))
            # If abort already sent, preserve uncertainty, do not loop/retry.
            if self.abort_sent:self.state="FAIL_UNRESOLVED"
            return self.state
    def _abort_result(self,p):
        if p.get("schema")!=CONTROL:
            self.state="FAIL_UNRESOLVED";self.reason="packet returned after abort";return self.state
        if p["status"] in PENDING and not p["closed"]:return self.state
        if p["status"]=="CLOSED_WITHOUT_PACKET" and p["closed"]:
            if self.scenario=="early_abort" and not self.deadline and self.reason is None:
                self.state="PASS_SCOPED"
            else:self._fail(self.reason or "deadline abort closed",True)
            return self.state
        self._fail("abort closure: "+p["status"],p["closed"])
        if not p["closed"]:self.state="FAIL_UNRESOLVED"
        return self.state
    def exhausted_cleanup_budget(self):
        # Called by existing supervisor when its actual cleanup window ends.
        # Does not terminate UE or assert safe cleanup; supervisor owns stop,
        # exact evidence, protected restore and terminal classification.
        if self.state not in ("PASS_SCOPED","FAIL_CLOSED"):
            self.state="FAIL_UNRESOLVED";self.reason=self.reason or "native closure not observed"
        return self.state
    def result(self):
        return {"status":self.state,"reason":self.reason,"scenario":self.scenario,
                "review":self.review,"receipts":self.receipts.copy(),
                "controlReceiptConsistencyChecked":self.state=="PASS_SCOPED",
                "nativeAttestationVerified":False,"nativeAbortRegistrationProven":False,
                "nativeAbortRemovalProven":False,"forceFreeProven":False,"admission":False}
