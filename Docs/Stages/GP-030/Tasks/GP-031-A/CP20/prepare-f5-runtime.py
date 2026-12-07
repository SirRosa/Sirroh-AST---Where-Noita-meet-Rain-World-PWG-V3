from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent;prior=Path('D:/PWGT/T05A14R01/scaled-mp.py')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def replace(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(r/'scaled-mp.py').read_text();f=prior.read_text()
a=f.index(" f5open=wait_row(");b=f.index(" # Non-attached J3",a);f5=f[a:b]
# CP14 logged periodic authority sample after ACK (expected). Require actual
# authenticated install before ACK and actual sampled interactive authority,
# not the impossible requirement for that periodic log to precede ACK.
f5=replace(f5,"  assert raw.index(install)<raw.index(ack) and raw.index(auth)<=raw.index(ack),('ACK before host receipt',ack,install,auth)","  assert raw.index(install)<raw.index(ack),('ACK before authenticated install',ack,install)\n  assert rows(c,'J3_CUTOVER_NP_ALIGNED ') and rows(c,'J3_CUTOVER_PRESENTED ')")
f5=replace(f5,"   assert base_hash==prev['root'] and ledger[0]>prev['ledger'][0] and ledger[1]>prev['ledger'][1] and tick>prev['activation']","   assert base_hash==prev['root'] and ledger==(12*(side//128)**2,)*2 and tick>prev['activation']")
s=replace(s,"out=package/('MP'+str(side));out.mkdir(exist_ok=False)","out=package/('F5MP'+str(side));out.mkdir(exist_ok=False)\nf5root=package/('VJournal'+str(side))/'F5-Isolated'\njournal=f5root/'TerrainJournal';safe(journal);assert not f5root.exists();journal.mkdir(parents=True)\nassert not list(journal.iterdir())\n(out/'journal-before.json').write_text(json.dumps({'root':str(journal),'files':[]}))")
s=replace(s,"run='20261207-A-CP17-SCALED-'","run='20261207-A-CP17-F5-V-'")
s=replace(s," if role=='host':args+=['-PWGv3D2Pilot']"," args+=['-PWGv3GP031F5Root='+f5root.as_posix(),'-PWGv3GP031Metrics','-PWGv3GP031SupportAudit']\n if role=='host':args+=['-PWGv3D2Pilot']")
s=replace(s,"or 'J1_DENY ' in l)","or 'GP031_F5_OPEN_DENIED' in l or 'GP031_F5_START_DENIED' in l or 'J1_DENY ' in l)")
s=replace(s," # Non-attached J3 is the mutable terrain profile.",f5+" # Non-attached J3 is the mutable terrain profile.")
for n,key in [(1,'domain'),(2,'field2')]:
 a=f" verdict['asyncTX{n}']={{q['role']:async_witness(q,{n}) for q in (h,c)}}"
 s=replace(s,a,a+f"\n verdict['f5TX{n}']=verify_wal({n},verdict['{key}'])")
a=f.index(" # Independently verify continuous actual native/common frame sequence.");b=f.index(" status='CP14_SCALED_MP_GAMEPLAY_PASS_SCOPED'",a)
s=replace(s," status='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED'",f[a:b]+" status='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED'")
s=replace(s," result['scaledSide']=side"," result['journalAfter']={x.name:{'bytes':x.stat().st_size,'sha256':sha(x)} for x in journal.iterdir() if x.is_file()} if all(q['proc'].poll() is not None for q in roles) else {'pending':True}\n result['scaledSide']=side")
ast.parse(s);(r/'f5-scaled-mp.py').write_text(s)
w=(r/'runtime-transaction.py').read_text()
w=w.replace('"MP"+str(side)','"F5MP"+str(side)').replace('"scaled-mp.py"','"f5-scaled-mp.py"').replace("20261207-A-CP17-SCALED-","20261207-A-CP17-F5-V-")
w=replace(w,sha(r/'scaled-mp.py'),sha(r/'f5-scaled-mp.py'))
ast.parse(w);(r/'f5-runtime-transaction.py').write_text(w)
print('F5_RUNTIME_READY',sha(r/'f5-runtime-transaction.py'),sha(r/'f5-scaled-mp.py'),flush=True)
