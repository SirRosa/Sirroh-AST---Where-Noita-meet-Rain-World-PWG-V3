from pathlib import Path
import json
p=Path(r'D:/0 Sirro/Reports/GP-040-A')
s=(p/'cp22-mp.py').read_text(encoding='utf-8')
for a,b in [('CP22-source.txt','CP23-source.txt'),('CP22-post.json','CP23-post.json'),('cp22-build.log','cp23-build.log'),('CP22-VISUAL-R01','CP23-VISUAL-R02'),('CP22_MONTAGE_MP_PASS_SCOPED','CP23_MONTAGE_MP_PASS_SCOPED')]:
 s=s.replace(a,b)
a=s.index(" verdict['hangCaptures']={}")
b=s.index(" for role in (h,c):\n  actual=rows",a)
s=s[:a]+" verdict['hangCaptures']={'status':'NOT_RUN: PowerShell policy rejected R01 capture; no bypass'}\n"+s[b:]
a=s.index('  assert parsed and all(int(x[\'instance\'])>=0')
b=s.index('\n',s.index("  assert not refused",a))
checks=s[a:b]
s=s[:a]+'''  verdict.setdefault('visualFailures',[])
  if not (parsed and all(int(x['instance'])>=0 for x in parsed) and len({x['clip'] for x in parsed})>=2 and any(x['phase']=='1' for x in parsed) and not refused):
   verdict['visualFailures'].append(role['role'])
'''.rstrip()+s[b:]
marker="status='CP23_MONTAGE_MP_PASS_SCOPED'"
if marker not in s:
 print('status marker candidates:',[x for x in s.splitlines() if 'CP23_MONTAGE_MP_PASS_SCOPED' in x]); raise RuntimeError('status')
s=s.replace(marker,"assert not verdict.get('visualFailures'),('montage validation failed',verdict.get('visualFailures'))\n "+marker)
compile(s,'cp23-mp.py','exec')
(p/'cp23-mp.py').write_text(s,encoding='utf-8')
j=json.loads((p/'CP22-post.json').read_text())
j['Private/Physics2D/GP020D32/Runtime32.inl']='03d6c7ab96c707fb5269b426f47a0f3fb28c0cee'
(p/'CP23-post.json').write_text(json.dumps(j,indent=2))
(p/'CP23-source.txt').write_text('1cd4fedd42cc47f181db0a954943266d68f27eef')
print('CP23 wrapper prepared')
