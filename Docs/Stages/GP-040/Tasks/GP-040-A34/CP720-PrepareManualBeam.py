from pathlib import Path
import json, hashlib
root=Path("D:/0 Sirro/Reports/GP-040-A")
p=Path("D:/PWG")
report=Path(__file__).parent
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
pins=json.loads((root/"CP716/build-pins.json").read_text(encoding="utf-8-sig"))
for cp in (718,719):
 for f in json.loads((root/f"CP{cp}/candidate.json").read_text())["files"]:
  rel=f["path"][len(prefix):];assert pins["blobs"][rel]==f["pre"];pins["blobs"][rel]=f["post"]
for rel,h in pins["blobs"].items():assert blob(p/prefix/rel)==h,rel
assert b"Result: Succeeded" in (root/"CP719/build-r1.log").read_bytes()
pins["source"]="4c1e04eb23e2c46c0a0298e67ad6f9bc12336250"
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(root/"CP719/build-r1.log")
assets={
 "Plugins/AST_StateManager/Content/Blueprints/ActorComponent/BPC_StateManager.uasset":"0a83621c15cc99037dac98aa69eb2752089631c98604a3ee981914104195bac9",
 "Plugins/AST_ParkourSystem/Content/Blueprints/ActorComponent/BPC_ParkourSystem.uasset":"4621bcc47bbabbd1c5f7b0b4c52b3090d6c629a3007f979ef83cf87cdcca7afc"}
