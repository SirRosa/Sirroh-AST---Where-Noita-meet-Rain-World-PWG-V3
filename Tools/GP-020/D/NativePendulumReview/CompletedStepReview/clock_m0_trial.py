"""Driver for the EXISTING Tester neutral PIE post-frame callback.
No process launch, UE import, actor search, timer/tick generation, mutation
or file write. Tester supplies actual reflected calls, independent identity
and its existing archive. Native attestation remains independent.
"""
from completed_step import strict_load, validate_native_packet, require, integer
import hashlib

CONTROL="GP020.ClockControl.v1"
CLOCK="GP020.CompletedStepReview.v1"
LIFECYCLE="GP020.ClockLifecycle.v1"
PENDING={"OBSERVATION_OR_CLEANUP_PENDING","ABORT_CLEANUP_PENDING"}
BOOL_FIELDS=("quiescent_snapshot","scene_hooks_closed","destroyed_world_closure","observer_registered",
             "native_initialized","unregister_submitted","callback_destroyed","later_quiescent_boundary",
             "abort_requested","invalidated","solver_teardown_seen","explicit_abort_sent")
COUNTS=("target","completed_updates","natural_boundaries","detach_boundary","release_boundary")
FRAMES=("detach_frame","release_frame")
MASKS=(("installed_solver_mask","removed_solver_mask",7),
       ("installed_scene_mask","removed_scene_mask",15),
       ("installed_control_mask","removed_control_mask",3))

def lifecycle(p,expected,target):
    x=p.get("lifecycle")
    if x is None:
        require("lifecycle" not in p,"null lifecycle")
        return None # unsafe/unavailable snapshot; never proof
    keys={"schema","run","nonce","world",*BOOL_FIELDS,*COUNTS,*FRAMES,
          *(n for a,b,_ in MASKS for n in (a,b))}
    require(type(x) is dict and set(x)==keys and x["schema"]==LIFECYCLE,"lifecycle fields")
    require(all(x[k]==expected[k] for k in ("world","run","nonce")) and x["target"]==target,"lifecycle identity/target")
    require(all(type(x[k]) is bool for k in BOOL_FIELDS) and x["quiescent_snapshot"] is True,"lifecycle snapshot type")
    require(all(integer(x[k]) for k in COUNTS) and 0<=x["completed_updates"]<=target,"lifecycle count")
    require(all(type(x[k]) is int and -1<=x[k]<=2147483647 for k in FRAMES),"lifecycle frame")
    for a,b,maxmask in MASKS:
        require(integer(x[a]) and integer(x[b]) and x[a]<=maxmask and x[b]&~x[a]==0,"lifecycle native handle accounting")
    require(not x["native_initialized"] or x["observer_registered"],"initialization without registration")
    require(not x["callback_destroyed"] or x["observer_registered"],"destruction without registration")
    require(not x["unregister_submitted"] or (x["observer_registered"] and x["detach_boundary"]>0 and x["detach_frame"]>=0),"unregister without registration/boundary")
    require(not x["completed_updates"] or x["native_initialized"],"updates without initialization")
    require(x["detach_boundary"]<=x["natural_boundaries"] and x["release_boundary"]<=x["natural_boundaries"],"future boundary")
    if x["later_quiescent_boundary"]:
        require(x["release_boundary"]>x["detach_boundary"]>0 and x["release_frame"]>=x["detach_frame"]>=0,"later native boundary")
    else:
        require(x["release_boundary"]==0 and x["release_frame"]==-1,"fabricated release boundary")
    require(p.get("destroyed_world_closure") is x["destroyed_world_closure"],"world closure mismatch")
    return x

def ready_for_attached_abort(x,target):
    return bool(x and x["observer_registered"] and x["native_initialized"] and
                0<x["completed_updates"]<target and x["natural_boundaries"]>0 and
                all(x[a]==mask and x[b]==0 for a,b,mask in MASKS) and
                not any(x[k] for k in ("abort_requested","explicit_abort_sent","invalidated","unregister_submitted",
                                      "callback_destroyed","scene_hooks_closed","solver_teardown_seen","destroyed_world_closure")))

