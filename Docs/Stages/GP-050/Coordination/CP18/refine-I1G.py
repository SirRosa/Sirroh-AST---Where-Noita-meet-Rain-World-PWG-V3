from pathlib import Path
import hashlib
O=Path(__file__).parent;p=O/'I1-passage-G-prepared-128.py';s=p.read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
# Lower chamber is flat through x<160. Longer coarse pulses are valid
# there too, but never when crossing the aperture at the upper slab.
rep("   coarse=(not allow_drop and abs(err)>25 and not verdict.get('first_mutation'))","   coarse=(not allow_drop and abs(err)>25 and (not verdict.get('first_mutation') or (a['grounded'] and a['pos']['z']<-450 and -60<a['pos']['x']<150)))")
rep("  trace=[];deadline=time.monotonic()+(100 if not allow_drop else 45)","  trace=[];deadline=time.monotonic()+(100 if not allow_drop else 65)")
rep("verdict['ap_lower_clear']=move_to(c,105,15)","verdict['ap_lower_clear']=move_to(c,105,10,max_pulses=90)")
rep(" assert verdict['ap_lower_clear']['last']['pos']['z']<-250",""" lower=at_rest(c)
 assert lower['pos']['z']<-450 and 95<=lower['pos']['x']<=115
 assert abs(lower['pos']['x']+19)>90
 verdict['lowerReady']=lower""")
rep("verdict['host_enter']=move_to(h,-19,7,allow_drop=True)","verdict['host_enter']=move_to(h,-19,7,max_pulses=90,allow_drop=True)")
rep(" def descent(q,which,seconds=12):"," def descent(q,which,seconds=12,cancel=None):")
rep("   while time.monotonic()<end:\n    aa=sample(h)","   while time.monotonic()<end and not (cancel and cancel.is_set()):\n    aa=sample(h)")
rep(" records={};errors={}"," records={};errors={};cancel=threading.Event()")
rep("  try:records[which]=descent(q,which,270 if which=='client' else 12)","  try:records[which]=descent(q,which,270 if which=='client' else 100,cancel)")
rep(" finally:obs.join(timeout=15)\n assert not obs.is_alive(),'client descent observer deadline exceeded; inspect retained trace'",""" finally:
  obs.join(timeout=15)
  if obs.is_alive():cancel.set();obs.join(timeout=3)
 assert not obs.is_alive(),'client descent observer deadline exceeded; inspect retained trace'""")
rep(" obs=threading.Thread(target=observe,args=(h,'host'))"," cancel.clear()\n obs=threading.Thread(target=observe,args=(h,'host'),daemon=True)")
rep(" finally:obs.join(timeout=15)\n assert not obs.is_alive(),'host descent observer deadline exceeded; inspect retained trace'",""" finally:
  obs.join(timeout=15)
  if obs.is_alive():cancel.set();obs.join(timeout=3)
 assert not obs.is_alive(),'host descent observer deadline exceeded; inspect retained trace'""")
# Actual bridge can repeat world frames; only distinct physical frame samples
# count for crossing evidence; preserve observed duplicates for diagnosis.
rep("  return dict(cross=cross,authorityCross=authCross,landing={'local':lastSample,'authority':authority[-1]},localSamples=len(local),authoritySamples=len(authority),traceSHA256=sha(dest))","""  return dict(cross=cross,authorityCross=authCross,landing={'local':lastSample,'authority':authority[-1]},localSamples=len(local),authoritySamples=len(authority),distinctLocalFrames=len({v['sequence'] for v in local}),distinctAuthorityFrames=len({v['root']['mover_last_tick_frame'] for v in authority}),traceSHA256=sha(dest))""")
compile(s,str(p),'exec');p.write_text(s,encoding='utf-8')
print('I1G refined',hashlib.sha256(p.read_bytes()).hexdigest())