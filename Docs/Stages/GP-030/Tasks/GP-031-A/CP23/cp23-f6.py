from pathlib import Path
import json,sys,subprocess as S,hashlib,statistics,math,re
root=Path(__file__).parent;r=Path('D:/PWGT/A17R01')
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
summary={}
for side in (128,256):
 p=r/f'F5MP{side}';a=json.loads((p/'runtime-result.json').read_text())
 assert a['status']=='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED' and a['build']['dllSHA256']=='d4a23ac651e3eb16c26adfac6bc46f8fa17bbf29a73cd423cc8ad5b63d144bf4'
 for role in ('host','client'):assert sha(p/f'{role}-UE.log')==a['roles'][role]['logSHA256']
 f=root/f'CP23-V{side}-F6.json'
 if not f.exists():q=S.run([sys.executable,str(root/'f6-summary.py'),'--host',str(p/'host-UE.log'),'--client',str(p/'client-UE.log'),'--profile',f'scaled{side}','--candidate',a['commit'],'--out',str(f)],check=True)
 x=json.loads(f.read_text());row={'scope':f'F5_V{side}','source':a['commit'],'dll':a['build']['dllSHA256'],'f6_sha':sha(f),'roles':{}}
 for role in ('host','client'):
  m=x[role];assert not m['missing_metrics']
  t=m['accounting_by_tx'];assert set(t)=={'1','2'}
  z=t['2']['last'];h=t['2']['high_water']
  assert z['owners']==4 and z['resident']==16 and z['raw_cells']==16*side*side*2 and z['raw_channels']==8*side*side and z['bgra_batch']==16*side*side
  assert z['pending']==0 and z['tracked_contents']==1
  assert m['alignment'] if role=='client' else True
  support=m['support'];assert support
  row['roles'][role]={'sampled_step_ms':m['sampled_timing_ms'].get('step_commit_0'),'commit_ms':m['sampled_timing_ms'].get('step_commit_1'),'sampled_pump_ms':m['sampled_timing_ms'].get('pump_commit_0'),'TX2_last':z,'TX2_high_water':h,'worker_us_by_job':t['2']['worker_us_by_job'],'upload_ready':m['upload_ready'],'support':support,'wire_buffers':m['wire_buffers'],'alignment':m['alignment'],'viewports_accepted':sum(v.get('result')==1 for v in m['viewports'])}
 row['f5_io']={str(i):a['verdict']['f5TX'+str(i)]['io'] for i in (1,2)}
 row['common_frames']=a['verdict']['f5Common']['count'];summary[side]=row
print(json.dumps(summary,indent=2),flush=True)
(root/'CP23-F6-Compare.json').write_text(json.dumps(summary,indent=2))