for f,h in assets.items():assert sha(p/f)==h
pins["beamAssets"]=assets
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
with (report/"build-pins.json").open("x") as f:json.dump(pins,f,indent=2)
print("PIN_VERIFIED",len(pins["blobs"]),pins["dllSHA256"],sha(report/"build-pins.json"),flush=True)
# Copy the prior actual owner setup/teardown, not its automated gameplay block.
old=root/"CP509/NativeBeamLive.py"
data=old.read_bytes().decode("utf-8-sig").replace("\r\n","\n")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub('"""CP509 original authored static Beam independent owner and real normal-input MP support trial."""','"""CP720 manual authored Beam, actual player input only. No automated gameplay, video or capture."""')
sub("pins=readjson(package/'CP509/build-pins.json')","pins=readjson(package/'CP720/build-pins.json')")
sub("source=='6b9e67e5c596ffa06a09b91532e4fba9e6ea08f3'","source=='4c1e04eb23e2c46c0a0298e67ad6f9bc12336250'")
sub(" assert sha(a).lower()==row['sha256'].lower()"," expected=pins['beamAssets'].get(a.relative_to(p).as_posix(),row['sha256']).lower()\n assert sha(a).lower()==expected")
sub("assert sha(DLL).lower()==pins['dllSHA256'] and sha(GAME).lower()==pins['gameSHA256']","for rel,expected in pins['beamAssets'].items():\n assert sha(p/rel)==expected;currentPins[rel]=expected\nassert sha(DLL).lower()==pins['dllSHA256'] and sha(GAME).lower()==pins['gameSHA256']")
sub("buildLog=package/'CP509/build.log'","buildLog=package/'CP719/build-r1.log'")
start=data.index("backup=package/'CP440'")
end=data.index("(out/'physical-inputs.json')",start)
data=data[:start]+"suffix='CP720-NP10-MANUAL-BEAM-'+str(side)+'-R01';run='20261210-GP040-'+suffix;out=package/suffix;out.mkdir(exist_ok=False)\n"+data[end:]
sub("'-PWGv3GP040Capture',","")
sub("u.MapVirtualKeyW.argtypes=[W.UINT,W.UINT];u.MapVirtualKeyW.restype=W.UINT\n","")
sub("u.GetForegroundWindow.restype=W.HWND\n","")
# No extra active gameplay writer: all steps are genuine operator input.
start=data.index(" # Reuse the repository's existing bounded targeted normal-key input")
end=data.index("\nexcept Exception as e:",start)
data=data[:start]+''' verdict['beforeGameplay']=phase(observe,10,'native owners before gameplay')
 ids={x['role']:x['player_id'] for x in verdict['possession']['client']['roots'] if x['role'] in (1,2)}
 assert set(ids)=={1,2} and ids[1]!=ids[2]
 # State receipts come from the actual original setter, never from geometry alone.
 def beam_events(q):
  return [fields(l) for l in rows(q,'GP040_BEAM_STATE ')]
 def support_rows(q,role):
  return [fields(l) for l in rows(q,'GP020_C_TICK ') if fields(l).get('role')==str(role)]
 def observed(q,role):
  events=beam_events(q)
  if any(e.get('ok')!='1' or abs(float(e.get('radius','0'))-30.)>.01 for e in events):raise RuntimeError('BEAM actual setter/capsule mismatch')
  enters=[e for e in events if e.get('before')=='0' and e.get('next')=='14' and e.get('after')=='14']
  exits=[e for e in events if e.get('before')=='14' and e.get('next')=='0' and e.get('after')=='0']
  rows_=support_rows(q,role)
  # Capture the actual local owner log and distinguish absence of support
  # after entry, rather than calling a position-only sample a state PASS.
  if len(enters)>=2 and len(exits)>=2 and any(r.get('ground')=='3' for r in rows_):
   return dict(entries=enters,exits=exits,ground=rows_[-200:])
  return None
 def say(words):
  # Optional speech announcement for the human operator; no desktop input.
  try:
   phrase=words.replace("'","''")
   subprocess.Popen(['powershell','-NoProfile','-NonInteractive','-Command',"Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try {$v=$s.GetInstalledVoices()|Where-Object {$_.Enabled -and $_.VoiceInfo.Culture.Name -eq 'pl-PL'}|Select-Object -First 1; if($v){$s.SelectVoice($v.VoiceInfo.Name);$s.Speak('"+phrase+"')}} finally {$s.Dispose()}"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  except OSError:pass
 verdict['manual']={}
 for role,q,native_role in [('client',c,2),('host',h,3)]:
  log('MANUAL_READY',role=role,pid=q['proc'].pid,player=ids[2 if role=='client' else 1],instruction='Only operator: walk right to about x=270, then SPACE+D to jump onto beam x300..400 (top125). Stop at center. Walk right until exiting beam, then return to jump onto it again and jump off to lose support. Leave other pawn parked outside beam. No video or synthetic input.')
  say(('Klient, prawe okno.' if role=='client' else 'Host, lewe okno.')+' Test belki gotowy. Podejdź do belki, wskocz na środek, przejdź do końca, wróć na belkę i zeskocz. Drugi gracz pozostaje w miejscu.')
  until=time.monotonic()+120
  samples=[];last=-1;observed_result=None
  while time.monotonic()<until:
   for peer in roles:assert peer['proc'].poll() is None,'UE exited during manual observation'
   faults()
   a=sample(q)
   if a and a['seq']!=last:
    samples.append(a);last=a['seq']
   observed_result=observed(q,native_role)
   if observed_result:break
   time.sleep(.25)
  verdict['manual'][role]=dict(player=ids[2 if role=='client' else 1],samples=samples,events=beam_events(q),observed=observed_result)
  log('MANUAL_ROLE_RESULT',role=role,observed=bool(observed_result),events=beam_events(q))
  if not observed_result:break
 verdict['after']=phase(observe,5,'bilateral actual owner after manual gameplay')
 for peer in (h,c):
  verdict.setdefault('native',{})[peer['role']]=rows(peer,'GP020D32_COMMIT ')[-200:]
  verdict.setdefault('ground',{})[peer['role']]=rows(peer,'GP020_C_TICK ')[-200:]
 faults()
 status='BEAM_MANUAL_STATE_OBSERVED_REVIEW_REQUIRED' if len(verdict['manual'])==2 and all(v['observed'] for v in verdict['manual'].values()) else 'BEAM_MANUAL_INCOMPLETE'
 log('BEAM_MANUAL_EVIDENCE',status=status)
'''+data[end:]
sub("result['manualGameplay']='One bounded normal-input attempt; no full gameplay acceptance without reviewed evidence.'","result['manualGameplay']='One bounded human-only session with sequential actual client/host roles. No video/capture. Review original transitions and loss/exit, not automatic full acceptance.'")
sub("status=='BEAM_NATIVE_MP_OBSERVED_REVIEW_REQUIRED'","status=='BEAM_MANUAL_STATE_OBSERVED_REVIEW_REQUIRED'")
assert not any(x in data for x in ('0x100','0x101','MapVirtualKey','GetForegroundWindow','SendInput','keybd_event','mouse_event'))
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
with (report/"ManualBeam.py").open("x",encoding="utf-8") as f:f.write(data)
print("MANUAL_BEAM_PIN",sha(report/"ManualBeam.py"),flush=True)
