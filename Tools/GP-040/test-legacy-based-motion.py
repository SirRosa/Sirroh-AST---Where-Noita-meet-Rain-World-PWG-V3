import importlib.util
import math
import tempfile
from pathlib import Path
p=Path(__file__).parent
spec=importlib.util.spec_from_file_location('legacy',p/'analyze-legacy-based-motion.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
assert m.fields('sample=1 pawn=X=1 Y=2 Z=3 base=A')['pawn']=='X=1 Y=2 Z=3'
assert m.vector('X=1.5 Y=-2e-2 Z=+3')==(1.5,-.02,3.)
assert m.vector('X=NaN Y=0 Z=0') is None
q=(0,0,math.sqrt(.5),math.sqrt(.5))
assert m.length(m.sub(m.rotate(q,(10,0,0)),(0,10,0)))<1.e-9
assert m.same_angle(q,tuple(-v for v in q))<1.e-5
assert m.rotate((0,0,0,0),(1,0,0)) is None
def sample(n,pose,local,basepos,rotation,*,base='Platform.Mesh',pawn='Pawn1',captured=True,currentpos=None,rigid=True,intent='X=0 Y=0 Z=0',point='X=0 Y=0 Z=0',com='X=0 Y=0 Z=0',lin='X=0 Y=0 Z=0',omega='X=0 Y=0 Z=0'):
 a=f'GP040_LEGACY_SAMPLE sample={n} frame={n*6} wall={n/10} map=/Game/Test pawn_class=PawnClass pawn_id={pawn} possessed=1 begun=1 native_owned=0 native_installed=0 doing=0 mode=Walking sync=1 pawn={pose} sync_pos={pose} base={base} base_owner_class=BaseClass base_bone=None base_local={local} base_transform_valid=1 base_pos={currentpos or basepos} base_rot={rotation}'
 if not captured:return a+'\n'
 b=f'GP040_LEGACY_BASE_FRAME sample={n} pawn_id={pawn} captured_pos={basepos} captured_rot={rotation} intent={intent} local_vel=X=0 Y=0 Z=0 current_valid=1 current_root={pose} rigid_valid={int(rigid)} com={com} bone_linear={lin} bone_omega={omega} bone_point_velocity={point}'
 return a+'\n'+b+'\n'
v0='X=0 Y=0 Z=0';q0=v0+' W=1';q1='X=0 Y=0 Z=0.707106781 W=0.707106781'
s1=sample(1,'X=10 Y=0 Z=0','X=10 Y=0 Z=0',v0,q0)
s2=sample(2,'X=100 Y=10 Z=0','X=10 Y=0 Z=0','X=100 Y=0 Z=0',q1,currentpos='X=103 Y=0 Z=0',lin='X=3 Y=4 Z=0',omega='X=0 Y=0 Z=2',com='X=100 Y=0 Z=0',point='X=-17 Y=4 Z=0')
s3=sample(3,'X=100 Y=12 Z=0','X=12 Y=0 Z=0','X=100 Y=0 Z=0',q1,intent='X=1 Y=0 Z=0')
with tempfile.TemporaryDirectory() as temp:
 log=Path(temp)/'UE.log'
 def run(s):log.write_text(s);return m.reduce_log(log)
 a=run(s1+s2+s3);r=a['records']
 assert a['based_intervals']==2 and a['moving_base_intervals']==1
 assert r[1]['captured_reconstruction_error_cm']<1.e-6
 assert abs(r[1]['captured_current_root_difference_cm']-3)<1.e-6
 assert r[1]['rigid_point_velocity_error_cm_s']==0.
 assert r[1]['interval']['relative_motion_cm']<1.e-6 and r[1]['interval']['relative_without_intent']
 assert abs(r[1]['interval']['base_rotation_deg']-90)<1.e-6
 assert abs(r[2]['interval']['relative_motion_cm']-2)<1.e-6
 assert not r[2]['interval']['relative_without_intent']
 assert r[2]['interval']['closure_error_cm']<1.e-6
 assert run(s1+s2.replace('pawn_id=Pawn1','pawn_id=Pawn2'))['based_intervals']==0
 assert run(s1+s2.replace('base=Platform.Mesh','base=Other.Mesh'))['based_intervals']==0
 assert run(s1+s3)['based_intervals']==0
 assert run(s1+s2+s2)['based_intervals']==0
 assert run(s1.splitlines()[0]+'\n'+s2)['based_intervals']==0
 assert run(s1+s2.replace(q1,'X=0 Y=0 Z=0 W=0'))['captured_samples']==1
 assert run(s1+s2.replace('native_owned=0','native_owned=1'))['records'][1]['native_owned']=='1'
 assert run(s1+s1)['possessed_samples']==0
 detach=sample(3,'X=100 Y=10 Z=0','X=100 Y=10 Z=0',v0,q0,base='none',captured=False)
 attach=sample(4,'X=100 Y=10 Z=0','X=10 Y=0 Z=0','X=100 Y=0 Z=0',q1)
 a=run(s1+s2+detach+attach+'GP040_LEGACY_WITNESS_LIMIT sample=2400 frame=1000\n')
 assert a['based_intervals']==1
 assert [t['kind'] for t in a['observed_base_transitions']]==['detach','attach']
 assert len(a['witness_limit_markers'])==1 and a['samples']==4
 assert run(s1+s2.replace('pawn_id=Pawn1','pawn_id=Pawn2'))['observed_base_transitions']==[]
 assert run(s1+s2.replace('pawn_id=Pawn1 captured_pos','pawn_id=Other captured_pos'))['captured_samples']==1
 assert run(s1.splitlines()[0]+'\n')['observation']=='insufficient_captured_samples'
 input1='GP040_LEGACY_INPUT sample=1 sim_frame=11 sim_ms=100 resim=0 type=1 move=X=0 Y=0 Z=0 jump=0 jump_edge=0\n'
 input2=input1.replace('sample=1','sample=2').replace('sim_frame=11','sim_frame=12')
 event='GP040_LEGACY_BPC_EVENT event=1 frame=12 pawn_id=Pawn1 intent=0 owned=0\n'
 a=run(s1+input1+s2+input2+event)
 assert a['records'][1]['interval']['cached_neutral_endpoints'] and len(a['explicit_bpc_events'])==1
 assert a['records'][0]['cached_input']['sim_frame']=='11'
 assert not run(s1+input1+s2)['records'][1]['interval']['cached_neutral_endpoints']
 assert not run(s1+input1+s2+input2.replace('jump=0','jump=1'))['records'][1]['interval']['cached_neutral_endpoints']
 assert run(s1+input1+s2+input2+input2)['records'][1]['cached_input'] is None
 candidates='GP040_LEGACY_CANDIDATE pawn_id=Pawn1 actor=PlacedActor component=PlacedActor.Mesh begun=1 pos=X=10 Y=20 Z=30\nGP040_LEGACY_CANDIDATES pawn_id=Pawn1 actors=1 colliding_primitives=1 capped=0\n'
 a=run(s1+candidates)
 assert len(a['candidate_components'])==1 and a['candidate_counts'][0]['actors']=='1'
 assert a['based_intervals']==0 and a['moving_base_intervals']==0 and a['samples']==1
print('LEGACY_BASE_MOTION_REDUCER_CONTRACT PASS')