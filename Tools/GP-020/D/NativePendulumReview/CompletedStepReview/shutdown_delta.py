"""One exact proposed Tester-only change after R04's Python finalization crash.

Pure byte transform. No UE import, execution, write, process, GC, shutdown
replacement, or admission. Source and candidate hashes were independently
computed on the exact retained R04 script. Tester must create a NEW copy
only in a separately reviewed changed-risk request, never modify R04.
"""
import ast
import hashlib

BASE_SHA256 = "5144a9e67c6eb831d2f8b857fa9fd0f373f6b0c365159b06cd7ea0cfc1277011"
BASE_BYTES = 15819
CANDIDATE_SHA256 = "a84b13852997c20994331e88aeb053faa250b1d3414513a7ec426713b7f36d1c"
CANDIDATE_BYTES = 16245
BEFORE = b"    state['clock_result']=trial.result();state['completed']=status=='PASS_SCOPED';write();finish()"
AFTER = b"""    state['clock_result']=trial.result();state['completed']=status=='PASS_SCOPED';write()
    if MODE=='early_abort' and status=='PASS_SCOPED':
     # Terminal native receipt is already archived. Release only known Python
     # globals/closures before requesting PIE teardown; no forced collection.
     trial=None;owned=None
     state['python_ref_release']={'trial_global_cleared':trial is None,'owned_global_cleared':owned is None,'terminal_receipt_archived':True,'before_pie_end_request':True}
     write()
    finish()"""

def _replace_once(raw):
    if type(raw) is not bytes or raw.count(BEFORE) != 1 or AFTER in raw:
        raise ValueError("exact unique terminal anchor required")
    changed = raw.replace(BEFORE, AFTER, 1)
    if changed.replace(AFTER, BEFORE, 1) != raw:
        raise ValueError("unexpected delta")
    return changed

def prepare(raw):
    """Return candidate bytes only. No side effects or test authorization."""
    if type(raw) is not bytes or len(raw) != BASE_BYTES or hashlib.sha256(raw).hexdigest() != BASE_SHA256:
        raise ValueError("not exact retained R04 reflected batch")
    changed = _replace_once(raw)
    if len(changed) != CANDIDATE_BYTES or hashlib.sha256(changed).hexdigest() != CANDIDATE_SHA256:
        raise ValueError("candidate mismatch")
    ast.parse(changed.decode("utf-8"), filename="clock_batch_m0a_refrelease_candidate.py")
    return changed