def closed_lifecycle(x,target,aborted,before=None):
    if not x:return False
    if not (x["observer_registered"] and x["native_initialized"] and x["unregister_submitted"] and
            x["callback_destroyed"] and x["later_quiescent_boundary"] and x["scene_hooks_closed"] and
            not x["solver_teardown_seen"] and not x["destroyed_world_closure"] and
            all(x[a]==x[b]==mask for a,b,mask in MASKS) and
            x["release_frame"]>x["detach_frame"]>=0):
        return False
    if aborted:
        return bool(before and ready_for_attached_abort(before,target) and
                    x["explicit_abort_sent"] and x["abort_requested"] and x["invalidated"] and
                    before["completed_updates"]<=x["completed_updates"]<target and
                    x["detach_boundary"]>=before["natural_boundaries"])
    return (x["completed_updates"]==target and not x["explicit_abort_sent"] and
            not x["abort_requested"] and not x["invalidated"])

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
        self.before_abort=None;self.final_lifecycle=None;self.last_lifecycle=None
        self.abort_receipt_consistent=False;self.normal_receipt_consistent=False
    def _invoke(self, fn, label, *args):
        self.calls+=1
        raw=fn(*args)
        require(type(raw) is str,"exact native reflected FString")
        data=raw.encode("utf-8");sha=hashlib.sha256(data).hexdigest()
        observed=self.archive(self.calls,label,data,sha)
        self.receipts.append({"call":self.calls,"operation":label,"sha256":sha,"archiveSha256":observed})
        require(observed==sha,"raw archive read-back mismatch")
        p=strict_load(data);x=None
        if p.get("schema")==CONTROL:
            require(type(p.get("status")) is str and type(p.get("closed")) is bool and
                    p.get("force_free_proven") is False and p.get("admission") is False,"invalid native control receipt")
            x=lifecycle(p,self.expected,self.target)
            if x:
                prev=self.last_lifecycle
                if prev:
                    require(all(x[k]>=prev[k] for k in ("completed_updates","natural_boundaries")),"lifecycle went backwards")
                    for a,b,_ in MASKS:
                        require(x[a]&prev[a]==prev[a] and x[b]&prev[b]==prev[b],"native handle acknowledgements regressed")
                    for k in ("observer_registered","native_initialized","unregister_submitted","callback_destroyed",
                              "later_quiescent_boundary","scene_hooks_closed","explicit_abort_sent","abort_requested","invalidated","solver_teardown_seen"):
                        require(not prev[k] or x[k],"native lifecycle marker regressed")
                self.last_lifecycle=x
        else:require(p.get("schema")==CLOCK,"unexpected native schema")
        return data,sha,p,x
    def _fail(self,reason,closed=False):
        self.reason=reason;self.state="FAIL_CLOSED" if closed else "FAIL_CLEANUP_PENDING"
    def advance(self, *, deadline=False):
        """One invocation per existing natural Tester callback. A deadline
        requests abort once. Never force a tick or claim missing cleanup.
        """
        if self.state in ("PASS_SCOPED","FAIL_CLOSED","FAIL_UNRESOLVED"):return self.state
        self.deadline=self.deadline or bool(deadline)
        try:
            if self.state=="READY":
                if self.deadline:self._fail("deadline before start",True);return self.state
                _,_,p,_=self._invoke(self.start,"start",self.target,self.expected["run"],self.expected["nonce"])
                require(p.get("schema")==CONTROL,"start must return control status")
                if p["status"]=="START_ACCEPTED_PENDING" and p["closed"] is False:
                    self.state="RECORDING";return self.state
                self._fail("native start: "+p["status"],p["closed"]);return self.state
            if (self.state=="ATTACHED_READY" or self.deadline or self.state=="FAIL_CLEANUP_PENDING") and not self.abort_sent:
                self.abort_sent=True;self.state="ABORTING"
                _,_,p,x=self._invoke(self.abort,"abort",self.expected["run"],self.expected["nonce"])
                return self._abort_result(p,x)
            raw,sha,p,x=self._invoke(self.poll,"poll",self.expected["run"],self.expected["nonce"])
            if self.abort_sent:return self._abort_result(p,x)
            if self.state=="VERIFY_ONE_SHOT":
                if p.get("schema")==CONTROL and p["status"]=="PACKET_ALREADY_TAKEN" and p["closed"] is True:
                    self.final_lifecycle=x
                    self.normal_receipt_consistent=closed_lifecycle(x,self.target,False)
                    if self.normal_receipt_consistent:self.state="PASS_SCOPED"
                    else:self._fail("normal native lifecycle receipt incomplete",True)
                else:self._fail("one-shot closure not verified",p.get("schema")==CONTROL and p.get("closed") is True)
                return self.state
            if p.get("schema")==CONTROL:
                if p["status"] in PENDING and p["closed"] is False:
                    if self.scenario=="early_abort" and ready_for_attached_abort(x,self.target):
                        self.before_abort=x;self.state="ATTACHED_READY"
                    return self.state
                self._fail("native poll: "+p["status"],p["closed"]);return self.state
            require(not self.deadline and self.scenario=="positive","unexpected packet")
            self.review=validate_native_packet(raw,self.expected,self.target,sha,
                                                require_force_contact=True,expected_anchor_token="b4")
            self.state="VERIFY_ONE_SHOT";return self.state
        except Exception as exc:
            # Reflected-call and archive exceptions also leave the native
            # session uncertain. Preserve the exact class, request at most
            # one abort, never repeat the failed call or invent closure.
            self._fail("native call/receipt failed: "+type(exc).__name__+": "+str(exc))
            if self.abort_sent:self.state="FAIL_UNRESOLVED"
            return self.state
    def _abort_result(self,p,x):
        if p.get("schema")!=CONTROL:
            self.state="FAIL_UNRESOLVED";self.reason="packet returned after abort";return self.state
        if p["status"] in PENDING and not p["closed"]:return self.state
        if p["status"]=="CLOSED_WITHOUT_PACKET" and p["closed"]:
            self.final_lifecycle=x
            self.abort_receipt_consistent=closed_lifecycle(x,self.target,True,self.before_abort)
            if self.scenario=="early_abort" and not self.deadline and self.reason is None and self.abort_receipt_consistent:
                self.state="PASS_SCOPED"
            else:self._fail(self.reason or "abort closed; attached native lifecycle not proved or deadline",True)
            return self.state
        self._fail("abort closure: "+p["status"],p["closed"])
        if not p["closed"]:self.state="FAIL_UNRESOLVED"
        return self.state
    def exhausted_cleanup_budget(self):
        if self.state not in ("PASS_SCOPED","FAIL_CLOSED"):
            self.state="FAIL_UNRESOLVED";self.reason=self.reason or "native closure not observed"
        return self.state
    def result(self):
        return {"status":self.state,"reason":self.reason,"scenario":self.scenario,
                "review":self.review,"receipts":self.receipts.copy(),
                "controlReceiptConsistencyChecked":self.state=="PASS_SCOPED",
                "beforeAbortLifecycle":self.before_abort,"finalLifecycle":self.final_lifecycle,
                "normalLifecycleReceiptConsistent":self.normal_receipt_consistent,
                "abortLifecycleReceiptConsistent":self.abort_receipt_consistent,
                "nativeAttestationVerified":False,"nativeAbortRegistrationProven":False,
                "nativeAbortRemovalProven":False,"forceFreeProven":False,"admission":False}
