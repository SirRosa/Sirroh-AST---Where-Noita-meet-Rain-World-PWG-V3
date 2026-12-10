from pathlib import Path
import hashlib,json,shutil
root=Path("D:/0 Sirro/Reports/GP-040-A");p=Path("D:/PWG");report=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
pins=json.loads((root/"CP745/build-pins.json").read_text())
assert pins["source"]=="8d377a06bb7adb4b40dc4e383081fcdec209981c"
data=(root/"CP717/ManualBody4Mutation.py").read_text(encoding="utf-8-sig")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub("from C13Witness import active_grip,visual,post_cutover",'''from C13Witness import active_grip,visual,post_cutover
sys.path.insert(0,"D:/PWG/Tools/ManualTrial")
from trial_panel import StopMenu,atomic,durable_bytes,split_log''')
sub("CP716/build-pins.json","CP745/build-pins.json")
data=data.replace("203b188fbfac4b6df5f7cf96f18449f4b5a48f6c",pins["source"]).replace("CP716/build-r1.log","CP744/build-r1.log").replace("CP717-NP10-MANUAL-BODY4-","CP746-NP10-MANUAL-BODY4-")
sub(" assert sha(a).lower()==row['sha256'].lower()", " expected=pins['beamAssets'].get(a.relative_to(p).as_posix(),row['sha256']).lower()\n assert sha(a).lower()==expected")
sub("assert sha(DLL).lower()==pins['dllSHA256']",'''for rel,expected in {**pins['beamAssets'],**pins['panelInputs']}.items():
 assert sha(p/rel)==expected,rel
 currentPins[rel]=expected
for rel in ('Tools/GP-040/analyze-ik-contact.py','Tools/ManualTrial/c13.example.json'):
 currentPins[rel]=sha(p/rel)
assert sha(DLL).lower()==pins['dllSHA256']''')
sub("def alive():\n guard()",'''class OperatorStopped(Exception):pass
def check_operator():
 if menu:
  menu.pump()
  if menu.stop:raise OperatorStopped('human requested controlled finish')
def alive():
 check_operator()
 guard()''')
sub("status='NOT_RUN';reason=None;verdict={}","status='NOT_RUN';reason=None;verdict={};menu=None")
sub("try:\n h=launch('host');","try:\n menu=StopMenu(out,run,readjson(p/'Tools/ManualTrial/c13.example.json'))\n h=launch('host');")
sub(" log('MANUAL_READY',host_pid=h['proc'].pid,client_pid=c['proc'].pid,",''' assert time.monotonic()<startup_deadline,'500s startup limit'
 menu.set_stage('CLIENT','Prawe okno: D do ok. x540, puść D. Następnie SPACE i D do Body4 (160 kg). Po chwycie puść klawisze. Mutacja automatyczna.')
 log('MANUAL_READY',host_pid=h['proc'].pid,client_pid=c['proc'].pid,player=client_id,pawnEpoch=client_epoch,''')
sub(" while time.monotonic()<deadline:\n  for q in roles:", " while time.monotonic()<deadline:\n  check_operator()\n  for q in roles:")
sub(" verdict['held']=held;log('MANUAL_HELD',**held)",''' verdict['held']=held;verdict['identity']=dict(player=client_id,pawnEpoch=client_epoch,sequence=held['sequence'],body=4,hostPawn=held['host']['pawn'],clientPawn=held['client']['pawn'],observedUTC=utc().isoformat())
 log('MANUAL_HELD',**held)
 menu.set_stage('MUTATION','Chwyt wykryty. Puść klawisze. Obserwator zmienia teren i zbiera dowody.')
 check_operator()''')
