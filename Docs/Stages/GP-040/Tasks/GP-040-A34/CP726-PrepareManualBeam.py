from pathlib import Path
import json, hashlib
root=Path("D:/0 Sirro/Reports/GP-040-A")
p=Path("D:/PWG")
report=Path(__file__).parent
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
pins=json.loads((root/"CP720/build-pins.json").read_text(encoding="utf-8-sig"))
for cp in (722,723,725):
 for f in json.loads((root/f"CP{cp}/candidate.json").read_text(encoding="utf-8-sig"))["files"]:
  rel=f["path"][len(prefix):];assert pins["blobs"][rel]==f["pre"],rel;pins["blobs"][rel]=f["post"]
for rel,h in pins["blobs"].items():assert blob(p/prefix/rel)==h,rel
assert b"Result: Succeeded" in (root/"CP725/build-r1.log").read_bytes()
pins["source"]="ebc33723fcee2a3c0cea90681c86d628befa1126"
pins["dllSHA256"]=sha(p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll")
assert pins["gameSHA256"]==sha(p/"Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll")
pins["logSHA256"]=sha(root/"CP725/build-r1.log")
for rel,h in pins["beamAssets"].items():assert sha(p/rel)==h
assert {x.relative_to(p).as_posix():sha(x) for k in ("Saved/SaveGames","Saved/PWGv3Persistence") for x in (p/k).rglob("*") if x.is_file()}=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
data=(root/"CP720/ManualBeam.py").read_text(encoding="utf-8-sig")
def sub(a,b):
 global data
 assert data.count(a)==1,a
 data=data.replace(a,b)
sub('CP720 manual authored Beam, actual player input only.','CP726 walk-on authored Beam, actual player input only.')
sub("CP720/build-pins.json","CP726/build-pins.json")
sub("4c1e04eb23e2c46c0a0298e67ad6f9bc12336250",pins["source"])
sub("CP719/build-r1.log","CP725/build-r1.log")
sub("CP720-NP10-MANUAL-BEAM-","CP726-NP10-WALKON-BEAM-")
sub("'-PWGv3GP040AuthoredBeam',","'-PWGv3GP040AuthoredBeam','-PWGv3GP040BeamWalkOn',")
sub("abs(m[3]['z']-122.5)>.01","abs(m[3]['z']-27.5)>.01")
sub(" assert verdict['beamHost']==verdict['beamClient']"," assert verdict['beamHost']==verdict['beamClient'] and 'z=(25.000000,30.000000)' in verdict['beamHost']\n verdict['walkOnField']=phase(lambda:next(iter(rows(h,'GP040_BEAM_WALKON_FIELD ')),None),20,'actual canonical gap')")
start=data.index(" # State receipts come from the actual original setter")
end=data.index(" def say(words):",start)
data=data[:start]+''' # Each role starts on adjacent terrain and enters only by walking.
 def beam_events(q,role):
  return [fields(l) for l in rows(q,'GP040_BEAM_STATE ') if fields(l).get('role')==str(role)]
 def observed(q,role,samples,baseline):
  events=beam_events(q,role)[baseline['events']:]
  transitions=[fields(l) for l in rows(q,'GP040_BEAM_TRANSITION ') if fields(l).get('role')==str(role)][baseline['transitions']:]
  layers=[fields(l) for l in rows(q,'GP040_BEAM_LAYER ') if fields(l).get('role')==str(role)][baseline['layers']:]
  if any(e.get('ok')!='1' or abs(float(e.get('radius','0'))-30.)>.01 or abs(float(e.get('half','0'))-86.)>.01 for e in events):raise RuntimeError('BEAM actual setter/capsule mismatch')
  if any(t.get('ok')!='1' for t in transitions):raise RuntimeError('BEAM original state transition denied')
  enters=[e for e in transitions if e.get('kind')=='enter' and e.get('support')=='1']
  exits=[e for e in transitions if e.get('kind')=='exit']
  if not enters or not exits or len(events)<2:return None
  pawn=enters[0]['pawn']
  assert all(t['pawn']==pawn for t in transitions)
  ground=[fields(l) for l in rows(q,'GP020_C_TICK ') if fields(l).get('pawn')==pawn and fields(l).get('role')==str(role) and fields(l).get('resim')=='0']
  contact=[i for i,g in enumerate(ground) if g.get('ground')=='3' and 305<=float(g.get('x','0'))<=395 and abs(float(g.get('z','0'))-116)<3]
  if not contact:return None
  before=ground[:contact[0]]
  after=ground[contact[-1]+1:]
  entry_floor=[g for g in before if g.get('ground') not in ('0','3',None) and float(g['x'])<300 and abs(float(g['z'])-116)<3]
  exit_floor=[g for g in after if g.get('ground') not in ('0','3',None) and float(g['x'])>400 and abs(float(g['z'])-116)<3]
  parked=bool(samples and samples[-1]['pos']['x']> (530 if q['role']=='client' else 435) and samples[-1]['grounded'] and abs(samples[-1]['vel']['x'])<5)
  heights=[s['pos']['z'] for s in samples]
  if heights and max(heights)>121:raise RuntimeError('MANUAL_INCOMPLETE: unexpected vertical motion; walk-on required')
  if not entry_floor or not exit_floor or not parked:return None
  return dict(entries=enters,exits=exits,setter=events,layers=layers,contact=[ground[i] for i in contact],entryFloor=entry_floor[-5:],exitFloor=exit_floor[-5:])
'''+data[end:]
sub("  log('MANUAL_READY',role=role,pid=q['proc'].pid,player=ids[2 if role=='client' else 1],instruction='Only operator: walk right to about x=270, then SPACE+D to jump onto beam x300..400 (top125). Stop at center. Walk right until exiting beam, then return to jump onto it again and jump off to lose support. Leave other pawn parked outside beam. No video or synthetic input.')",
"""  baseline=dict(events=len(beam_events(q,native_role)),transitions=len([l for l in rows(q,'GP040_BEAM_TRANSITION ') if fields(l).get('role')==str(native_role)]),layers=len([l for l in rows(q,'GP040_BEAM_LAYER ') if fields(l).get('role')==str(native_role)]))
  log('MANUAL_READY',role=role,pid=q['proc'].pid,player=ids[2 if role=='client' else 1],instruction='Operator only: use D to WALK onto the thin beam x300..400, top30, no SPACE. Stop briefly at center x350, observe original balance animation in both windows, walk right off the beam and stop on ordinary ground '+('well beyond it at x550..650.' if role=='client' else 'at x445..480, before the parked client.')+' No video or synthetic input.')""")
sub("  say(('Klient, prawe okno.' if role=='client' else 'Host, lewe okno.')+' Test belki gotowy. Podejdź do belki, wskocz na środek, przejdź do końca, wróć na belkę i zeskocz. Drugi gracz pozostaje w miejscu.')",
"""  say(('Klient, prawe okno.' if role=='client' else 'Host, lewe okno.')+' Test belki gotowy. Użyj D, bez skoku wejdź na belkę. Zatrzymaj się na środku i sprawdź animację balansowania. Przejdź do końca, zejdź na podłoże i zatrzymaj się '+('daleko za belką.' if role=='client' else 'przed klientem.')+' Drugi gracz pozostaje w miejscu.')""")
sub("   observed_result=observed(q,native_role)","   observed_result=observed(q,native_role,samples,baseline)")
sub("events=beam_events(q),observed=observed_result","events=beam_events(q,native_role)[baseline['events']:],observed=observed_result")
sub("events=beam_events(q))","events=beam_events(q,native_role)[baseline['events']:])")
sub("One bounded human-only session with sequential actual client/host roles. No video/capture. Review original transitions and loss/exit, not automatic full acceptance.","One bounded human-only walk-on session; sequential actual client/host roles. No video/capture, no jumps. Actual original state/ground evidence, animation requires operator observation.")
assert not any(x in data for x in ('0x100','0x101','MapVirtualKey','GetForegroundWindow','SendInput','keybd_event','mouse_event','SPACE+D','top125'))
assert data.count("PostMessageW(hwnd,0x10,0,0)")==1
for f in ("build-pins.json","ManualBeam.py"):assert not (report/f).exists()
with (report/"build-pins.json").open("x") as f:json.dump(pins,f,indent=2)
with (report/"ManualBeam.py").open("x",encoding="utf-8") as f:f.write(data)
print("PIN_VERIFIED",len(pins["blobs"]),pins["dllSHA256"],sha(report/"build-pins.json"),sha(report/"ManualBeam.py"),flush=True)
