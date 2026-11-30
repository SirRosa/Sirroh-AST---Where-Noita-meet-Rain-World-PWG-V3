"""AUTO-08 policy and bounded passive evidence; no Win32 or input operations."""
import threading,time,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"Runner"))
from protocol import require,utc
STRICT="strict_zero_event"
TOLERATED="observed_focus_tolerated"
EVENTS=("foreground_event","foreground_poll","show_event","visible_top_level","foreground_left_owned")
LIMIT=128
def policy(value=STRICT):
    require(type(value) is str and value in (STRICT,TOLERATED),"invalid focus policy")
    return value
def config_policy(c):return policy(c.get("focus_policy",STRICT))
def review_policy(record,mode,risk=False):
    require(record.get("focus_policy",STRICT)==mode,"review focus policy mismatch")
    if risk:
        require(record.get("operator_focus_risk_accepted",False) is (mode==TOLERATED),"explicit operator focus risk acceptance required")
class FocusLedger:
    def __init__(self):
        self.lock=threading.Lock();self.rows={};self.counts={k:0 for k in EVENTS}
        self.dropped=0;self.first=None;self.last=None;self.foreground=None
        self.foreground_state="unknown";self.last_loss=None;self.polls=0;self.unknown=0;self.last_poll_ns=0
    def _record(self,pid,hwnd,event):
        require(type(pid) is int and pid>0 and type(hwnd) is int and hwnd>0 and event in EVENTS,"invalid owned observation")
        now=time.monotonic_ns();stamp=utc();key=(event,pid,hwnd)
        self.counts[event]+=1
        if self.first is None:self.first=stamp
        self.last=stamp
        if key in self.rows:
            r=self.rows[key];r["count"]+=1;r["last_utc"]=stamp;r["last_ns"]=now
        elif len(self.rows)<LIMIT:
            self.rows[key]={"event":event,"pid":pid,"hwnd":hwnd,"count":1,
                "first_utc":stamp,"last_utc":stamp,"first_ns":now,"last_ns":now}
        else:self.dropped+=1
        if event=="foreground_left_owned":self.last_loss={"pid":pid,"hwnd":hwnd,"ns":now,"utc":stamp,
            "owned_focus_count":self.counts["foreground_event"]+self.counts["foreground_poll"],"unknown_samples":self.unknown}
    def record(self,pid,hwnd,event):
        with self.lock:self._record(pid,hwnd,event)
    def poll_foreground(self,owned,known):
        # Only actual owned PID/HWND stored; a foreign foreground is a boolean observation.
        with self.lock:
            self.polls+=1;self.last_poll_ns=time.monotonic_ns()
            if owned:
                self._record(*owned,"foreground_poll")
                self.foreground=owned;self.foreground_state="owned"
            elif known:
                if self.foreground:self._record(*self.foreground,"foreground_left_owned")
                self.foreground=None;self.foreground_state="nonowned"
            else:
                self.foreground=None;self.foreground_state="unknown";self.unknown+=1
    def snapshot(self):
        with self.lock:return {"ns":time.monotonic_ns(),"poll_samples":self.polls,"last_poll_ns":self.last_poll_ns,
            "foreground":self.foreground_state,"owned_focus_count":self.counts["foreground_event"]+self.counts["foreground_poll"],
            "unknown_samples":self.unknown,"observation_count":sum(self.counts.values()),
            "last_loss":dict(self.last_loss) if self.last_loss else None}
    def evidence(self):
        with self.lock:return {"owned_events":[dict(r) for r in self.rows.values()],
            "event_counts":dict(self.counts),"observation_count":sum(self.counts.values()),"dropped_observations":self.dropped,
            "first_observed_utc":self.first,"last_observed_utc":self.last,
            "last_focus_loss":dict(self.last_loss) if self.last_loss else None}
