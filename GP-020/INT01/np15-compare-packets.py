from pathlib import Path
import json,collections
p=Path('D:/PWGT/INT01')
def classify(v):
 names={int(k):x.rstrip('\0') for k,x in v['names'].items()}
 objects={int(k):x for k,x in v['objects'].items()}
 def parse(hexstr):
  b=bytes.fromhex(hexstr);i=0;events=[]
  def var():
   nonlocal i
   n=0;k=0
   while True:
    x=b[i];i+=1;n|=(x&127)<<k;k+=7
    if not x&128:return n
  while i<len(b):
   ty=b[i];i+=1
   if ty in (0,1):
    level=b[i];i+=1;ident=var();start=var();size=var()
    name=names.get(ident if ty==1 else objects.get(ident,{}).get('NameId'),'?')
    events.append((name,level,size,ident if ty==0 else None))
   elif ty==2:
    var();var()
   elif ty==3:
    var();bits=var()
    if bits:var()
   else:raise ValueError((ty,i,len(b),hexstr))
  return events
 for x in v['packets']:
  x['events']=[y for a in x['payload'] for y in parse(a)]
 return v
def analyze(run,scope=5):
 h,c=[classify(json.loads((p/(run+'-'+role+'-net.json')).read_text())) for role in ('host','client')]
 cp=[x for x in c['packets'] if x['header']['PacketType']==1 and x['recv']]
 gaps=[]
 last=None
 for x in cp:
  for t,f in x['recv']:
   if t!=scope:continue
   if last:gaps.append((f-last[0],last[1],x,last[0],f))
   last=(f,x)
 gap,a,b,f0,f1=max(gaps,key=lambda x:x[0])
 seq0,seq1=[x['header']['SequenceNumber'] for x in (a,b)]
 # Connection matches both endpoint streams by direction and sequence;
 # no global clock offset assumptions.
 ho=[x for x in h['packets'] if x['header']['PacketType']==0 and seq0<=x['header']['SequenceNumber']<=seq1]
 ci=[x for x in c['packets'] if x['header']['PacketType']==1 and seq0<=x['header']['SequenceNumber']<=seq1]
 def matching(xs,n):return [x['header']['SequenceNumber'] for x in xs if any(y[0]==n for y in x['events'])]
 sim=matching(ho,'ReplicationProxy_Simulated')
 rpc=matching(ho,'ClientJ3Part')
 matched=set(x['header']['SequenceNumber'] for x in ho)&set(x['header']['SequenceNumber'] for x in ci)
 simid=next(x[5]['SimulationID'] for x in c['np'] if x[4]=='SimulationCreated' and x[5]['TraceID']==scope)
 hostscope=next(x[5]['TraceID'] for x in h['np'] if x[4]=='SimulationCreated' and x[5]['SimulationID']==simid)
 ticks=[x[2] for x in h['np'] if x[4]=='SimTick' and x[5]['TraceID']==hostscope and x[2] is not None and f0<=x[2]<=f1]
 out={'run':run,'simulationId':simid,'clientTraceId':scope,'hostTraceId':hostscope,'clientFrames':[f0,f1],'gap':gap,'clientEngineFrames':[a['engineFrame'],b['engineFrame']],'packetBounds':[seq0,seq1],'hostPacketCount':len(ho),'clientPacketCount':len(ci),'matchedPackets':len(matched),'missingAtClient':len(ho)-len(matched),'hostSimulatedPropertyPackets':sim,'hostClientJ3PartPackets':rpc,'hostPacketBits':sum(x['header']['PacketBits'] for x in ho),'hostNativeTickCountInGap':len(set(ticks)),'hostNativeTickRange':[min(ticks),max(ticks)] if ticks else [],'traceHashes':{'host':h['hash'],'client':c['hash']},'caveat':'Named packet properties may be shared by objects; same NP SimulationID is independently mapped across host/client. PacketContent scopes/seq are actual trace events; no claim exact wire debt without queue instrumentation.'}
 print(json.dumps({**out,'hostSimulatedPropertyPackets':len(sim),'hostClientJ3PartPackets':len(rpc)}))
 print('boundary host',[(x['header']['SequenceNumber'],x['engineFrame'],x['tick'],[y for y in x['events'] if 'ReplicationProxy' in y[0] or 'ClientJ3Part' in y[0]]) for x in ho if x['header']['SequenceNumber'] in (seq0,seq1)])
 return out
o=[analyze(run) for run in ('20261205-INT14-TERRAIN-e3b2b0d1','20261205-INT11-RESET-30e27f59')]
(p/'INT15-np131-baseline-comparison.json').write_text(json.dumps(o,indent=2))
