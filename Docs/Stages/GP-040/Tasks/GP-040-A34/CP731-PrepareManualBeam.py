from pathlib import Path
import hashlib,json,shutil
root=Path("D:/0 Sirro/Reports/GP-040-A");p=Path("D:/PWG");report=Path(__file__).parent
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
pins=json.loads((root/"CP726/build-pins.json").read_text())
for cp in (728,730):
 for f in json.loads((root/f"CP{cp}/candidate.json").read_text())["files"]:
  rel=f["path"][len(prefix):];assert pins["blobs"][rel]==f["pre"],rel;pins["blobs"][rel]=f["post"]
for rel,h in pins["blobs"].items():assert blob(p/prefix/rel)==h,rel
assert b"Result: Succeeded" in (root/"CP730/build-r1.log").read_bytes()
pins["source"]="52e8e314181ab1073047260d3be027de9444319c"
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(root/"CP730/build-r1.log")
for rel,h in pins["beamAssets"].items():assert sha(p/rel)==h
mesh="Plugins/AST_ParkourSystem/Content/Meshes/BeamMesh.uasset"
pins["beamAssets"][mesh]=sha(p/mesh)
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
prior=root/"CP726/ManualBeam.py"
assert sha(prior)=="718b45299de6c01103dc7b953780d78a7d45edd6f45b08dbb7b666782d3bbe43"
data=prior.read_text(encoding="utf-8-sig")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub('CP726 walk-on authored Beam','CP731 walk-on authored Beam')
sub("CP726/build-pins.json","CP731/build-pins.json")
sub("ebc33723fcee2a3c0cea90681c86d628befa1126",pins["source"])
sub("CP725/build-r1.log","CP730/build-r1.log")
sub("CP726-NP10-WALKON-BEAM-","CP731-NP10-WALKON-BEAM-")
sub("P=pathlib.Path","from BeamStopMenu import StopMenu,atomic,durable_bytes,split_log\nP=pathlib.Path")
sub("def alive():\n guard()","class OperatorStopped(Exception):pass\ndef check_operator():\n if menu:\n  menu.pump()\n  if menu.stop:raise OperatorStopped('human requested controlled finish')\ndef alive():\n check_operator()\n guard()")
sub("status='NOT_RUN';reason=None;verdict={}","status='NOT_RUN';reason=None;verdict={};menu=None")
sub("try:\n h=launch('host');","try:\n menu=StopMenu(out,run)\n h=launch('host');")
sub(" verdict['beforeGameplay']=phase(observe,10,'native owners before gameplay')",''' verdict['beforeGameplay']=phase(observe,10,'native owners before gameplay')
 def mesh_receipt(q):
  wanted='authority' if q['role']=='host' else 'client'
  return next((r for r in rows(q,'GP040_BEAM_MESH ') if fields(r).get('role')==wanted and fields(r).get('key')=='3' and fields(r).get('visible')=='1' and fields(r).get('collision')=='0' and fields(r).get('asset')=='/AST_ParkourSystem/Meshes/BeamMesh.BeamMesh'),None)
 verdict['meshReceipt']={q['role']:phase(lambda q=q:mesh_receipt(q),20,'actual authored mesh '+q['role']) for q in (h,c)}
 menu.set_stage('VISUAL','Sprawdź widoczność belki w obu oknach. Zaznacz tylko widoczne. Jeśli nie widać — zakończ próbę.')
 log('VISUAL_READY',receipts=verdict['meshReceipt'])
 end=time.monotonic()+120
 while not (menu.checked['mesh_host'] and menu.checked['mesh_client']):
  alive();faults()
  if time.monotonic()>end:raise OperatorStopped('visual observations not confirmed')
  time.sleep(.2)
 verdict['visualConfirmed']=dict(menu.checked)
'''.rstrip())
sub("  baseline=dict(events=len(beam_events(q,native_role))",'''  menu.set_stage(role.upper(),'Steruj wyłącznie '+('klientem (prawe okno)' if role=='client' else 'hostem (lewe okno)')+'. D bez skoku. Potwierdź animację w obu oknach, następnie zejdź z belki.')
  baseline=dict(events=len(beam_events(q,native_role))''')
sub("  while time.monotonic()<until:\n   for peer in roles:assert peer['proc'].poll() is None,'UE exited during manual observation'\n   faults()",'''  while time.monotonic()<until:
   check_operator()
   for peer in roles:assert peer['proc'].poll() is None,'UE exited during manual observation'
   faults()''')
sub("   observed_result=observed(q,native_role,samples,baseline)\n   if observed_result:break",'''   observed_result=observed(q,native_role,samples,baseline)
   verdict['manual'][role]=dict(player=ids[2 if role=='client' else 1],samples=samples,events=beam_events(q,native_role)[baseline['events']:],observed=observed_result)
   if observed_result and menu.checked[role+'_anim_local'] and menu.checked[role+'_anim_remote']:break''')
