from pathlib import Path
import json,time,subprocess,sys
r=Path(__file__).parent
assert not (r/'RecoveredMP256').exists() and not (r/'RecoveredMP256-transaction').exists()
assert 'CP28_WAL_UNCHANGED 256' in (r/'test.stdout.log').read_text()
deadline=time.monotonic()+720
while time.monotonic()<deadline:
 try:t=json.loads((r/'transaction.json').read_text())
 except (FileNotFoundError,json.JSONDecodeError):time.sleep(1);continue
 if t['state']=='STOP_ROLLBACK_PENDING':raise RuntimeError('rollback pending; no runtime')
 if t['state']=='RESTORED_SLOT_RELEASED':
  assert t['buildExit']==0 and t['failure'] is None and t['processes']==0
  m=json.loads((r/'candidate-manifest.json').read_text())
  assert m['sourceIdentity']=='e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4' and m['buildExit']==0
  print('CP28_BUILD_RESTORED',t['time'],flush=True)
  subprocess.run([sys.executable,'-B','-u',str(r/'prepare-resume.py'),'256'],check=True)
  sys.exit(0)
 time.sleep(1)
raise RuntimeError('build terminal receipt absent; no runtime')
