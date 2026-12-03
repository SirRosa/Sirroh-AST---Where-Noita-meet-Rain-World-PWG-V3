"""Draft-only no-Start shutdown control for GP-025 technical review.

Pure transform and evidence classifier; never imports Unreal, runs a
script, launches a process, writes a file or authorizes a test. Keep R04
unchanged. One new control uses the same positive binding and original
shutdown while deliberately NOT invoking the native observation.
"""
import ast
import hashlib
import math

BASE_SHA256 = "5144a9e67c6eb831d2f8b857fa9fd0f373f6b0c365159b06cd7ea0cfc1277011"
BASE_BYTES = 15819
CANDIDATE_SHA256 = "2da960155af172ffe9e818536914ad2415901ecab1cd9e62aa0293c2db4c882a"
CANDIDATE_BYTES = 16376
BEFORE = b"""  if state['phase']=='clock':
   elapsed=time.monotonic()-started
   status=trial.exhausted_cleanup_budget() if elapsed>=80 else trial.advance(deadline=elapsed>=65)
   state['clock_status']=status
   if status in ('PASS_SCOPED','FAIL_CLOSED','FAIL_UNRESOLVED'):
    state['clock_result']=trial.result();state['completed']=status=='PASS_SCOPED';write();finish()
   else:write()
   return True"""
AFTER = b"""  if state['phase']=='clock':
   req(MODE=='positive','control requires retained positive binding')
   req(time.monotonic()-started<65,'control exposure deadline')
   req(trial is not None and owned is not None and trial.state=='READY' and trial.calls==0 and not trial.receipts and not trial.abort_sent,'control native call prohibited')
   control=state.setdefault('shutdown_control',{'schema':'GP020.ClockNoStartControl.v1','ticker_deltas_s':[]})
   req(len(control['ticker_deltas_s'])<6,'control callback overflow')
   control['ticker_deltas_s'].append(float(dt))
   control['trial_calls']=trial.calls
   control['trial_state']=trial.state
   control['trial_receipt_count']=len(trial.receipts)
   control['abort_sent']=trial.abort_sent
   control['references_retained']=trial is not None and owned is not None
   control['exposure_complete']=len(control['ticker_deltas_s'])==6
   write()
   if control['exposure_complete']:finish()
   return True"""

def _replace_once(raw):
    if type(raw) is not bytes or raw.count(BEFORE) != 1 or AFTER in raw:
        raise ValueError("exact unique control anchor required")
    changed = raw.replace(BEFORE, AFTER, 1)
    if changed.replace(AFTER, BEFORE, 1) != raw:
        raise ValueError("unexpected delta")
    return changed

def prepare(raw):
    """Return exact new candidate bytes; no file changes or admission."""
    if type(raw) is not bytes or len(raw) != BASE_BYTES or hashlib.sha256(raw).hexdigest() != BASE_SHA256:
        raise ValueError("not exact retained R04 reflected batch")
    changed = _replace_once(raw)
    if len(changed) != CANDIDATE_BYTES or hashlib.sha256(changed).hexdigest() != CANDIDATE_SHA256:
        raise ValueError("candidate mismatch")
    tree = ast.parse(changed.decode("utf-8"), filename="clock_batch_no_start_control.py")
    # Keep the original constructor's deferred Start lambda and reflected
    # Poll/Abort references, but verify there is no Trial invocation in tick.
    ticks = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "tick"]
    if len(ticks) != 1:
        raise ValueError("expected exact ticker function")
    if any(isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute)
           and isinstance(n.func.value, ast.Name) and n.func.value.id == "trial"
           for n in ast.walk(ticks[0])):
        raise ValueError("Trial invocation in control tick")
    return changed

# Match a normalized signature, not absolute ASLR addresses or an arbitrary
# Python exception. These exact RVAs and module identities are from R04 CP08.
R04_SIGNATURE = {
    "exception_code": "c0000005", "operation": "read",
    "python_pdb_guid": "0a53b3b3-c6f6-4f54-b771-ad15efda80d8", "python_pdb_age": 1,
    "plugin_pdb_guid": "340aa667-febf-462f-82f8-7f0c7a29a033", "plugin_pdb_age": 1,
    "python_rvas": [0xd8b06, 0xcb2a, 0xc795, 0xcb452, 0xcb211],
    "plugin_rvas": [0xf11e4, 0xc0a4e],
}
REQUIRED_EXTERNAL = ("exact_candidate_and_predecessor_verified", "module_and_fixture_verified",
                     "zero_native_calls_verified", "ordinary_quit_verified",
                     "actual_process_terminal_verified", "restore_verified")

def classify(state, *, clock_artifacts, external, exit_code, timeout, crash_evidence, signature=None):
    """Conservative labels from independently reviewed actual evidence.

    external booleans must be supplied by an independent Tester review,
    never copied from self-reported state. No causal attribution, M0A
    admission, or M0P re-acceptance is produced by this classifier.
    """
    def result(label, *, valid=False, same=False):
        return {"status":label,"validControl":valid,"matchingSignature":same,
                "activationNotNecessaryForReproducedSignature":same,
                "rootCauseProven":False,"m0aAdmitted":False,
                "m0pMeasurementsChanged":False,"calibrationAdmitted":False}
    if type(external) is not dict or any(external.get(k) is not True for k in REQUIRED_EXTERNAL):
        return result("CONTROL_INVALID_EXTERNAL_EVIDENCE_OR_RESTORE")
    if timeout is not False or type(exit_code) is not int or type(crash_evidence) is not bool:
        return result("CONTROL_INVALID_PROCESS_TERMINAL")
    if type(clock_artifacts) is not list or clock_artifacts:
        return result("CONTROL_INVALID_NATIVE_ARTIFACTS")
    if (type(state) is not dict or state.get("phase") != "ended" or state.get("mode") != "positive"
            or "error" in state or "clock_result" in state or "clock_status" in state or "completed" in state):
        return result("CONTROL_INVALID_HARNESS_OR_EXPOSURE")
    c = state.get("shutdown_control")
    if type(c) is not dict or c.get("schema") != "GP020.ClockNoStartControl.v1":
        return result("CONTROL_INVALID_HARNESS_OR_EXPOSURE")
    ds = c.get("ticker_deltas_s")
    if (type(ds) is not list or len(ds) != 6
            or any(type(v) not in (int,float) or not math.isfinite(v) or v < 0 for v in ds)
            or type(c.get("trial_calls")) is not int or c["trial_calls"] != 0
            or type(c.get("trial_receipt_count")) is not int or c["trial_receipt_count"] != 0
            or c.get("trial_state") != "READY" or c.get("abort_sent") is not False
            or c.get("references_retained") is not True or c.get("exposure_complete") is not True):
        return result("CONTROL_INVALID_HARNESS_OR_EXPOSURE")
    if exit_code == 0 and not crash_evidence and signature is None:
        return result("CONTROL_CLEAN_INCONCLUSIVE",valid=True)
    if exit_code == 3 and crash_evidence and signature == R04_SIGNATURE:
        return result("MATCHING_CRASH_WITHOUT_ACTIVATION",valid=True,same=True)
    # Any other failure, missing crash identity or contradictory exit
    # stays separate. Never call it a matched crash or a clean shutdown.
    return result("CONTROL_OTHER_OR_UNRESOLVED_SHUTDOWN_FAILURE",valid=True)
