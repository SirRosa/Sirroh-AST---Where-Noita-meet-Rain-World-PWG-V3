from pathlib import Path
import hashlib,runpy,json
O=Path(__file__).parent
G=O/'mp1708-release-gate.py'
for old,new in (('A2-initial-B-128.py','A2-initial-B-gated-128.py'),('A2-negative-128.py','A2-negative-gated-128.py'),('I1-passage-128.py','I1-passage-gated-128.py')):
 s=(O/old).read_text(encoding='utf-8-sig')
 def rep(a,b):
  global s
  assert s.count(a)==1,(old,a[:100],s.count(a));s=s.replace(a,b)
 rep("guard();assert census()==0,'UE/BUILD slot not free'","""# Explicit scheduler reservation extends through completed rollback, not just
# the presence/absence of a game process. Prove before writing run roots.
import runpy
slot=runpy.run_path(str(P(__file__).parent/'mp1708-release-gate.py'))
releaseProof=slot['require_release']()
guard();assert census()==0,'UE/BUILD slot not free'""")
 rep("(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))","""(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))
(out/'MP-1708-release.json').write_text(json.dumps(releaseProof,indent=2))""")
 rep(" with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)",""" # Re-read complete immutable rollback and ensure only our exact already
 # launched UE process is present immediately before each native launch.
 proof=slot['require_release']([q['proc'].pid for q in roles])
 assert proof['evidenceSHA256']==releaseProof['evidenceSHA256'],'rollback proof changed'
 (out/(role+'-launch-release.json')).write_text(json.dumps(proof,indent=2))
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)""")
 out=O/new;compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
 print(new,hashlib.sha256(out.read_bytes()).hexdigest())
print('gate',hashlib.sha256(G.read_bytes()).hexdigest())
