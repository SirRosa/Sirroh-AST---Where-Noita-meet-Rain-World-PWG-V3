from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-I-MP1714-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-I';out=","+'-I1-PASSAGE-J';out=")
# If the ordinary rightward movement has already reached the safe
# interval, send no more input; wait for fresh actual stationary state.
# Do not confuse a residual small velocity with an out-of-bounds pose.
rep("""    if a['grounded'] and abs(a['vel']['x'])<1 and a['pos']['z']<-450 and 90<=a['pos']['x']<=400:
     return dict(outcome='clear-of-landing-corridor',trace=trace,last=a)
    assert a['pos']['x']<90,'lower clearance overshot safe chamber interval'""","""    if 90<=a['pos']['x']<=400 and a['pos']['z']<-450:
     # All key holds are already released in the prior iteration's
     # finally. No new key, reverse motion, or transform while settling.
     b=at_rest(q)
     nativeIds['local_root'](b,bindings,'client')
     assert b['grounded'] and abs(b['vel']['x'])<1 and b['pos']['z']<-450 and 90<=b['pos']['x']<=400,'settled outside safe chamber interval'
     return dict(outcome='clear-of-landing-corridor',trace=trace,last=b)
    assert a['pos']['x']<90,'lower clearance outside safe chamber interval'""")
# Reuse H's actual proven host entry rather than introducing an
# unnecessary second change in input. Slab witness remains corrected.
rep("      if allow_drop and (b['pos']['z']<80 or (not b['grounded'] and b['vel']['z']<-80 and b['pos']['x']>=-35)):return dict(outcome='descending',trace=trace,last=b)","      if allow_drop and b['pos']['z']<80:return dict(outcome='descending',trace=trace,last=b)")
out=O/'I1-passage-J-MP1714-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1J prepared',hashlib.sha256(out.read_bytes()).hexdigest())