from pathlib import Path
import ast,copy,datetime,hashlib,json,re,subprocess,tempfile,shutil,types,math
r=Path(r'D:\PWGT\RIG-SP-WRITER-11')
prev=Path(r'D:\PWGT\RIG-SP-READY-10')
src=(r/'transaction-rig.py').read_text(encoding='utf-8')
tree=ast.parse(src)
names={'parse_utc','writer_line','writer_binding','process_snapshot','classify_processes','await_joint','ident','paths','ready','full','writer_poll'}
defs={n.name:n for n in ast.walk(tree) if isinstance(n,ast.FunctionDef) and n.name in names}
assert set(defs)==names
ns=dict(datetime=datetime,re=re,json=json,math=math,pathlib=__import__('pathlib'),subprocess=subprocess)
exec(compile(ast.Module(body=list(defs.values()),type_ignores=[]),'<offline extracted actual runner functions>','exec'),ns)
cases=[]
def check(name,fn):
 try:fn();cases.append({'name':name,'pass':True})
 except Exception as e:cases.append({'name':name,'pass':False,'error':str(e)});raise
def eq(a,b):assert a==b,(a,b)
def raises(code,fn):
 try:fn()
 except RuntimeError as e:assert str(e).startswith(code),str(e)
 else:raise AssertionError('missing refusal '+code)
def apply_reverse():
 git=shutil.which('git');assert git
 old=(prev/'transaction-rig.py').read_bytes()
 patch=r/'CP23-writer-joint.patch'
 with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
  f=Path(td)/'CP23-runtime-only.py';f.write_bytes(old)
  for args in (['--check'],[],['--reverse','--check']):
   subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(patch)],cwd=td,check=True,timeout=15)
  eq(f.read_bytes(),(r/'transaction-rig.py').read_bytes())
  subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(patch)],cwd=td,check=True,timeout=15)
  eq(f.read_bytes(),old)
