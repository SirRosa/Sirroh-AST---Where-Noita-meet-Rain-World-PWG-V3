from pathlib import Path
import hashlib
O=Path(__file__).parent;p=O/'I1-passage-gated-128.py';s=p.read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("""  press(q,vk)
  p=phase(lambda:next((l for l in rows(h,'GP050_D4_PREPARED ')""","""  begin=time.monotonic()
  press(q,vk)
  p=phase(lambda:next((l for l in rows(h,'GP050_D4_PREPARED ')""")
rep("  a=phase(lambda:aligned(tx),240,'bilateral Tx'+str(tx))","""  preparedSeconds=time.monotonic()-begin
  a=phase(lambda:aligned(tx),240,'bilateral Tx'+str(tx))
  alignedSeconds=time.monotonic()-begin""")
rep("  return dict(prepare=p,alignment=a,success=ack,published=pub,ownerOutcome=response,walSHA=sha(wal/(str(tx)+'.record')))","""  transfers=[fields(l) for l in rows(h,'J3_SERVER_TRANSFER ') if fields(l).get('tx')==str(tx)]
  assert transfers and all(int(t['bytes'])>0 and int(t['parts'])>0 for t in transfers),'actual transfer telemetry missing'
  return dict(prepare=p,alignment=a,success=ack,published=pub,ownerOutcome=response,walSHA=sha(wal/(str(tx)+'.record')),
      elapsedWallSeconds=dict(prepared=preparedSeconds,aligned=alignedSeconds,receipt=time.monotonic()-begin),
      transfers=[{k:int(t[k]) for k in ('serial','parts','bytes','snapshot')} for t in transfers])""")
# Do not mix bridge stale receipts with actual physical state:
rep("  local=[v for v in evidence['cross'] if lo<=v['local']['pos']['x']<=hi]","  local=[v for v in evidence['cross'] if lo<=v['local']['pos']['x']<=hi and v['local']['active']]")
compile(s,str(p),'exec');p.write_text(s,encoding='utf-8')
print('I1 metrics',hashlib.sha256(p.read_bytes()).hexdigest())
