"""Produce a NEW isolated harness copy from the independently hashed B043 input.
Tester owns wrapper re-pinning, guards, runtime and independent review.
Never use the old run paths or overwrite archived inputs.
"""
from pathlib import Path
import ast,hashlib,sys
PIN="bf981cdf81568c5466d24fccd8d191704bd6369cf0b581d9ac5ad39427f7f936"
START="    # These are genuine native tx1 viewport images."
END="\nguard();protected();require(w.shared_digest(DLL)==a.dll_sha"
REPLACEMENT='''    # CP109: H01 initial gate above is admission only, not a repeated test.
    # Skip already observed H02 capture and old blind H03 actions.
    from h03_route import run_route
    run_route(h=h,c=c,pidH=pidH,pidC=pidC,hc=hc,cc=cc,ep=ep,OUT=OUT,
              guard=guard,state=state,full=full,ng_clock=ng_clock,
              native_log=native_log,post=post,record=record)
    # Ordinary end-of-run cleanup, not intentional client-only H04.
    # Preserve real exit/denial logs; H04 remains a separate failed case.
    close(h)
    close(c)
    record("H03_OWNED_CLOSE",True,scope="normal cleanup only; no H04 acceptance")

'''
def transform(s):
    if s.count(START)!=1 or s.count(END)!=1:raise ValueError("exact B043 anchors missing")
    i,j=s.index(START),s.index(END)
    if i>=j or s.count('    client=act(c,pidC,cc,"client")')!=1:raise ValueError("unexpected B043 block")
    out=s[:i]+REPLACEMENT+s[j:]
    ast.parse(out);return out
def main():
    src,dst=map(Path,sys.argv[1:3])
    raw=src.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=PIN:raise SystemExit("B043 archive pin mismatch")
    if dst.exists() or src.resolve()==dst.resolve():raise SystemExit("new copy required")
    s=raw.decode("utf-8").replace("\r\n","\n")
    output=transform(s).encode("utf-8")
    dst.write_bytes(output)
    print("CP109 new harness sha256="+hashlib.sha256(output).hexdigest())
    print("Tester must repin all archived run paths/args and copy h03_route.py beside new harness before preflight.")
if __name__=="__main__":main()
