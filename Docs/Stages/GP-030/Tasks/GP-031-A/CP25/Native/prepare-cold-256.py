from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
v=json.loads((r/'ColdMP128/verified-cold.json').read_text())
assert v['engine']=='PASS_SCOPED_COLD_TERRAIN' and v['journalUnchanged']
a=r/'cold-mp.py';b=r/'cold-runtime-transaction.py'
s=a.read_text()
old=" assert {f.name:sha(f) for f in journal.iterdir()}==journalBefore=={f.name:sha(f) for f in original.iterdir()}"
new=""" # The lock inode is deliberately deny-sharing until host exit.
 assert {f.name for f in journal.iterdir()}==set(journalBefore)
 assert {f.name:sha(f) for f in journal.iterdir() if f.name!='.writer.lock'}=={k:v for k,v in journalBefore.items() if k!='.writer.lock'}
 assert {f.name:sha(f) for f in original.iterdir()}==journalBefore"""
assert s.count(old)==1;s=s.replace(old,new)
old=" (out/'runtime-result.json').write_text(json.dumps(result,indent=2))"
new=""" if result['slotReleased']:
  result['journalUnchangedAfterExit']={k:x['sha256'] for k,x in result['journalAfter'].items()}==journalBefore=={f.name:sha(f) for f in original.iterdir()}
  if not result['journalUnchangedAfterExit']:
   status='FAIL_RUNTIME';reason='journal bytes changed';result.update(status=status,reason=reason)
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))"""
assert s.count(old)==1;s=s.replace(old,new)
ast.parse(s);(r/'cold-256-mp.py').write_text(s)
w=b.read_text();assert w.count(sha(a))==1;w=w.replace(sha(a),sha(r/'cold-256-mp.py')).replace('cold-mp.py','cold-256-mp.py')
assert w.count('assert len(sys.argv)==2 and sys.argv[1] in ("128","256")')==1
w=w.replace('assert len(sys.argv)==2 and sys.argv[1] in ("128","256")','assert len(sys.argv)==2 and sys.argv[1]=="256"')
ast.parse(w);(r/'cold-256-transaction.py').write_text(w)
print('COLD256_READY',sha(r/'cold-256-mp.py'),sha(r/'cold-256-transaction.py'))