def validate_audit(z,mode,enforce_policy=True):
    mode=policy(mode)
    require(isinstance(z,dict) and z.get("schema_version")==2 and z.get("focus_policy")==mode,"audit schema/policy")
    require(z.get("thread_stopped") is True and type(z.get("poll_samples")) is int and z["poll_samples"]>0,"audit not healthy/stopped")
    require(z.get("fault") is None,"audit fault")
    require("policy_violation" in z and (z["policy_violation"] is None or isinstance(z["policy_violation"],str) and bool(z["policy_violation"])),"audit policy violation schema")
    counts=z.get("event_counts");rows=z.get("owned_events")
    require(isinstance(counts,dict) and set(counts)==set(EVENTS) and all(type(n) is int and n>=0 for n in counts.values()),"audit counts")
    total=z.get("observation_count");dropped=z.get("dropped_observations")
    require(type(total) is int and total==sum(counts.values()) and type(dropped) is int and 0<=dropped<=total,"audit count totals")
    require(isinstance(rows,list) and len(rows)<=LIMIT,"audit row cap")
    seen=set();stored={k:0 for k in EVENTS}
    for r in rows:
        require(isinstance(r,dict) and set(r)=={"event","pid","hwnd","count","first_utc","last_utc","first_ns","last_ns"},"audit row schema")
        event,pid,hwnd=r["event"],r["pid"],r["hwnd"]
        require(event in EVENTS and all(type(v) is int and v>0 for v in (pid,hwnd,r["count"],r["first_ns"],r["last_ns"])) and r["first_ns"]<=r["last_ns"],"audit row values")
        require(all(isinstance(r[k],str) and r[k] for k in ("first_utc","last_utc")),"audit row timestamp")
        key=(event,pid,hwnd);require(key not in seen,"duplicate audit row");seen.add(key);stored[event]+=r["count"]
    require(all(stored[k]<=counts[k] for k in EVENTS) and sum(stored.values())+dropped==total,"audit inconsistent observations")
    require(dropped==0 or len(rows)==LIMIT,"audit premature drop")
    for k in ("first_observed_utc","last_observed_utc"):
        require((isinstance(z.get(k),str) and bool(z[k])) if total else z.get(k) is None,"audit observation timestamps")
    loss=z.get("last_focus_loss")
    if counts["foreground_left_owned"]:
        require(isinstance(loss,dict) and set(loss)=={"pid","hwnd","ns","utc","owned_focus_count","unknown_samples"} and all(type(loss[k]) is int and loss[k]>0 for k in ("pid","hwnd","ns")) and isinstance(loss["utc"],str) and bool(loss["utc"])
            and type(loss["owned_focus_count"]) is int and 0<loss["owned_focus_count"]<=counts["foreground_event"]+counts["foreground_poll"]
            and type(loss["unknown_samples"]) is int and loss["unknown_samples"]>=0,"focus-loss evidence")
    else:require(loss is None,"unexpected focus-loss evidence")
    violation=z["policy_violation"]
    require(bool(violation)==(mode==STRICT and total>0),"audit policy violation inconsistent")
    if enforce_policy:require(violation is None,"strict policy observed exposure")
    return z
def audit_ok(z,mode,enforce_policy=True):
    try:validate_audit(z,mode,enforce_policy);return True
    except Exception:return False
def preprobe_audit_check(z,v,c,role,spec):
    mode=config_policy(c);validate_audit(z,mode)
    require(z.get("stage")=="preprobe" and z.get("observation_scope")==("preprobe_host_session" if c.get("mode")=="host_smoke" else "preprobe_pair_session")
        and z.get("run_id")==c["run_id"] and z.get("role")==role and z.get("pid")==v["pid"]
        and z.get("build_id")==c["build"]["id"] and z.get("result_sha256")==spec["result_sha256"]
        and z.get("approval_sha256")==v.get("preprobe_approval_sha256")
        and z.get("config_sha256")==v.get("preprobe_config_sha256")
        and v.get("focus_policy")==mode and v.get("exit")==0
        and v.get("production_saves_match") is True,"preprobe audit identity/policy")
    for k in ("approval_sha256","config_sha256"):
        require(isinstance(z.get(k),str) and len(z[k])==64 and all(ch in "0123456789abcdef" for ch in z[k]),"preprobe approval/config hash")
