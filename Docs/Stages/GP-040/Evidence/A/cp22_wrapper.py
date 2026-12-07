from pathlib import Path
p=Path(r'D:/0 Sirro/Reports/GP-040-A')
s=(p/'cp21-mp.py').read_text(encoding='utf-8')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:100],s.count(a))
 s=s.replace(a,b)
s=s.replace('CP21-source.txt','CP22-source.txt').replace('CP21-post.json','CP22-post.json').replace('cp21-build.log','cp22-build.log').replace('20261207-GP040-CP21-MOTOR-R03','20261207-GP040-CP22-VISUAL-R01').replace('CP21-MOTOR-R03','CP22-VISUAL-R01').replace('CP21_MOTOR_MP_PASS_SCOPED','CP22_MONTAGE_MP_PASS_SCOPED')
rep("'-PWGv3GP040CatchMotor','-PWGv3GP040CatchFixture'","'-PWGv3GP040CatchMotor','-PWGv3GP040CatchPresentation','-PWGv3GP040CatchFixture'")
rep('for attempt in range(3):','for attempt in range(1):')
rep("assert sum(fields(x).get('phase')=='1' for x in verdict['holdMotor'])>=3",'''assert sum(fields(x).get('phase')=='1' for x in verdict['holdMotor'])>=3
 # Read actual per-role montage receipts and capture only verified visible game windows.
 verdict['visualRows']={}
 verdict['hangCaptures']={}
 for role in (h,c):
  try:
   path=out/(role['role']+'-HANG.png')
   result=subprocess.run(['powershell','-NoProfile','-NonInteractive','-File',str(package/'cp22_capture.ps1'),str(int(window(role))),str(role['proc'].pid),str(path)],capture_output=True,text=True,timeout=12)
   verdict['hangCaptures'][role['role']]=dict(exit=result.returncode,output=result.stdout,stderr=result.stderr,sha256=sha(path) if path.exists() else None)
  except Exception as e:
   verdict['hangCaptures'][role['role']]=dict(error=str(e))
  log('HANG_CAPTURE',role=role['role'],**verdict['hangCaptures'][role['role']])
 for role in (h,c):
  actual=rows(role,'GP040_CATCH_VISUAL ')
  refused=rows(role,'GP040_CATCH_VISUAL_REFUSED ')
  verdict['visualRows'][role['role']]=dict(actual=actual,refused=refused)
  log('MONTAGE_ROWS',role=role['role'],actual=actual[-12:],refused=refused[-12:])
  parsed=[fields(x) for x in actual]
  assert parsed and all(int(x['instance'])>=0 for x in parsed),('no actual native montage',role['role'],refused[-6:])
  assert len({x['clip'] for x in parsed})>=2,('no advancing native montage',role['role'],parsed)
  assert any(x['phase']=='1' for x in parsed),('no attached montage receipt',role['role'],parsed)
  assert not refused,('montage refused',role['role'],refused[-6:])''')
rep("result['visual']='actual bilateral TX1 viewport receipts; no aesthetic assessment'","result['visual']='actual bilateral montage receipts plus verified window capture when available; inspect pixels separately; no IK or AnimBP state acceptance'")
compile(s,'cp22-mp.py','exec')
(p/'cp22-mp.py').write_text(s,encoding='utf-8')
(p/'CP22-source.txt').write_text('01578ce1221f30ab3b6d6e428adfa595da6707b5')
print('CP22 wrapper prepared')
