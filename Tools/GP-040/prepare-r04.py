from pathlib import Path
import re,json,hashlib
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP475')
s=(o/'NativeVaultRunR03Live.py').read_text().replace("+'-R03'","+'-R04'")
a="    matches=pattern.findall(tail)"
b="""    # A shared live log can end mid-write. Accept only newline-terminated
    # records with every required numeric field; ignore partial/cold rows.
    complete=tail.rsplit('\\n',1)[0] if '\\n' in tail else ''
    matches=[]
    for line in pattern.findall(complete):
     v=fields(line)
     if all(key in v for key in ('seed_frame','x','z','vx','vz')) and v.get('cold')=='0':
      matches.append(line)"""
assert s.count(a)==1
s=s.replace(a,b)
dest=o/'NativeVaultRunR04Live.py';dest.write_text(s,encoding='utf-8');compile(s,str(dest),'exec')
# Exercise the exact parser on archived real AP log, including a partial write.
pattern=re.compile(r'GP020D32_COMMIT player_id=257 role=2 [^\r\n]*resim=0 [^\r\n]*')
fields=lambda l:dict(re.findall(r'(\w+)=([^\s]+)',l))
def parse(tail):
 local={'tail':tail,'pattern':pattern,'fields':fields}
 exec(b.strip().replace('\n    ','\n'),local,local)
 return local['matches']
log=(o.parent/'CP474-NP9-GAIT-AUDIT-128-R01/client-UE.log').read_text(errors='replace')
n=0;last=0;eligible=[]
for l in log.splitlines(True):
 if 'GP020D32_COMMIT player_id=257 role=2 ' not in l or 'resim=0 ' not in l:continue
 got=parse(l)
 if not got:continue
 n+=1;v=fields(got[-1]);assert not parse(l.rstrip('\n\r'))
 x,z,vx,vz=map(float,(v['x'],v['z'],v['vx'],v['vz']))
 if abs(z-116)<.05 and abs(vz)<1 and abs(vx-375)<4 and 282<=40-x<=299:eligible.append((v['seed_frame'],x,vx))
assert n>100 and eligible
print('PARSE PASS',n,'complete rows, same number of partial rows rejected, eligible',eligible)
print('R04 ready',hashlib.sha1(b'blob '+str(len(dest.read_bytes())).encode()+b'\0'+dest.read_bytes()).hexdigest())