def preprobe_audit_record(vis,c,role,v,result_sha):
    z={**vis,"stage":"preprobe","run_id":c["run_id"],"role":role,"pid":v["pid"],
       "build_id":c["build"]["id"],"approval_sha256":v["preprobe_approval_sha256"],
       "config_sha256":v["preprobe_config_sha256"],"observation_scope":("preprobe_host_session" if c.get("mode")=="host_smoke" else "preprobe_pair_session"),"result_sha256":result_sha}
    preprobe_audit_check(z,v,c,role,{"result_sha256":result_sha});return z

def case_focus(case,pid,before,after,raw):
    # Conservative: a complete positive native oracle AFTER a sampled natural owned->foreign transition,
    # same role, fresh non-owned foreground polls, no observed re-entry/unknown sample.
    # This never proves continuous focus between polls or that a key held DURING the transition survived.
    loss=before["last_loss"];positive=case["kind"] in ("gait","move","jump","contact")
    covered=bool(loss and loss["pid"]==pid and loss==after["last_loss"] and loss["ns"]<=before["ns"]
        and before["foreground"]==after["foreground"]=="nonowned"
        and before["owned_focus_count"]==loss["owned_focus_count"] and before["unknown_samples"]==loss["unknown_samples"]
        and before["ns"]-before["last_poll_ns"]<=250_000_000 and after["ns"]-after["last_poll_ns"]<=250_000_000
        and after["last_poll_ns"]>=before["ns"] and after["poll_samples"]>before["poll_samples"]
        and after["owned_focus_count"]==before["owned_focus_count"] and after["unknown_samples"]==before["unknown_samples"])
    return {"id":case["id"],"role":case["role"],"kind":case["kind"],"pid":pid,"raw_status":raw,
        "before":before,"after":after,"continuity":"PASS_SCOPED_AFTER_OBSERVED_TRANSITION" if positive and raw=="PASS" and covered else "NOT_VERIFIED"}
def focus_report(result,mode,gameplay=False):
    z=result.get("visibility_audit") or {};healthy=audit_ok(z,mode,enforce_policy=False);gate=audit_ok(z,mode)
    counts=z.get("event_counts") or {};n=z.get("observation_count")
    cases=result.get("focus_cases",[])
    passed=[r["id"] for r in cases if r["continuity"]=="PASS_SCOPED_AFTER_OBSERVED_TRANSITION"]
    loss=counts.get("foreground_left_owned",0)
    if not gameplay:continuity="NOT_RUN_COMMANDLET"
    elif not healthy:continuity="NOT_VERIFIED_AUDIT_FAILED"
    elif not gate:continuity="NOT_VERIFIED_POLICY_VIOLATION"
    elif passed:continuity="PASS_SCOPED_AFTER_OBSERVED_TRANSITION"
    elif not loss:continuity="NO_OBSERVED_FOCUS_TRANSITION"
    else:continuity="OBSERVED_TRANSITION_CONTINUITY_NOT_VERIFIED"
    visible=[r for r in z.get("owned_events",[]) if r.get("event")=="visible_top_level" and r.get("count",0)>1]
    return {"policy":mode,"audit_healthy":healthy,"policy_compliant":gate if healthy else None,"audit_gate_passed":gate,
        "fault":z.get("fault"),"policy_violation":z.get("policy_violation"),
        "exposure":"OBSERVED" if type(n) is int and n>0 else "NONE_OBSERVED" if healthy and n==0 else "UNKNOWN",
        "event_counts":counts,"observation_count":n,"dropped_observations":z.get("dropped_observations"),
        "repeated_visible_spans":[{"pid":r["pid"],"hwnd":r["hwnd"],"samples":r["count"],
            "observed_span_s":(r["last_ns"]-r["first_ns"])/1e9} for r in visible],
        "continuity":continuity,"continuity_case_ids":passed if gate else [],
        "failure_with_observations":result.get("status")=="FAIL" and type(n) is int and n>0,
        "cleanup_ok":result.get("owned_remaining")==[] and result.get("cleanup_errors")==[],
        "limits":"Passive sampled observations, not proof of invisibility, continuous focus, dialog classification or causal attribution. No user HWND/title captured."}
