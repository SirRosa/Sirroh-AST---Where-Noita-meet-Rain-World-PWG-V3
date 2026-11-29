"""Read-only Windows share-delete bridge audit; no input, no readiness approval."""
import argparse, ctypes as C, ctypes.wintypes as W, os, msvcrt, json, time, collections, statistics
from pathlib import Path
ap=argparse.ArgumentParser()
ap.add_argument("--bridge",type=Path,required=True)
ap.add_argument("--pid",type=int,required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--build",required=True)
ap.add_argument("--seconds",type=float,default=20)
ap.add_argument("--out",type=Path,required=True)
a=ap.parse_args()
assert 1<=a.seconds<=60 and a.pid>0 and a.bridge.name=="bridge"
assert a.bridge.parent.parent.name in ("standalone","host","client")
assert not a.out.exists()
args=json.loads((a.bridge.parent/"launch.json").read_text())
nonce=next(s.split("=",1)[1] for s in args if s.startswith("-PWGv3Nonce="))
run=next(s.split("=",1)[1] for s in args if s.startswith("-PWGv3Run="))
role=a.bridge.parent.parent.name
k=C.WinDLL("kernel32",use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def read_shared(path):
    h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
    if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),"CreateFileW")
    try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(h);raise
    with os.fdopen(fd,"rb") as f:return json.loads(f.read())
start=time.monotonic();last=-1;seq=[];times=[];errs=collections.Counter();failed=0;bad=0;attempts=0;retry_success=0
with a.out.open("x",encoding="utf-8",buffering=1) as f:
    while time.monotonic()-start<a.seconds:
        s=None;had_error=False
        for i in range(3):
            attempts+=1
            try:s=read_shared(a.bridge/"state.json");break
            except OSError as e:errs[str(e.errno)]+=1;had_error=True
            except ValueError:bad+=1;had_error=True
            time.sleep(.005)
        if s is None:failed+=1
        else:
            if had_error:retry_success+=1
            assert all(s.get(key)==val for key,val in dict(pid=a.pid,nonce=nonce,role=role,run_id=run,commit=a.commit,build_id=a.build).items()),"identity mismatch"
            n=s["seq"]
            assert n>=last,"sequence regression"
            if n>last:
                last=n;seq.append(n);times.append(time.monotonic())
                f.write(json.dumps({"t":times[-1],"seq":n,"phase":s["phase"],"state_publish_failures":s["state_publish_failures"]})+"\n")
        time.sleep(.025)
span=times[-1]-times[0] if len(times)>1 else 0
result={"pid":a.pid,"role":role,"unique":len(seq),"span_s":span,"observed_hz":(len(seq)-1)/span if span else None,
        "raw_os_errors":dict(errs),"parse_errors":bad,"failed_poll":failed,"retry_success":retry_success,"read_attempts":attempts,
        "seq_gaps":sum(max(0,b-a-1) for a,b in zip(seq,seq[1:]))}
print(json.dumps(result),flush=True)
a.out.with_suffix(".summary.json").write_text(json.dumps(result,indent=2))
