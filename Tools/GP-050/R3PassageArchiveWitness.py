"""Read-only final archive witness for R3 passage-only captures.
F5Journal.h::ExclusiveWriter intentionally retains an empty lock file;
do not delete it, take the lock, modify ACLs, or infer a graceful exit.
"""
from pathlib import Path
import R3Capture as C
import StepCourseManual as SP

def witness(directory,prefix):
    directory=Path(directory)
    SP.safe(directory)
    actual={};lock=None;unexpected=[]
    for p in directory.iterdir():
        SP.safe(p)
        if not p.is_file():
            unexpected.append(p.name);continue
        if p.name==".writer.lock":
            # Native writer uses _SH_DENYRW. A successful shared read after
            # owned process exit is evidence no deny-read handle remains
            # at this instant; it is NOT evidence of graceful shutdown.
            try:
                raw=C.shared_bytes(p)
                lock=dict(present=True,readable=True,bytes=len(raw))
            except OSError:
                lock=dict(present=True,readable=False,bytes=None)
            if not lock["readable"] or lock["bytes"]!=0:unexpected.append(p.name)
        else:
            actual[p.name]=SP.sha(p)
    if lock is None:lock=dict(present=False,readable=None,bytes=None)
    return dict(prefixUnchanged=actual==prefix and not unexpected,
                missing=sorted(set(prefix)-set(actual)),
                extra=sorted(set(actual)-set(prefix)|set(unexpected)),
                changed=sorted(n for n in set(prefix)&set(actual) if prefix[n]!=actual[n]),
                writerLock=lock)
