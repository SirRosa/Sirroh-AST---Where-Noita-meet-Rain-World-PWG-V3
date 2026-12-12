from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-E-MP102-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-E';out=","+'-I1-PASSAGE-F';out=")
a=s.index(" def descent(q,which,seconds=12):");b=s.index(" # Both roles are physically",a)
s=s[:a]+''' def descent(q,which,seconds=12):
  # Independently sample both bridge streams, do not condition the
  # authority stream on an AP sample sequence. Preserve every fresh
  # compact observation even on failure; no synthesized crossing.
  local=[];authority=[];seenLocal=set();seenAuth=set()
  end=time.monotonic()+seconds;lastFault=0.;lastSample=None
  player=(hs if q is h else cs)['player_id'];epoch=(hs if q is h else cs)['pawn_epoch']
  dest=out/(which+'-actual-descent.jsonl')
  with dest.open('x',encoding='utf-8') as stream:
   while time.monotonic()<end:
    aa=sample(h)
    if aa and aa['seq'] not in seenAuth:
     seenAuth.add(aa['seq'])
     root=next((x for x in aa['roots'] if x['player_id']==player and x['role']==3),None)
     if root:
      v=dict(seq=aa['seq'],epoch=aa['epoch'],ready=aa['ready'],active=aa['active'],t=time.monotonic(),root={k:root[k] for k in ('player_id','role','x','z','vx','vz','observed_rep_sequence','mover_last_tick_frame')})
      authority.append(v);stream.write(json.dumps({'authority':v})+'\\n');stream.flush()
    a=sample(q)
    if a and a['seq'] not in seenLocal:
     assert a['epoch']==epoch and a['ready']==(hs if q is h else cs)['ready_epoch'],'pawn changed during passage'
     seenLocal.add(a['seq'])
     v={k:a[k] for k in ('seq','epoch','ready','active','grounded','pos','vel','half','sequence')}
     local.append(v);lastSample=a;stream.write(json.dumps({'local':v})+'\\n');stream.flush()
    # Do not stop just because the AP reaches its floor; wait for
    # a real authoritative landing of the same native player.
    if lastSample and lastSample['grounded'] and lastSample['pos']['z']<-250 and authority:
     r=authority[-1]['root']
     if r['z']<-250 and abs(r['vz'])<1 and abs(r['z']-lastSample['pos']['z'])<2 and abs(r['x']-lastSample['pos']['x'])<2:break
    if time.monotonic()-lastFault>1:
     faults();lastFault=time.monotonic()
    time.sleep(.012)
  assert lastSample and lastSample['grounded'] and lastSample['pos']['z']<-250,which+' did not land below original strip'
  cross=[v for v in local if v['active'] and -85<v['pos']['x']<45 and -260<v['pos']['z']<10 and v['vel']['z']<0]
  authCross=[v for v in authority if v['active'] and -85<v['root']['x']<45 and -260<v['root']['z']<10 and v['root']['vz']<0]
  assert cross,which+' lacks observed physical downward crossing'
  assert authCross,which+' lacks independent authoritative crossing; samples retained'
  assert authority and abs(authority[-1]['root']['z']-lastSample['pos']['z'])<2 and abs(authority[-1]['root']['x']-lastSample['pos']['x'])<2,'authoritative landing mismatch'
  return dict(cross=cross,authorityCross=authCross,landing={'local':lastSample,'authority':authority[-1]},localSamples=len(local),authoritySamples=len(authority),traceSHA256=sha(dest))
 def exact_cross(evidence):
  lo,hi=verdict['aperture']['safeCenterCm']
  local=[v for v in evidence['cross'] if lo<=v['pos']['x']<=hi and v['active']]
  auth=[v for v in evidence['authorityCross'] if lo<=v['root']['x']<=hi and v['active']]
  assert local and auth,'actual downward crossing not in exact WAL aperture'
  evidence['exactLocalCross']=local;evidence['exactAuthorityCross']=auth
  return evidence
'''+s[b:]
out=O/'I1-passage-F-MP102-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1F',hashlib.sha256(out.read_bytes()).hexdigest())