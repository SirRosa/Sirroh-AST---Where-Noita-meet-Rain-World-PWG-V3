"""Generate a separate Tester05 showcase harness from exact accepted CP11 donor.
No game launch. Tester supplies NEW package, exact candidate commit and qualified
manifest SHA. Never write into D:/PWG or into the original test package.
"""
import argparse, ast, hashlib, pathlib, re
P=pathlib.Path
ap=argparse.ArgumentParser()
ap.add_argument('package')
ap.add_argument('commit')
ap.add_argument('manifest_sha')
ap.add_argument('run_tag')
ap.add_argument('--donor',default='D:/PWGT/T05A11R01/scaled-mp.py')
a=ap.parse_args()
package=P(a.package).resolve()
assert package.drive.upper()=='D:' and package.is_relative_to(P('D:/PWGT').resolve())
assert package!=P('D:/PWGT/T05A11R01').resolve()
assert re.fullmatch('[a-f0-9]{40}',a.commit) and re.fullmatch('[a-f0-9]{64}',a.manifest_sha)
assert re.fullmatch('[A-Za-z0-9_-]{8,48}',a.run_tag)
donor=P(a.donor).read_bytes()
assert hashlib.sha256(donor).hexdigest()=='077bb4e64f50d0ed6e2b9e98130d0b9d6ffd4ae282c6444302f6931e56248b7d','donor drift'
s=donor.decode('utf-8-sig').replace('\r\n','\n')
def edit(old,new):
 global s
 assert s.count(old)==1, ('unexpected donor anchor',old)
 s=s.replace(old,new)
edit("package=P('D:/PWGT/T05A11R01')","package=P("+repr(package.as_posix())+")")
edit("378337ab13f2f49de8ebf0bebd5ecbe95c786790db5a0966501e03bd96fc8565",a.manifest_sha)
edit("927190edc630f9e3571314dcf451c4923876844c",a.commit)
edit("20261206-T05-CP11-SCALED-",a.run_tag+"-SHOWCASE-")
edit("'-PWGv3J1WorldId=17'","'-PWGv3J1WorldId=41'")
edit("'-PWGv3GP031SupportAudit','-PWGv3GP031Metrics',","'-PWGv3GP031Style','-PWGv3GP031Showcase',")
edit("assert not any(a.startswith('-PWGv3J3AttachedPilot') or a.startswith('-PWGv3GP031Style') for a in args)","assert '-PWGv3GP031Style' in args and '-PWGv3GP031Showcase' in args\n assert not any(a.startswith(('-PWGv3J3AttachedPilot','-PWGv3GP031Metrics','-PWGv3GP031SupportAudit','-PWGv3INTTerrainCatchPilot','-PWGv3GP031F5Root=')) for a in args)")
edit("if role=='host':args+=['-PWGv3D2Pilot','-PWGv3INTTerrainCatchPilot']","if role=='host':args+=['-PWGv3D2Pilot']")
edit("witness(h,r'INT_TERRAIN_CATCH_AUTHORED world=17 bottom_cm=0 top_cm=10 upper_top_cm=30 half_gap_cm=120')","assert all('GP031_SHOWCASE_PRESENTATION_FAILED' not in native(q) for q in (h,c))")
edit(" support=wait(lambda:next((l for l in rows(h,'J3_SUPPORT_BEFORE ') if 'resolved=1' in l),None),15,'prior native support')\n after=wait(lambda:next((l for l in rows(h,'J2_SUPPORT_AFTER ') if all(k+'=1' in l for k in ('old_lease_rejected','old_feature_rejected','native_key_retired','no_stale_ground','current_controls','next_revision')) and 'tx=2 ' in l),None),35,'actual replaced support')\n verdict['mutation']={'accepted':removal,'supportBefore':support,'supportAfter':after}"," verdict['mutation']={'accepted':removal}")
edit(" verdict['asyncTX1']={q['role']:async_witness(q,1) for q in (h,c)}",''' verdict['asyncTX1']={q['role']:async_witness(q,1) for q in (h,c)}
 def showcase_witness(q,tx):
  marker=wait_row(q,'GP031_SHOWCASE_CAPTURE ',lambda x:x.get('tx')==str(tx) and x.get('role')==q['role'],35)
  decor=wait_row(q,'GP031_SHOWCASE_DECOR ',lambda x:x.get('tx')==str(tx),10)
  a=fields(marker);d=fields(decor)
  assert d['epoch']==a['epoch'] and d['collision']=='0'
  expected=(206,24,6,5,2) if tx==1 else (181,22,6,5,2)
  assert tuple(int(d[k]) for k in ('grass','root','stone','fungi','fire'))==expected,(tx,d)
  path=P(marker.split(' file=',1)[1]);folder=q['root']/'Saved/ChatGPT/GP031Showcase'
  assert path.resolve().is_relative_to(folder.resolve()) and path.suffix=='.ppm'
  raw=path.read_bytes();header=b'P6\\n880 540\\n255\\n'
  assert raw.startswith(header) and len(raw)==len(header)+880*540*3
  dst=out/(q['role']+'-SHOWCASE-TX'+str(tx)+'.ppm');assert not dst.exists()
  shutil.copy2(path,dst);assert sha(dst)==sha(path)
  assert 'GP031_SHOWCASE_PRESENTATION_FAILED' not in native(q)
  return dict(capture=a,decor=d,archive=str(dst),sha256=sha(dst))
 verdict['showcaseTX1']={q['role']:showcase_witness(q,1) for q in (h,c)}''')
