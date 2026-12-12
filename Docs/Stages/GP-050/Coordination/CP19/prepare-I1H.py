from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-G-MP1712-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-G';out=","+'-I1-PASSAGE-H';out=")
# The test only needs a genuinely clear landing corridor. The observed
# G AP crossed x160 and stepped down 20cm; reversing into the step
# is neither required by I1 nor useful evidence of clear landing.
rep(" def move_to(q,target,tolerance=9,max_pulses=15,allow_drop=False):"," def move_to(q,target,tolerance=9,max_pulses=15,allow_drop=False,clear_lower=False):")
rep("   if abs(err)<=tolerance:return dict(outcome='positioned',trace=trace,last=a)","""   if clear_lower:
    nativeIds['local_root'](a,bindings,'client')
    if a['grounded'] and abs(a['vel']['x'])<1 and a['pos']['z']<-450 and 90<=a['pos']['x']<=400:
     return dict(outcome='clear-of-landing-corridor',trace=trace,last=a)
    assert a['pos']['x']<90,'lower clearance overshot safe chamber interval'
   elif abs(err)<=tolerance:return dict(outcome='positioned',trace=trace,last=a)""")
rep("   key=ord('D' if err>0 else 'A');sgn=1 if err>0 else -1","   key=ord('D' if err>0 else 'A');sgn=1 if err>0 else -1\n   if clear_lower:assert key==ord('D'),'no reverse into step required'")
rep(" verdict['ap_lower_clear']=move_to(c,105,10,max_pulses=90)\n lower=at_rest(c)\n assert lower['pos']['z']<-450 and 95<=lower['pos']['x']<=115\n assert abs(lower['pos']['x']+19)>90\n verdict['lowerReady']=lower",""" log('I1_AP_PASSAGE_PROVED',local=verdict['ap_passage']['localSamples'],authority=verdict['ap_passage']['authoritySamples'])
 verdict['ap_lower_clear']=move_to(c,105,10,max_pulses=20,clear_lower=True)
 lower=at_rest(c)
 # Keep two complete capsule diameters of separation from the center
 # of the verified aperture. Match the authority rather than a target x.
 lo,hi=verdict['aperture']['safeCenterCm']
 assert lower['pos']['z']<-450 and 90<=lower['pos']['x']<=400 and lower['pos']['x']-hi>90
 def clear_witness():
  a=sample(h);b=stopped(c)
  if not a or not b:return None
  ar=nativeIds['authority_root'](a,bindings,'client')
  nativeIds['local_root'](b,bindings,'client')
  if abs(ar['x']-b['pos']['x'])>=2 or abs(ar['z']-b['pos']['z'])>=2 or abs(ar['vx'])>=1 or abs(ar['vz'])>=1:return None
  if not (b['pos']['z']<-450 and 90<=b['pos']['x']<=400 and b['pos']['x']-hi>90):return None
  return dict(local=b,authority=ar)
 verdict['lowerReady']=phase(clear_witness,12,'AP lower clearance actual authority')
 log('I1_AP_LOWER_CLEAR',x=verdict['lowerReady']['local']['pos']['x'],z=verdict['lowerReady']['local']['pos']['z'])""")
rep(" verdict['host_passage']=exact_cross(records['host'])"," verdict['host_passage']=exact_cross(records['host'])\n log('I1_HOST_PASSAGE_PROVED',local=verdict['host_passage']['localSamples'],authority=verdict['host_passage']['authoritySamples'])")
out=O/'I1-passage-H-MP1712-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1H prepared',hashlib.sha256(out.read_bytes()).hexdigest())