sub(" cmd(h,'gp040_np10_remove')"," cmd(h,'gp040_np10_remove')")
# Preserve partial evidence if the authority-only attempt expires or AP cutover is late.
sub(" status='MANUAL_C13_ACTIVE_AP_PASS_SCOPED' if verdict['alignedBeforeExpiry'] and verdict['activeAPAfterInstall'] else 'MANUAL_C13_AUTHORITY_ONLY_PASS_SCOPED'"," status='MANUAL_C13_ACTIVE_AP_PASS_SCOPED' if verdict['alignedBeforeExpiry'] and verdict['activeAPAfterInstall'] else 'MANUAL_C13_INCOMPLETE_AUTHORITY_ONLY'")
start=data.index("\nexcept Exception as e:\n reason=str(e);status=")
data=data[:start]+'''
except OperatorStopped as e:
 reason=str(e);status='STOP_OPERATOR';log('OPERATOR_STOP',reason=reason)
except Exception as e:
 reason=str(e);status='NOT_RUN_MANUAL' if reason.startswith('MANUAL_NOT_RUN') else 'FAIL_RUNTIME' if roles else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 def fault_lines(raw):
  return [l for l in raw.decode('utf-8-sig',errors='replace').splitlines() if any(t in l for t in ('Ensure condition failed:','GP020D32_DENY ','GP020D32_RESOLVE_DENY ','GP020_DENY ','GP020C_ACTIVATION_REFUSED','J1_DENY ','GP031_SHOWCASE_PRESENTATION_FAILED','GP031_SHOWCASE_ASSET_MISSING')) and 'Command Line:' not in l]
 pre={};raw_before={};snapshot_error=None
 try:
  for q in roles:
   role=q['role'];raw=shared(q['log']) if q['log'].exists() else b''
   raw_before[role]=raw
   pre[role]=dict(pid=q['proc'].pid,bytes=len(raw),sha256=durable_bytes(out/(role+'-before-close.log'),raw),faults=fault_lines(raw),sample=sample(q) if q['proc'].poll() is None else None)
  if any(v['faults'] for v in pre.values()):status='FAIL_RUNTIME';reason=reason or 'pre-close fault'
  sealed=dict(run=run,status=status,reason=reason,commit=commit,utc=utc().isoformat(),verdict=verdict,roles=pre)
  if menu:menu.seal(sealed)
  else:atomic(out/'before-close.json',sealed)
 except Exception as e:
  snapshot_error=str(e);status='FAIL_RUNTIME';reason='pre-close evidence error: '+snapshot_error;log('PRE_CLOSE_ERROR',reason=reason)
 close_errors=[]
 for q in roles:
  if q['proc'].poll() is None:
   try:
    hwnd=window(q);assert u.PostMessageW(hwnd,0x10,0,0),'close failed'
   except Exception as e:close_errors.append(dict(role=q['role'],reason=str(e)));log('CLOSE_ERROR',role=q['role'],reason=str(e))
 deadline=time.monotonic()+45
 while any(q['proc'].poll() is None for q in roles) and time.monotonic()<deadline:time.sleep(.5)
 result=dict(status=status,reason=reason,run=run,commit=commit,build=build,verdict=verdict,roles={},preClose=pre,snapshotError=snapshot_error,closeErrors=close_errors)
 for q in roles:
  role=q['role'];dest=out/(role+'-UE.log');raw=shared(q['log']) if q['log'].exists() else b'';dest.write_bytes(raw)
  prefix=split_log(raw_before[role],raw) if role in raw_before else None
  result['roles'][role]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest),faults=fault_lines(raw),preClosePrefixVerified=prefix is not None,cleanupFaults=fault_lines(prefix) if prefix is not None else [])
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items())
 result['cleanupClean']=not close_errors and all(v['exit']==0 and v['preClosePrefixVerified'] and not v['cleanupFaults'] for v in result['roles'].values())
 result['manualGameplay']='Operator only; mutation from existing authenticated host operation; no generated gameplay input or video.'
 result['IK']={'status':'NOT_OBSERVED','identity':verdict.get('identity'),'contactAcceptance':'OPEN for C; no automated contact PASS'}
 if len(pre)==2:
  try:
   analyzer=subprocess.run([sys.executable,str(p/'Tools/GP-040/analyze-ik-contact.py'),'--require-rig','--latest','5',str(out/'host-before-close.log'),str(out/'client-before-close.log')],capture_output=True,timeout=45)
   (out/'ik-contact-analysis.json').write_bytes(analyzer.stdout)
   (out/'ik-contact-analysis.stderr.log').write_bytes(analyzer.stderr)
   result['IK'].update(status='PAIRED_WITNESS_REVIEW_REQUIRED' if analyzer.returncode==0 and verdict.get('identity') else 'RIG_WITNESS_INCOMPLETE',analyzerExit=analyzer.returncode,analysisSHA256=sha(out/'ik-contact-analysis.json'))
  except Exception as e:result['IK'].update(status='ANALYZER_ERROR',reason=str(e))
 if menu and menu.frozen is not None:result=menu.finish_result(result)
 else:atomic(out/'runtime-result.json',result)
 if menu:menu.close()
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],result['IK']['status'],flush=True)
 if not(status=='MANUAL_C13_ACTIVE_AP_PASS_SCOPED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and result['cleanupClean'] and not snapshot_error and all(not v['faults'] for v in result['roles'].values())):sys.exit(2)
'''
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
assert not any(x in data for x in ("0x100","0x101","SendInput","keybd_event","mouse_event","-PWGv3GP040Capture"))
for rel,h in pins["blobs"].items():
 b=(p/"Plugins/AST_PWGv3/Source/AST_PWGv3"/rel).read_bytes();assert hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()==h,rel
assert sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")==pins["dllSHA256"]
assert sha(root/"CP744/build-r1.log")==pins["logSHA256"]
for rel,h in {**pins["beamAssets"],**pins["panelInputs"]}.items():assert sha(p/rel)==h,rel
with (report/"ManualBody4Mutation.py").open("x",encoding="utf-8") as f:f.write(data)
shutil.copyfile(root/"CP717/C13Witness.py",report/"C13Witness.py")
print("C13_REPIN_OK",len(pins["blobs"]),pins["dllSHA256"],sha(report/"ManualBody4Mutation.py"),sha(report/"C13Witness.py"),flush=True)
