"""Incremental read-only observations for the ordinary MP course runner.
No launch, input, process control, authority or save access. Final receipts
still use the original complete native logs. Only complete live log lines
advance phase/readiness and result markers.
"""
import collections,os,re
from pathlib import Path
BAD=("Fatal error:","Ensure condition failed:","GP050_STEP_AUTO_RESULT complete=0",
     "GP050_STEP_COURSE_NATIVE_WRITER_DENIED","GP020C_ACTIVATION_REFUSED",
     "J1_DENY","GP020D32_DENY","GP020_DENY","J3H_NP_SERIALIZE_REFUSED")
PHASE=re.compile(r"GP050_STEP_AUTO_PHASE phase=(\d+)")
MARKERS={
    "initialized":"D2_INITIALIZED enabled=0",
    "interactive":"GP050_STEP_AUTO_PHASE phase=2",
    "routes":"GP050_STEP_AUTO_RESULT complete=1 phase=10",
    "mutation_only":"GP050_STEP_MUTATION_ONLY_READY",
    "mutation":"GP050_STEP_MP_MUTATION_RESULT complete=1 tx=2",
}
def need(ok,msg):
    if not ok:raise RuntimeError(msg)
class Monitor:
    def __init__(self,path):
        self.path=Path(path);self.offset=0;self.identity=None
        self.anchor=b"";self.tail=b"";self.phase=None
        self.bad=collections.deque(maxlen=3)
        self.seen={k:False for k in MARKERS}
    def observe(self,raw):
        # Skip decoding ordinary log lines. The ASCII marker prefilter cannot
        # omit a valid marker or fault from a UTF-8 native log.
        relevant=any(s.encode("ascii") in raw for s in (*BAD,*MARKERS.values(),"GP050_STEP_AUTO_PHASE phase="))
        if not relevant:return
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            for key,marker in MARKERS.items():
                if marker in line:self.seen[key]=True
            for m in PHASE.finditer(line):self.phase=m[1]
            if any(s in line for s in BAD):self.bad.append(line)
    def poll(self):
        try:f=self.path.open("rb")
        except FileNotFoundError:
            need(self.identity is None,"native MP log disappeared")
            return self
        with f:
            st=os.fstat(f.fileno());key=(st.st_dev,st.st_ino)
            if self.identity is None:self.identity=key
            need(self.identity==key and st.st_size>=self.offset,"native MP log replaced/truncated")
            if self.anchor:
                f.seek(self.offset-len(self.anchor))
                need(f.read(len(self.anchor))==self.anchor,"native MP log tail rewritten")
            f.seek(self.offset);remaining=st.st_size-self.offset
            while remaining:
                raw=f.read(min(remaining,256*1024))
                need(bool(raw),"native MP log shortened during read")
                remaining-=len(raw);self.offset+=len(raw);self.anchor=(self.anchor+raw)[-128:]
                buf=self.tail+raw;end=buf.rfind(b"\n")+1
                self.tail=buf[end:]
                need(len(self.tail)<=2*1024*1024,"unbounded incomplete native MP line")
                if end:self.observe(buf[:end])
        return self