sub("  if not observed_result:break","  if not observed_result or not (menu.checked[role+'_anim_local'] and menu.checked[role+'_anim_remote']):break")
sub(" status='BEAM_MANUAL_STATE_OBSERVED_REVIEW_REQUIRED' if len(verdict['manual'])==2 and all(v['observed'] for v in verdict['manual'].values()) else 'BEAM_MANUAL_INCOMPLETE'", " status='BEAM_MANUAL_STATE_OBSERVED_REVIEW_REQUIRED' if len(verdict['manual'])==2 and all(v['observed'] for v in verdict['manual'].values()) and all(menu.checked.values()) else 'BEAM_MANUAL_INCOMPLETE'")
start=data.index("\nexcept Exception as e:\n reason=str(e);status=")
data=data[:start]+'''
except OperatorStopped as e:
 reason=str(e);status='STOP_OPERATOR';log('OPERATOR_STOP',reason=reason)
except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if roles else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 # Seal evidence *before* any owned game window is closed. Keep both
 # this snapshot and complete final logs; never relabel a pre-close failure.
 def fault_lines(raw):
  return [l for l in raw.decode('utf-8-sig',errors='replace').splitlines() if ('Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'J1_DENY ' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l) and 'Command Line:' not in l]
 pre={};raw_before={};snapshot_error=None
 try:
  for q in roles:
   role=q['role'];raw=shared(q['log']) if q['log'].exists() else b''
   raw_before[role]=raw
   pre[role]=dict(pid=q['proc'].pid,bytes=len(raw),sha256=durable_bytes(out/(role+'-before-close.log'),raw),faults=fault_lines(raw),sample=sample(q) if q['proc'].poll() is None else None)
  if any(v['faults'] for v in pre.values()):status='FAIL_RUNTIME';reason=reason or 'pre-close fault'
  atomic(out/'before-close.json',dict(status=status,reason=reason,run=run,source=commit,utc=utc().isoformat(),verdict=verdict,roles=pre,operator=menu.checked if menu else {},request=menu.request if menu else None))
 except Exception as e:
  snapshot_error=str(e);status='FAIL_RUNTIME';reason='pre-close evidence error: '+snapshot_error
  log('PRE_CLOSE_ERROR',reason=reason)
 # Host first, then client immediately: no intentional live AP departure.
 # Any shutdown fault remains in the full logs and is separately labelled.
 close_errors=[]
 for q in roles:
  if q['proc'].poll() is None:
   try:
    hwnd=window(q);assert u.PostMessageW(hwnd,0x10,0,0),'close failed'
   except Exception as e:
    close_errors.append(dict(role=q['role'],reason=str(e)));log('CLOSE_ERROR',role=q['role'],reason=str(e))
 deadline=time.monotonic()+45
 while any(q['proc'].poll() is None for q in roles) and time.monotonic()<deadline:time.sleep(.5)
 result=dict(status=status,reason=reason,run=run,commit=commit,build=build,verdict=verdict,roles={},operator=menu.checked if menu else {},request=menu.request if menu else None,preClose=pre,snapshotError=snapshot_error,closeErrors=close_errors)
 for q in roles:
  role=q['role'];dest=out/(role+'-UE.log')
  raw=shared(q['log']) if q['log'].exists() else b''
  dest.write_bytes(raw)
  prefix=split_log(raw_before[role],raw) if role in raw_before else None
  result['roles'][role]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest),faults=fault_lines(raw),preClosePrefixVerified=prefix is not None,cleanupFaults=fault_lines(prefix) if prefix is not None else [])
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items())
 result['manualGameplay']='Human-only walk-on; independent visual/animation checkboxes. No video/capture or synthesized input. Full logs and frozen pre-close evidence; cleanup failures never erased.'
 result['cleanupClean']=not close_errors and all(v['exit']==0 and v['preClosePrefixVerified'] and not v['cleanupFaults'] for v in result['roles'].values())
 atomic(out/'runtime-result.json',result)
 if menu:menu.close()
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],result['cleanupClean'],flush=True)
 if not(status=='BEAM_MANUAL_STATE_OBSERVED_REVIEW_REQUIRED' and not snapshot_error and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and result['cleanupClean'] and all(not v['faults'] for v in result['roles'].values())):sys.exit(2)
'''
assert not any(x in data for x in ('0x100','0x101','MapVirtualKey','GetForegroundWindow','SendInput','keybd_event','mouse_event','SPACE+D'))
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
menu_src=root/"CP729/BeamStopMenu.py"
for f in ("build-pins.json","ManualBeam.py","BeamStopMenu.py"):assert not (report/f).exists()
with (report/"build-pins.json").open("x") as f:json.dump(pins,f,indent=2)
with (report/"ManualBeam.py").open("x",encoding="utf-8") as f:f.write(data)
shutil.copyfile(menu_src,report/"BeamStopMenu.py")
assert sha(menu_src)==sha(report/"BeamStopMenu.py")
print("PIN_VERIFIED",len(pins["blobs"]),pins["dllSHA256"],sha(report/"build-pins.json"),sha(report/"ManualBeam.py"),sha(report/"BeamStopMenu.py"),flush=True)