check('real_git_apply_reverse_exact_bytes',apply_reverse)
observed=json.loads((prev/'writer-evidence.json').read_text(encoding='utf-8'))
report=observed['report'];before=observed['state']['utc']
last=json.loads((prev/'last-state.json').read_text(encoding='utf-8'))
raw=(prev/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_text(encoding='utf-8-sig',errors='replace')
hit=ns['writer_line'](raw,report,before)
assert hit and 'accepted=1 legacy_active=0 paths=1 pawn_epoch=2 ready_epoch=0' in hit[0]
line=hit[0]+'\n'
check('actual_CP23_native_log_parses',lambda:eq(ns['writer_line'](raw,report,before)[0],hit[0]))
check('partial_log_waits',lambda:eq(ns['writer_line'](line[:-1],report,before),None))
check('no_log_waits',lambda:eq(ns['writer_line']('',report,before),None))
check('native_denial',lambda:raises('WRITER_DENIED_NATIVE',lambda:ns['writer_line'](line.replace('accepted=1','accepted=0'),report,before)))
check('legacy_active_denial',lambda:raises('WRITER_DENIED_NATIVE',lambda:ns['writer_line'](line.replace('legacy_active=0','legacy_active=1'),report,before)))
check('wrong_epoch',lambda:raises('WRITER_LOG_EPOCH_MISMATCH',lambda:ns['writer_line'](line.replace('pawn_epoch=2','pawn_epoch=1'),report,before)))
check('wrong_path_count',lambda:raises('WRITER_LOG_PATH_COUNT_MISMATCH',lambda:ns['writer_line'](line.replace('paths=1','paths=2'),report,before)))
check('stale_log',lambda:raises('WRITER_LOG_STALE',lambda:ns['writer_line'](line,report,'2026-12-04T07:14:44.000Z')))
check('duplicate_log',lambda:raises('WRITER_LOG_DUPLICATE',lambda:ns['writer_line'](line+line,report,before)))
# Actual state + synthetic receipt (original was removed normally). Do not
# misrepresent this fixture as a retained native input-ready receipt.
state=copy.deepcopy(last);state['utc']='2026-12-04T07:14:43.500Z'
save=Path(report['writer_paths'][0]);root=save.parent.parent
receipt=copy.deepcopy(state)
receipt.update(utc='2026-12-04T07:14:43.204Z',kind='input_ready',legacy_writers_active=False,actual_user_dir=str(root),actual_saved_dir=str(root/'Saved'),actual_log=str(root/'UE.log'),writer_paths=[str(save)])
check('same_binding',lambda:eq(ns['writer_binding'](state,receipt,report,before),True))
check('receipt_ahead_of_current_state_waits',lambda:eq(ns['writer_binding'](state,dict(receipt,utc='2026-12-04T07:14:43.800Z'),report,before),False))
check('stale_receipt_refused',lambda:raises('WRITER_RECEIPT_STALE',lambda:ns['writer_binding'](state,dict(receipt,utc='2026-12-04T07:14:42.000Z'),report,before)))
check('wrong_nonce_refused',lambda:raises('WRITER_RECEIPT_IDENTITY_OR_EPOCH_MISMATCH',lambda:ns['writer_binding'](state,dict(receipt,nonce='wrong'),report,before)))
check('changed_pawn_refused',lambda:raises('WRITER_STATE_IDENTITY_OR_EPOCH_CHANGED',lambda:ns['writer_binding'](dict(state,pawn_epoch=3),None,report,before)))
def joint_tests():
 with tempfile.TemporaryDirectory(prefix='joint-test-',dir=r) as td:
  ev={};clock=[0.0];sequence=[('',receipt), (line[:-1],receipt),(line,receipt)]
  cur=[0]
  def native():return sequence[min(cur[0],len(sequence)-1)][0]
  def readjson(_):return sequence[min(cur[0],len(sequence)-1)][1]
  def event(kind,**data):ev.setdefault(kind,data)
  def miss(reason):ns['last_gap']=reason;return False
  def sleep(t):clock[0]+=t;cur[0]+=1
  ns.update(ue=types.SimpleNamespace(pid=report['pid'],poll=lambda:None),run=report['run_id'],nonce=report['nonce'],commit=report['commit'],dllhash=report['build_id'],manifest={'identity':{'map':state['map'],'pawnClass':state['state']['pawn_class'],'gameInstance':state['state']['game_instance']}},root=root,save=save,log=root/'UE.log',r=Path(td),bridge=root/'bridge',events=ev,event=event,miss=miss,report=report,writer_not_before=before,native=native,readjson=readjson,getstate=lambda:state,scan_related=lambda:None)
  # This is the actual full and ready predicate, not a bypass.
  assert ns['ready'](state) and ns['full'](state,receipt)
  value=ns['await_joint'](ns['writer_poll'],1.0,lambda:clock[0],sleep)
  eq(value[1],receipt);eq(value[2],hit[0]);eq(cur[0],2);assert 'writer_receipt_observed' in ev and 'writer_log_observed' in ev
  saved=json.loads((Path(td)/'writer-receipt-observed.json').read_text());eq(saved['receipt'],receipt)
  # Receipt alone cannot release F9.
  cur[0]=0;clock[0]=0;sequence[:]=[('',receipt)]
  raises('WRITER_JOINT_TIMEOUT',lambda:ns['await_joint'](ns['writer_poll'],.5,lambda:clock[0],sleep))
  # Native denial terminates even before current state or receipt exists.
  sequence[:]=[(line.replace('accepted=1','accepted=0'),None)];ns['getstate']=lambda:None
  raises('WRITER_DENIED_NATIVE',ns['writer_poll'])
  # Log alone cannot release; no receipt.
  ns['getstate']=lambda:state
  def no_receipt(_):raise FileNotFoundError()
  ns['readjson']=no_receipt;sequence[:]=[(line,None)];clock[0]=0;cur[0]=0
  raises('WRITER_JOINT_TIMEOUT',lambda:ns['await_joint'](ns['writer_poll'],.5,lambda:clock[0],sleep))
check('actual_joint_predicate_receipt_then_partial_then_log_and_timeout_denial',joint_tests)
def row(pid,parent,born,name='UnrealEditor.exe',rel=True):return dict(pid=pid,parent=parent,born=str(born),name=name,relevant=rel)
def ownership():
 classify=ns['classify_processes']
 rootrow=row(100,50,1000);child=row(101,100,1001,'ShaderCompileWorker.exe');middle=row(102,100,1002,'helper.exe',False);grand=row(103,102,1003,'dotnet.exe')
 known,own,foreign=classify([rootrow,child,middle,grand],100,50,True,set())
 eq({q['pid'] for q in own},{100,101,103});eq(foreign,[])
 # UE gone; observed descendants drain; unrelated new process is not owned.
 known,own,foreign=classify([child,middle,grand,row(104,20,1004,'UnrealEditor.exe')],100,50,False,known)
 eq({q['pid'] for q in own},{101,103});eq([q['pid'] for q in foreign],[104])
 # Same PID with different birth cannot be mistaken for old child.
 known,own,foreign=classify([row(101,20,2000,'ShaderCompileWorker.exe'),row(105,100,1005,'ShaderCompileWorker.exe')],100,50,False,known)
 eq(own,[]);eq({q['pid'] for q in foreign},{101,105})
 known,own,foreign=classify([],100,50,False,known);eq(own,[]);eq(foreign,[])
 raises('PROCESS_ROOT_IDENTITY_MISMATCH',lambda:classify([row(100,99,1000)],100,50,True,set()))
 raises('PROCESS_ROOT_PID_REUSED',lambda:classify([row(100,50,3000)],100,50,True,known))
check('ownership_related_foreign_orphan_pid_reuse',ownership)
# Verify a real read-only CIM query, but retain no current process identities.
def census_schema():
 rows=ns['process_snapshot'](5)
 assert rows and all(set(q)=={'pid','parent','born','name','relevant'} and isinstance(q['relevant'],bool) and int(q['born'])>0 for q in rows)
check('actual_readonly_cim_schema',census_schema)
def static_scope():
 assert src.count('ue=subprocess.Popen(args,cwd=str(p)')==1
 assert src.count('u.PostMessageW(hwnd,0x100,0x78')==1
 assert src.count('s=wait(c_ready,150)')==1 and src.count('global_deadline=started+220')==1
 assert "sys.argv[1:]==['--authorized-once']" in src
 assert 'Build.bat' not in src and "runtime_once(newsha)" in src
 # Compare exact non-writer readiness and stage/rollback verification functions.
 old=ast.parse((prev/'transaction-rig.py').read_text(encoding='utf-8'))
 a={n.name:ast.dump(n,include_attributes=False) for n in ast.walk(old) if isinstance(n,ast.FunctionDef)}
 b={n.name:ast.dump(n,include_attributes=False) for n in ast.walk(tree) if isinstance(n,ast.FunctionDef)}
 for name in ('ready','ident','paths','fresh','c_ready','guard','inventory','census','safe','saves'):eq(a[name],b[name])
check('one_popen_one_F9_150_220_no_build_unchanged_gates',static_scope)
result={'status':'OFFLINE_PASS','nativeRuntime':'NOT_RUN','tests':cases,'count':len(cases),'actualLogSHA256':hashlib.sha256((prev/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes()).hexdigest(),'receiptFixture':'synthetic from retained CP23 actual state; no original receipt retained'}
(r/'offline-proof.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps(result),flush=True)
