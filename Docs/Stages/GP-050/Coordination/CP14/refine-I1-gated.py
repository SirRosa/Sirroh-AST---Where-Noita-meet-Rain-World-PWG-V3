from pathlib import Path
import hashlib
O=Path(__file__).parent;p=O/'I1-passage-gated-128.py';s=p.read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("verdict['ap_aim']=move_to(c,5,2)","verdict['ap_aim']=move_to(c,3,5)")
# Preserve ordinary gameplay on exact owner; a new record from the real
# mutation supplies actual canonical tool target, not a harness aim.
rep("  verdict['second_mutation']=commit_one(c,2,3)","""  verdict['second_mutation']=commit_one(c,2,3)
  aperture=runpy.run_path(str(P(__file__).parent/'I1-aperture-proof.py'))
  wal=P('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal'
  verdict['aperture']=aperture['verify_actual'](wal,verdict['first_mutation'],verdict['second_mutation'],fields)
  log('I1_EXACT_APERTURE',**verdict['aperture'])""")
# Exact player IDs/epochs pinned in actual C-ready/writer evidence.
rep("  player=next(x['player_id'] for x in verdict['possession'][q['role']]['roots'] if x['role']==(3 if q is h else 2) and (q is c or abs(x['x']+42)<2))","  player=(hs if q is h else cs)['player_id'];epoch=(hs if q is h else cs)['pawn_epoch']")
rep("    seen.add(a['seq'])\n    root=next((x for x in auth['roots'] if x['player_id']==player),None)","""    assert a['epoch']==epoch and a['ready']==(hs if q is h else cs)['ready_epoch'],'pawn changed during passage'
    seen.add(a['seq'])
    root=next((x for x in auth['roots'] if x['player_id']==player),None)""")
# Need actual aperture before judging observer; collect conservative
# crossing candidates during asynchronous commit, then verify exact width.
rep("  return dict(cross=cross,authorityCross=authCross,landing=samples[-1],samples=samples)","""  return dict(cross=cross,authorityCross=authCross,landing=samples[-1],samples=samples)
 def exact_cross(evidence):
  lo,hi=verdict['aperture']['safeCenterCm']
  local=[v for v in evidence['cross'] if lo<=v['local']['pos']['x']<=hi]
  auth=[v for v in evidence['authorityCross'] if lo<=v['authority']['x']<=hi and -260<v['authority']['z']<10 and v['authority']['vz']<0]
  assert local and auth,'actual downward crossing not in exact WAL aperture'
  evidence['exactLocalCross']=local;evidence['exactAuthorityCross']=auth
  return evidence""")
rep("verdict['ap_passage']=records['client']","verdict['ap_passage']=exact_cross(records['client'])")
rep("verdict['host_passage']=records['host']","verdict['host_passage']=exact_cross(records['host'])")
compile(s,str(p),'exec');p.write_text(s,encoding='utf-8')
print('I1 gate + aperture',hashlib.sha256(p.read_bytes()).hexdigest())
