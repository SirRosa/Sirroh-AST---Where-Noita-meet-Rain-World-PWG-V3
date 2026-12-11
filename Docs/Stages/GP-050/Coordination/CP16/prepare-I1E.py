from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-D-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-D';out=","+'-I1-PASSAGE-E';out=")
rep("'mp99-release-gate.py'","'mp101-release-gate.py'")
rep("'MP-99-release.json'","'MP-101-release.json'")
# Use observed C long key response only on the intact surface. D short
# pulses yielded 50cm / 30; retain short near-target corrections but
# remove the 30-pulse cap. Do not reuse long pulses over the aperture.
rep("  trace=[];deadline=time.monotonic()+55","  trace=[];deadline=time.monotonic()+(100 if not allow_drop else 45)")
rep("   end=time.monotonic()+min(.32,max(.085,abs(err)/650.))","""   coarse=(not allow_drop and abs(err)>25 and not verdict.get('first_mutation'))
   duration=(min(.75,max(.45,abs(err)/180.)) if coarse else min(.35,max(.12,abs(err)/400.)))
   end=time.monotonic()+duration""")
rep("verdict['ap_aim']=move_to(c,3,5,max_pulses=30)","verdict['ap_aim']=move_to(c,3,5,max_pulses=90)")
rep("verdict['host_reposition']=move_to(h,-85,1,max_pulses=30)","verdict['host_reposition']=move_to(h,-85,1,max_pulses=90)")
# Use physics observation rather than fixed nominal landing, preserving
# exact aperture proof. No source changes and no change of acceptance.
out=O/'I1-passage-E-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1E prepared',hashlib.sha256(out.read_bytes()).hexdigest())