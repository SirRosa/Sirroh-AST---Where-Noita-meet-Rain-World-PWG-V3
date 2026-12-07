from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent;old=Path('D:/PWGT/A17R01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
q=json.loads((r/'candidate-manifest.json').read_text());t=json.loads((r/'transaction.json').read_text())
assert q['sourceIdentity']=='79f7810886d30fcc473ee4a291e270e2f1db255c' and q['buildExit']==0 and t['state']=='RESTORED_SLOT_RELEASED' and not t['failure']
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(old/'f5-scaled-mp.py').read_text()
for a,b in [('A17R01','A22R01'),('CP17','CP22'),('369d84359bb105de2ef81f3d27dce56dfd6df2fc',q['sourceIdentity']),('5b0acf7281266526d8df5b3e3952e6079059d454be98c6f95e38c5276fe24f62',sha(r/'candidate-manifest.json')),('F5MP','ColdMP'),('F5-V-','F5-COLD-')]:
 assert a in s,a;s=s.replace(a,b)
a=s.index("f5root=package/");b=s.index("(out/'physical-inputs.json')",a)
s=s[:a]+'''source=P('D:/PWGT/A17R01')
source_result=readjson(source/('F5MP'+str(side))/'runtime-result.json')
assert source_result['status']=='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED'
sv=source_result['verdict'];head=sv['f5TX2'];first=sv['f5Common']['first'][1];budget=sv['f5Common']['last'][0]
coldSpec=','.join(map(str,(first,budget,2,head['record'],head['root'],*head['ledger'])))
original=source/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
f5root=package/('ColdJournal'+str(side))/'F5-Isolated'
journal=f5root/'TerrainJournal';safe(journal);assert not f5root.exists()
shutil.copytree(original,journal)
journalBefore={f.name:sha(f) for f in original.iterdir()}
assert journalBefore=={f.name:sha(f) for f in journal.iterdir()}=={k:v['sha256'] for k,v in source_result['journalAfter'].items()}
(out/'journal-before.json').write_text(json.dumps(journalBefore))
'''+s[b:]
s=rep(s," args+=['-PWGv3GP031F5Root='+f5root.as_posix(),'-PWGv3GP031Metrics','-PWGv3GP031SupportAudit']"," args+=['-PWGv3GP031F5Root='+f5root.as_posix()]\n if role=='host':args+=['-PWGv3GP031F5Replay='+coldSpec]")
a=s.index(" f5open=wait_row(");b=s.index("\nexcept Exception as e:",a)
s=s[:a]+''' cold=wait_row(h,'GP031_F5_REPLAY_OPEN ',lambda x:x.get('head')=='2',45)
 cf=fields(cold);assert int(cf['first'])==first and int(cf['tick'])==head['activation'] and int(cf['budget'])==budget
 denial=wait_row(c,'GP031_F5_CLIENT_DENIED ',lambda x:x.get('writer')=='0' and x.get('role')=='client',45) if rows(c,'GP031_F5_CLIENT_DENIED ') else None
 done=wait_row(h,'GP031_F5_REPLAY_COMPLETE ',lambda x:x.get('tx')=='2',120)
 f=fields(done)
 assert f['root']==head['root'] and f['record']==head['record'] and (int(f['ledger7']),int(f['ledger42']))==tuple(head['ledger'])
 assert int(f['tick'])==head['activation'] and int(f['archived_native'])==first+head['activation']-1 and f['gameplay']=='0' and f['writes']=='0' and int(f['high'])>0 and int(f['runs'])>0
 commits=[fields(x) for x in rows(h,'GP031_F5_REPLAY_COMMIT ')]
 assert [(int(x['tick']),int(x['archived_native'])) for x in commits]==[(1,first),(head['activation'],first+head['activation']-1)]
 ppm=wait_row(h,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')=='2',20)
 path=P(ppm.split(' file=',1)[1]);assert path.resolve().is_relative_to((h['root']/'Saved/ChatGPT/J2Viewport').resolve())
 data=path.read_bytes();assert data.startswith(b'P6\\n880 540\\n255\\n') and len(data)==15+880*540*3
 shutil.copy2(path,out/'host-recovered-TX2.ppm')
 # Recovery may produce cosmetics only after the actual final viewport gate.
 cap=wait_row(h,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')=='2' and x.get('result')=='1',45)
 png=P(cap.split(' file=',1)[1]);assert png.resolve().is_relative_to((h['root']/'Saved/ChatGPT/GP031Showcase').resolve())
 shutil.copy2(png,out/'host-recovered-TX2.png')
 assert all(not sample(q)['active'] for q in (h,c))
 for q in (h,c):
  assert not rows(q,'GP031_F5_ACK ') and not rows(q,'GP031_F5_START_RELEASE ') and not rows(q,'J3_SERVER_TRANSFER ') and not rows(q,'J3_SERVER_CLIENT_INSTALLED ') and not rows(q,'J3_CUTOVER_NP_ALIGNED ') and not rows(q,'GP020D32_COMMON ')
 assert {f.name:sha(f) for f in journal.iterdir()}==journalBefore=={f.name:sha(f) for f in original.iterdir()}
 faults()
 verdict['cold']={'open':cold,'done':done,'commits':commits,'ppm':ppm,'png':cap,'clientDeniedMarker':denial,'journalUnchanged':True}
 log('COLD_RECOVERY_VERIFIED',**verdict['cold'])
 status='CP22_SCALED_MP_GAMEPLAY_PASS_SCOPED' # wrapper legacy status; gameplay=0 explicitly in cold proof
'''+s[b:]
s=s.replace("status='CP22_SCALED_MP_GAMEPLAY_PASS_SCOPED' # wrapper legacy status; gameplay=0 explicitly in cold proof","status='CP22_COLD_TERRAIN_REPLAY_PASS_SCOPED'")
ast.parse(s);(r/'cold-mp.py').write_text(s)
w=(old/'f5-runtime-transaction.py').read_text()
for a,b in [('A17R01','A22R01'),('CP17','CP22'),('369d84359bb105de2ef81f3d27dce56dfd6df2fc',q['sourceIdentity']),('5b0acf7281266526d8df5b3e3952e6079059d454be98c6f95e38c5276fe24f62',sha(r/'candidate-manifest.json')),(sha(old/'transaction.json'),sha(r/'transaction.json')),(sha(old/'f5-scaled-mp.py'),sha(r/'cold-mp.py')),(sha(old/'manifest.json'),sha(r/'manifest.json')),('F5MP','ColdMP'),('F5-V-','F5-COLD-'),('f5-scaled-mp.py','cold-mp.py'),('CP22_SCALED_MP_GAMEPLAY_PASS_SCOPED','CP22_COLD_TERRAIN_REPLAY_PASS_SCOPED')]:
 assert a in w,a;w=w.replace(a,b)
ast.parse(w);(r/'cold-runtime-transaction.py').write_text(w)
print('COLD_RUNTIME_READY',sha(r/'cold-runtime-transaction.py'),sha(r/'cold-mp.py'))
