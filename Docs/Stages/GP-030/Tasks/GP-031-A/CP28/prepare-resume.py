from pathlib import Path
import json,hashlib,ast,sys,subprocess
r=Path(__file__).parent;old=Path('D:/PWGT/A23R01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def rep(s,a,b):
 assert s.count(a)==1,(a[:120],s.count(a));return s.replace(a,b)
assert sys.argv[1:] in (['--prepare'],['128'],['256'])
template=old/'cold-256-mp.py'
s=template.read_text()
s=s.replace('D:/PWGT/A23R01','D:/PWGT/A2CP28').replace('20261207-A-CP23-F5-COLD-','20261207-A2-CP28-F5-RESUME-').replace('ColdMP','RecoveredMP').replace('ColdJournal','RecoveredJournal').replace('GP-031-A\'','GP-031-A2\'').replace('cad498a65877134503364beecae7659ff830dce3','e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4').replace('qualified CP23 binary-only','qualified CP28 binary-only')
s=rep(s," if role=='host':args+=['-PWGv3GP031F5Replay='+coldSpec]"," args+=['-PWGv3GP031F5Replay='+coldSpec,'-PWGv3GP031F5Resume']")
s=rep(s,"cmd(h,'reset',seed=847,x=-85,z=126,scenario='GP010A_Control')","cmd(h,'reset',seed=847,x=-440,z=126,scenario='GP010A_Control')")
s=rep(s,"[(h,hs,-85),(c,cs,115)]","[(h,hs,-440),(c,cs,-240)]")
s=rep(s," assert all(not sample(q)['active'] for q in (h,c))\n for q in (h,c):\n  assert not rows(q,'GP031_F5_ACK ') and not rows(q,'GP031_F5_START_RELEASE ') and not rows(q,'J3_SERVER_TRANSFER ') and not rows(q,'J3_SERVER_CLIENT_INSTALLED ') and not rows(q,'J3_CUTOVER_NP_ALIGNED ') and not rows(q,'GP020D32_COMMON ')",""" # Require actual live fixed output at the immutable archived next frame.
 release=wait_row(h,'GP031_F5_RESUME_RELEASE ',lambda x:x.get('tx')=='2',200)
 rf=fields(release);assert int(rf['native'])==first+head['activation'] and int(rf['logical'])==head['activation']+1 and int(rf['origin'])==first and rf['fresh_pair']=='1'
 common=[fields(x) for x in rows(h,'GP020D32_COMMON ')]
 assert common and (int(common[0]['frame']),int(common[0]['native_frame']),int(common[0]['missing']))==(head['activation']+1,first+head['activation'],2)
 assert not rows(h,'GP031_F5_START_RELEASE ')
 textlog=native(h)
 assert textlog.index(done)<textlog.index(release) and textlog.index(release)<textlog.index('J3_SERVER_TRANSFER ')
 transfer=wait_row(h,'J3_SERVER_TRANSFER ',lambda x:x.get('tx')=='2' and x.get('serial')=='1' and x.get('snapshot')=='1',90)
 presented=wait_row(c,'J3_CUTOVER_PRESENTED ',lambda x:x.get('tx')=='2' and x.get('serial')=='1',90)
 installed=wait_row(h,'J3_SERVER_CLIENT_INSTALLED ',lambda x:x.get('tx')=='2' and x.get('serial')=='1' and x.get('player')==str(client_id),90)
 hd=fields(wait_row(h,'J3_SERVER_CONTENT ',lambda x:x.get('tx')=='2',20))['digest']
 cd=fields(wait_row(c,'J3_CLIENT_CONTENT ',lambda x:x.get('tx')=='2',20))['digest']
 assert hd==cd and len(hd)==64
 aligned=wait_row(c,'J3_CUTOVER_NP_ALIGNED ',lambda x:x.get('tx')=='2',30)
 np=wait_row(c,'J3_NP_RECEIPT_TX ',lambda x:x.get('tx')=='2',20)
 assert int(fields(aligned)['frame'])>=head['activation']+1 and int(fields(np)['frame'])>=head['activation']+1
 ack=wait_row(h,'GP031_F5_ACK ',lambda x:x.get('tx')=='2',30)
 af=fields(ack);assert af['record']==head['record'] and af['root']==head['root'] and (int(af['ledger7']),int(af['ledger42']))==tuple(head['ledger'])
 assert not any(fields(x).get('tx')=='1' for x in rows(h,'J3_SERVER_TRANSFER '))
 client_ppm=wait_row(c,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')=='2',30)
 path=P(client_ppm.split(' file=',1)[1]);assert path.resolve().is_relative_to((c['root']/'Saved/ChatGPT/J2Viewport').resolve())
 data=path.read_bytes();assert data.startswith(b'P6\\n880 540\\n255\\n') and len(data)==15+880*540*3
 shutil.copy2(path,out/'client-recovered-TX2.ppm')
 client_cap=wait_row(c,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')=='2' and x.get('result')=='1',45)
 path=P(client_cap.split(' file=',1)[1]);assert path.resolve().is_relative_to((c['root']/'Saved/ChatGPT/GP031Showcase').resolve())
 shutil.copy2(path,out/'client-recovered-TX2.png')
 verdict['recoveredMP']=dict(release=release,firstCommon=common[0],transfer=transfer,presented=presented,installed=installed,authorityDigest=hd,clientDigest=cd,aligned=aligned,np=np,ack=ack,clientPPM=client_ppm,clientPNG=client_cap)
 for q in (h,c):
  a=wait(lambda:stopped(q),25,q['role']+' recovered grounded')
  assert a['active'] and abs(a['pos']['z']-116)<1
  motion=key(q,65,.55)
  assert motion['exit'] is None and motion['background'] and motion['samples'] and min(x['pos']['x'] for x in motion['samples'])<a['pos']['x']-15
  b=wait(lambda:stopped(q),15,q['role']+' stopped after recovered movement')
  assert b['pos']['x']<a['pos']['x']-15 and abs(b['pos']['z']-116)<1
  verdict['recoveredMP'][q['role']+'Movement']=motion
 faults()""")
s=rep(s," status='CP23_COLD_TERRAIN_REPLAY_PASS_SCOPED'"," status='CP28_COLD_RECOVERED_MP_PASS_SCOPED'")
s=rep(s,"'GP031_F5_START_DENIED' in l or 'J1_DENY '","'GP031_F5_START_DENIED' in l or 'GP031_F5_RESUME_DENIED' in l or 'GP031_F5_RESUME_POSE_DENIED' in l or 'J1_DENY '")
s=s.replace("'GP031_SHOWCASE_ASSET_MISSING' in l]","'GP031_SHOWCASE_ASSET_MISSING' in l or 'GP031_F5_RESUME_DENIED' in l or 'GP031_F5_RESUME_POSE_DENIED' in l]")
# Pin post-close journal and process failure, not merely a positive marker.
s=rep(s," (out/'runtime-result.json').write_text(json.dumps(result,indent=2))",""" if status=='CP28_COLD_RECOVERED_MP_PASS_SCOPED' and (not result['slotReleased'] or any(v['exit']!=0 or v['faults'] for v in result['roles'].values()) or not result['protectedSavesUnchanged'] or not result['inputsUnchanged']):
  status='FAIL_RUNTIME';reason='terminal process/input/role check';result.update(status=status,reason=reason)
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))""")
ast.parse(s)
if sys.argv[1]=='--prepare':
 (r/'resume-template.py').write_text(s)
 print('CP28_RESUME_TEMPLATE_READY',sha(r/'resume-template.py'),flush=True);sys.exit(0)
assert json.loads((r/'transaction.json').read_text())['state']=='RESTORED_SLOT_RELEASED'
assert json.loads((r/'transaction.json').read_text())['buildExit']==0
assert s==(r/'resume-template.py').read_text()
s=rep(s,'9b9b8ca46416d3cbd8bb8078f4bd0341c630f39f355fb215ee57e7c1ab0134b9',sha(r/'candidate-manifest.json'))
m=r/'resume-mp.py';assert not m.exists() or m.read_text()==s;m.write_text(s)
w=(old/'cold-256-transaction.py').read_text().replace('D:/PWGT/A23R01','D:/PWGT/A2CP28').replace('ColdMP','RecoveredMP').replace('20261207-A-CP23-F5-COLD-','20261207-A2-CP28-F5-RESUME-').replace('cold-256-mp.py','resume-mp.py').replace('cad498a65877134503364beecae7659ff830dce3','e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4').replace('CP23_COLD_TERRAIN_REPLAY_PASS_SCOPED','CP28_COLD_RECOVERED_MP_PASS_SCOPED')
w=rep(w,'sys.argv[1]=="256"','sys.argv[1] in ("128","256")')
for a,b in [('9b9b8ca46416d3cbd8bb8078f4bd0341c630f39f355fb215ee57e7c1ab0134b9',sha(r/'candidate-manifest.json')),('0f57ed9cc9c8e76015f9f9434a8e522ca6935e9b5528c7e6ec1028bead59a852',sha(r/'transaction.json')),('2f89dfbd8811f30d076342d149e7b5f7f4d80c9e17752569836197f76756fe53',sha(m)),('36e4fcff12f216eaa023e6b750852953d1f8cb21d661e721b6f7cbb5b95a8833',sha(r/'manifest.json'))]:
 w=rep(w,a,b)
ast.parse(w);q=r/'resume-runtime-transaction.py';assert not q.exists() or q.read_text()==w;q.write_text(w)
print('CP28_RUNTIME_READY',sha(m),sha(q),flush=True)
subprocess.run([sys.executable,'-B','-u',str(q),sys.argv[1]],check=True)
