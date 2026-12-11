from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-B-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-B';out=","+'-I1-PASSAGE-C';out=")
rep("'mp1708-release-gate.py'","'mp99-release-gate.py'")
rep("'MP-1708-release.json'","'MP-99-release.json'")
# No repeated controlled fault after already accepted 128/10 recovery.
rep("'-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot','-PWGv3GP050FaultPartial'","'-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot'")
a=s.index(" verdict['drop']=phase(");b=s.index(" # A passage is not inferred",a)
s=s[:a]+" # Already proved resubscription 128/10 in I1A/B; focus on the new movement path.\n"+s[b:]
a=s.index(" def pulse(q,key,duration):");b=s.index(" def descent(",a)
s=s[:a]+''' def at_rest(q):
  return phase(lambda:stopped(q),8,'stationary '+q['role'])
 def move_to(q,target,tolerance=9,max_pulses=15,allow_drop=False):
  # Sustained ordinary input, with bounded closed-loop release and fresh
  # actual root feedback. Never change transforms or movement state.
  trace=[];deadline=time.monotonic()+45
  for i in range(max_pulses):
   a=phase(lambda:sample(q),3,'actual pose')
   if allow_drop and a['pos']['z']<80:return dict(outcome='descending',trace=trace,last=a)
   if abs(a['vel']['x'])>2 and not allow_drop:a=at_rest(q)
   err=target-a['pos']['x']
   trace.append(dict(x=a['pos']['x'],z=a['pos']['z'],vx=a['vel']['x'],grounded=a['grounded']))
   if abs(err)<=tolerance:return dict(outcome='positioned',trace=trace,last=a)
   if time.monotonic()>=deadline:break
   key=ord('D' if err>0 else 'A');sgn=1 if err>0 else -1
   hwnd=window(q);owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner));assert owner.value==q['proc'].pid
   scan=u.MapVirtualKeyW(key,0)
   assert u.PostMessageW(hwnd,0x100,key,1|(scan<<16))
   end=time.monotonic()+min(2.5,max(.65,abs(err)/130.))
   try:
    while time.monotonic()<end:
     b=sample(q)
     if b and b['seq']>a['seq']:
      if allow_drop and b['pos']['z']<80:return dict(outcome='descending',trace=trace,last=b)
      # Release ahead of target to leave a braking margin. Use only
      # measured velocity, not a fictional constant motor speed.
      left=(target-b['pos']['x'])*sgn
      brake=min(15,max(2,abs(b['vel']['x'])*.055))
      if left<=max(tolerance*.5,brake):break
     time.sleep(.025)
   finally:assert u.PostMessageW(hwnd,0x101,key,1|(scan<<16)|(1<<30)|(1<<31))
   until=time.monotonic()+2
   while time.monotonic()<until:
    b=sample(q)
    if b and b['seq']>a['seq']:
     if allow_drop and b['pos']['z']<80:return dict(outcome='descending',trace=trace,last=b)
     if abs(b['vel']['x'])<1 and (b['grounded'] or allow_drop):break
    time.sleep(.05)
   faults()
  raise RuntimeError('bounded sustained movement failed '+q['role']+' '+str(target)+' '+str(trace))
'''+s[b:]
# Host already remains safely on intact floor at -85 after adjacent F6;
# remove unnecessary short movement before AP aim.
rep(" verdict['host_clear']=move_to(h,-105,8)\n assert verdict['host_clear']['last']['pos']['z']>90"," verdict['host_clear']=dict(outcome='already-on-intact-support',last=ha)\n assert ha['grounded'] and ha['pos']['x']<-80")
# Actual observer must only use real active local and authoritative roots.
out=O/'I1-passage-C-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1C',hashlib.sha256(out.read_bytes()).hexdigest())
