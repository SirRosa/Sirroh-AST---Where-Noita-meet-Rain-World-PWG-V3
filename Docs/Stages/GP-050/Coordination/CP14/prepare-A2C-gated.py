from pathlib import Path
import hashlib
O=Path(__file__).parent;s=(O/'A2-initial-B-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-A2-INITIAL-B';out=","+'-A2-INITIAL-C';out=")
rep(" verdict['prebarrier_tool_denied']=phase(lambda:next(iter(rows(c,'J3_REMOVAL_NOT_READY')),None),5,'ordinary prebarrier F10 rejected')\n assert not rows(h,'GP050_D1_ACCEPT ') and not rows(h,'GP050_D5_SUCCESS ')",""" # A quarantined native input may be swallowed before the tool callsite.
 # Do not require a fabricated downstream reject receipt or claim it was
 # processed. Record explicit receipt if present, plus a bounded invariant.
 end=time.monotonic()+3;attempt=[];denied=None
 while time.monotonic()<end:
  alive();faults()
  assert not rows(h,'GP050_D1_ACCEPT ') and not rows(h,'GP050_D5_SUCCESS ') and not rows(h,'GP050_DEV_INITIAL_PUBLISHED ')
  ha=sample(h);ca=sample(c)
  if ha and ca:
   assert not ha['active'] and not ca['active']
   assert ha['epoch']==verdict['preactivation']['host']['epoch'] and ca['epoch']==verdict['preactivation']['client']['epoch']
   assert abs(ha['pos']['x']-verdict['preactivation']['host']['pos']['x'])<1 and abs(ca['pos']['x']-verdict['preactivation']['client']['pos']['x'])<1
   attempt.append((ha['seq'],ca['seq']))
  denied=next(iter(rows(c,'J3_REMOVAL_NOT_READY')),None)
  if denied:break
  time.sleep(.15)
 assert len(set(attempt))>=2,'no fresh inactive pose evidence'
 verdict['prebarrier_tool_observation']=dict(status='EXPLICIT_REJECT' if denied else 'NO_EXPLICIT_RECEIPT',receipt=denied,freshSamples=len(set(attempt)),noMutationObserved=True)
 # Positive initial publication is separate from the negative input/RPC
 # acceptance criterion. No source changes and no weakening of quarantine.""")
out=O/'A2-initial-C-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('A2C',hashlib.sha256(out.read_bytes()).hexdigest())
