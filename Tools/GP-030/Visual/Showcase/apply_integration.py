import pathlib, json, hashlib, sys
root=pathlib.Path(sys.argv[1]).resolve(); assert root.drive.upper()=='D:'
assert root != pathlib.Path('D:/PWG').resolve(), 'isolated staging only'
changes=json.loads(pathlib.Path(__file__).with_name('integration.json').read_text(encoding='utf-8'))
prepared=[]
for item in changes:
 p=root/item['path']; raw=p.read_bytes(); gitblob=hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest(); s=raw.decode('utf-8'); crlf='\r\n' in s; s=s.replace('\r\n','\n')
 for old,new in item['replacements']:
  assert s.count(old)==1, f'anchor mismatch: {p} {old[:80]}'; s=s.replace(old,new)
 post=(s.replace('\n','\r\n') if crlf else s).encode('utf-8'); prepared.append((p,raw,post)); print('PREIMAGE',p,gitblob,hashlib.sha256(raw).hexdigest(),'POSTIMAGE',hashlib.sha256(post).hexdigest())
if '--apply' in sys.argv:
 for p,raw,post in prepared:
  backup=p.with_name(p.name+'.gp031v.preimage'); assert not backup.exists(), backup
 for p,raw,post in prepared:
  p.with_name(p.name+'.gp031v.preimage').write_bytes(raw); p.write_bytes(post)
 print('APPLIED_TO_ISOLATED_CANDIDATE')
else: print('PREFLIGHT_ONLY')
