from pathlib import Path
import hashlib,json
root=Path("D:/0 Sirro/Reports/GP-040-A");p=Path("D:/PWG");report=Path(__file__).parent
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
pins=json.loads((root/"CP731/build-pins.json").read_text())
for cp in (734,736):
 for f in json.loads((root/f"CP{cp}/candidate.json").read_text())["files"]:
  rel=f["path"][len(prefix):];assert pins["blobs"][rel]==f["pre"],rel;pins["blobs"][rel]=f["post"]
for rel,h in pins["blobs"].items():assert blob(p/prefix/rel)==h,rel
assert b"Result: Succeeded" in (root/"CP736/build-r1.log").read_bytes()
pins["source"]="620e7c934f65fad50732b65d45686e9955592151"
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(root/"CP736/build-r1.log")
for rel,h in pins["beamAssets"].items():assert sha(p/rel)==h
shared_panel={"Tools/ManualTrial/trial_panel.py":"18c623c261fc58c107d8f36866c465b1c6a90869","Tools/ManualTrial/beam.example.json":"9a2583a2c6d2cf1f5e307ab04d96aa6ef62b7898"}
for rel,h in shared_panel.items():
 # CP733 exact Git blobs. ReMCP read_file normalizes line endings;
 # compare LF content to canonical blob, then pin exact local bytes.
 b=(p/rel).read_bytes().replace(b"\r\n",b"\n")
 assert hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()==h,rel
pins["panelInputs"]={rel:sha(p/rel) for rel in shared_panel}
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
prior=root/"CP731/ManualBeam.py"
assert sha(prior)=="e7cbaeb40e06ee02f250aa9a8dd49bb14543453c6ec7578896d157cc858c3cfb"
data=prior.read_text(encoding="utf-8-sig")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub('CP731 walk-on authored Beam','CP737 walk-on authored Beam')
sub("from BeamStopMenu import StopMenu,atomic,durable_bytes,split_log",'''sys.path.insert(0,"D:/PWG/Tools/ManualTrial")
from trial_panel import StopMenu,atomic,durable_bytes,split_log''')
sub("CP731/build-pins.json","CP737/build-pins.json")
sub("52e8e314181ab1073047260d3be027de9444319c",pins["source"])
sub("CP730/build-r1.log","CP736/build-r1.log")
sub("CP731-NP10-WALKON-BEAM-","CP737-NP10-WALKON-BEAM-")
sub("assert sha(DLL).lower()==pins['dllSHA256']",'''for rel,expected in pins['panelInputs'].items():
 assert sha(p/rel)==expected,rel
 currentPins[rel]=expected
assert sha(DLL).lower()==pins['dllSHA256']''')
sub("menu=StopMenu(out,run)","menu=StopMenu(out,run,readjson(p/'Tools/ManualTrial/beam.example.json'))")
sub("Sprawdź widoczność belki w obu oknach. Zaznacz tylko widoczne. Jeśli nie widać — zakończ próbę.","Sprawdź widoczność belki w obu oknach. NIE steruj jeszcze postacią. Zaznacz tylko widoczne. Jeśli nie widać — zakończ próbę.")
sub("  ground=[fields(l) for l in rows(q,'GP020_C_TICK ') if fields(l).get('pawn')==pawn and fields(l).get('role')==str(role) and fields(l).get('resim')=='0']",'''  ground=[fields(l) for l in rows(q,'GP020_C_TICK ')[baseline['ground']:] if fields(l).get('pawn')==pawn and fields(l).get('role')==str(role) and fields(l).get('resim')=='0']
  if len({(e['pawn'],e['frame']) for e in events})!=len(events):
   raise RuntimeError('BEAM_ENDPOINT_STATE_OSCILLATION: repeated setter in the same engine frame')
  if len(enters)!=1 or len(exits)!=1:return None''')
sub("  menu.set_stage(role.upper(),'Steruj wyłącznie '+('klientem (prawe okno)' if role=='client' else 'hostem (lewe okno)')+'. D bez skoku. Potwierdź animację w obu oknach, następnie zejdź z belki.')\n  baseline=dict(events=len(beam_events(q,native_role)),transitions=len([l for l in rows(q,'GP040_BEAM_TRANSITION ') if fields(l).get('role')==str(native_role)]),layers=len([l for l in rows(q,'GP040_BEAM_LAYER ') if fields(l).get('role')==str(native_role)]))",'''  menu.set_stage('PREPARE_'+role.upper(),'Przygotowanie '+role+'. Zaczekaj na gotowość. Jeśli jesteś już na belce lub za nią, wróć na lewe podłoże i zatrzymaj się.')
  def entry_start():
   a=stopped(q)
   return a if a and a['pos']['x']<260 and abs(a['pos']['z']-116)<3 else None
  starting=phase(entry_start,90,'role starts on ordinary ground '+role)
  baseline=dict(events=len(beam_events(q,native_role)),transitions=len([l for l in rows(q,'GP040_BEAM_TRANSITION ') if fields(l).get('role')==str(native_role)]),layers=len([l for l in rows(q,'GP040_BEAM_LAYER ') if fields(l).get('role')==str(native_role)]),ground=len(rows(q,'GP020_C_TICK ')))
  verdict.setdefault('roleBaseline',{})[role]=dict(start=starting,counts=baseline)
  menu.set_stage(role.upper(),'Steruj wyłącznie '+('klientem (prawe okno)' if role=='client' else 'hostem (lewe okno)')+'. D bez skoku. Potwierdź animację w obu oknach, następnie zejdź z belki.')''')
sub("  samples=[];last=-1;observed_result=None","  samples=[starting];last=starting['seq'];observed_result=None")
# Record samples BEFORE evaluator may report a real oscillation/geometry failure.
sub("   observed_result=observed(q,native_role,samples,baseline)\n   verdict['manual'][role]=dict",'''   verdict['manual'][role]=dict(player=ids[2 if role=='client' else 1],samples=samples,events=beam_events(q,native_role)[baseline['events']:],observed=None)
   observed_result=observed(q,native_role,samples,baseline)
   verdict['manual'][role]=dict''')
sub("  atomic(out/'before-close.json',dict(status=status,reason=reason,run=run,source=commit,utc=utc().isoformat(),verdict=verdict,roles=pre,operator=menu.checked if menu else {},request=menu.request if menu else None))",'''  sealed=dict(status=status,reason=reason,run=run,source=commit,utc=utc().isoformat(),verdict=verdict,roles=pre)
  if menu:menu.seal(sealed)
  else:atomic(out/'before-close.json',sealed)''')
sub(" atomic(out/'runtime-result.json',result)\n if menu:menu.close()",''' if menu and menu.frozen is not None:
  result=menu.finish_result(result)
 else:
  if menu:result.update(comment=menu.snapshot()['comment'],operatorObservation=menu.snapshot())
  atomic(out/'runtime-result.json',result)
 if menu:menu.close()''')
assert not any(x in data for x in ('0x100','0x101','MapVirtualKey','GetForegroundWindow','SendInput','keybd_event','mouse_event','SPACE+D'))
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
for f in ("build-pins.json","ManualBeam.py"):assert not (report/f).exists()
with (report/"build-pins.json").open("x") as f:json.dump(pins,f,indent=2)
with (report/"ManualBeam.py").open("x",encoding="utf-8") as f:f.write(data)
print("PIN_VERIFIED",len(pins["blobs"]),pins["dllSHA256"],sha(report/"build-pins.json"),sha(report/"ManualBeam.py"),pins["panelInputs"],flush=True)
