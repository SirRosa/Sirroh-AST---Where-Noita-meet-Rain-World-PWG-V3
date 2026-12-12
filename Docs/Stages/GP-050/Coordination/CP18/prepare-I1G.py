from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-F-MP102-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-F';out=","+'-I1-PASSAGE-G';out=")
rep(" log('BILATERAL_WRITER_AND_POSSESSION',**verdict['possession'])",""" nativeIds=runpy.run_path(str(P(__file__).parent/'I1-native-identity.py'))
 bindings=nativeIds['bind'](verdict['possession'],hs,cs)
 verdict['nativeBindings']=bindings
 log('I1_NATIVE_BINDINGS',**bindings)
 log('BILATERAL_WRITER_AND_POSSESSION',**verdict['possession'])""")
rep("  player=(hs if q is h else cs)['player_id'];epoch=(hs if q is h else cs)['pawn_epoch']","  player=bindings[which]['native'];epoch=bindings[which]['epoch']")
rep("     root=next((x for x in aa['roots'] if x['player_id']==player and x['role']==3),None)","     root=nativeIds['authority_root'](aa,bindings,which)")
rep("     assert a['epoch']==epoch and a['ready']==(hs if q is h else cs)['ready_epoch'],'pawn changed during passage'","     nativeIds['local_root'](a,bindings,which)")
rep("  log('I1_EXACT_APERTURE',**verdict['aperture'])","""  assert verdict['aperture']['first']['principal']==bindings['host']['native']
  assert verdict['aperture']['second']['principal']==bindings['client']['native']
  assert verdict['aperture']['first']['pawnGeneration']==bindings['host']['epoch']
  assert verdict['aperture']['second']['pawnGeneration']==bindings['client']['epoch']
  log('I1_EXACT_APERTURE',**verdict['aperture'])""")
# Distinguish an exhausted observer join from a missing physical witness.
rep(" assert not obs.is_alive() and 'client' in records,errors"," assert not obs.is_alive(),'client descent observer deadline exceeded; inspect retained trace'\n assert 'client' in records,errors")
rep(" assert not obs.is_alive() and 'host' in records,errors"," assert not obs.is_alive(),'host descent observer deadline exceeded; inspect retained trace'\n assert 'host' in records,errors")
# Revalidate the identity of the third owner via the exact sealed WAL.
rep(" assert len(rows(h,'GP050_D5_SUCCESS '))==3",""" v=verdict['third_mutation']
 receipt=fields(v['ownerOutcome'])
 actual=aperture['target_from_record'](wal/'4.record',4,v['walSHA'],receipt['root'])
 assert actual['principal']==bindings['client']['native'] and actual['pawnGeneration']==bindings['client']['epoch'] and actual['sequence']==2
 verdict['thirdOwner']=actual
 assert len(rows(h,'GP050_D5_SUCCESS '))==3""")
out=O/'I1-passage-G-prepared-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1G prepared NOT_RUN',hashlib.sha256(out.read_bytes()).hexdigest())