edit(" verdict['asyncTX2']={q['role']:async_witness(q,2) for q in (h,c)}"," verdict['asyncTX2']={q['role']:async_witness(q,2) for q in (h,c)}")
# Explicitly check canonical floor: at seam the lower rock top is -570 cm,
# actual capsule center is top+86. Existing retained client top stays +30.
edit("abs(hs['pos']['z']-96)<2","abs(hs['pos']['z']+484)<3")
edit(" # only 20cm; client remained on original floor. No collision bypass."," # about 600cm into authored cave; client remains on original surface.")
edit(" verdict['catchLanding']=wait(catch_landing,8,'real retained lower floor')"," verdict['catchLanding']=wait(catch_landing,15,'real canonical underground floor')\n verdict['showcaseTX2']={q['role']:showcase_witness(q,2) for q in (h,c)}")
edit(" verdict['supportAudit']={q['role']:rows(q,'GP031_SUPPORT_'+q['role'].upper()+' ') for q in (h,c)}\n assert all(verdict['supportAudit'].values()),'missing actual support audit'",''' beforeH=wait(lambda:stopped(h),5,'underground stationary host')
 verdict['undergroundMove']=key(h,0x44,.35)
 afterH=wait(lambda:stopped(h),5,'underground settled host')
 assert afterH['pos']['x']>beforeH['pos']['x']+5 and afterH['pos']['z']<-450,('underground traversal',beforeH,afterH)
 verdict['undergroundPosition']=afterH
 verdict['visualTiming']={q['role']:rows(q,'GP031_SHOWCASE_REUSE ')+rows(q,'GP031_SHOWCASE_DECOR ')+rows(q,'GP031_SHOWCASE_CAPTURE ') for q in (h,c)}
 assert all(verdict['visualTiming'].values())
 faults()''')
edit("CP11_SCALED_MP_GAMEPLAY_PASS_SCOPED","GP031_SHOWCASE_MP_MECHANICAL_PASS_VISUAL_REVIEW_PENDING")
edit("result['visual']='native J2 actual viewport witness per TX1/TX2; review PPM separately'","result['visual']='native J2 exact gate + separate actual async showcase PPMs; user visual review pending'")
s=s.replace("qualified CP11 binary-only","qualified GP031 showcase binary-only").replace("CP11 ordinary scaled matched MP","GP031 showcase matched MP")
ast.parse(s)
package.mkdir(parents=True,exist_ok=True)
dst=package/'showcase-mp.py'
with dst.open('x',encoding='utf-8',newline='\n') as f:f.write(s)
print('GENERATED_OFFLINE_ONLY',dst,hashlib.sha256(dst.read_bytes()).hexdigest())
