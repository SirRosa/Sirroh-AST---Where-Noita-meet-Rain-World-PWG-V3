from pathlib import Path
import re, json, collections, hashlib
root=Path(__file__).parent.parent
names=('GP040_VAULT11_SELECT','GP040_VAULTRUN_GAIT_AUDIT','GP040_VAULTRUN_OFFER_DENY','GP040_VAULT11_INGRESS_DENY','GP040_VAULT_GRAPH','GP040_VAULT11_INGRESS','GP040_VERTICAL_SELECT','GP040_VERTICAL_SUCCESS_START','GP040_VAULT11_MOTOR')
pattern=re.compile(r'\b('+'|'.join(names)+r')\s+')
field=re.compile(r'(\w+)=([^\s]+)')
records=[]
for folder in sorted(root.glob('CP*-*')):
 if not re.search('VAULT|GAIT|VERTICAL',folder.name):continue
 result=folder/'runtime-result.json'
 if not result.is_file():continue
 j=json.loads(result.read_text(encoding='utf-8-sig'))
 p=folder/'host-UE.log'
 if not p.is_file():continue
 data=p.read_bytes()
 if hashlib.sha256(data).hexdigest()!=j.get('roles',{}).get('host',{}).get('logSHA256'):continue
 rows=collections.defaultdict(list)
 for l in data.decode('utf-8-sig',errors='replace').splitlines():
  if 'Command Line:' in l:continue
  m=pattern.search(l)
  if not m:continue
  f=dict(field.findall(l[m.end():]))
  key=(m[1],f.get('type','?'),f.get('asset','?'),f.get('reason','?'),f.get('status','?'),f.get('probe','?'),f.get('valid','?'))
  a=rows[key]
  if not a:a.extend([0,l,l])
  a[0]+=1;a[2]=l
 if rows:
  record=dict(folder=folder.name,status=j.get('status'),commit=j.get('commit'),logSHA256=hashlib.sha256(data).hexdigest(),groups=[dict(marker=k[0],type=k[1],asset=k[2],reason=k[3],status=k[4],probe=k[5],valid=k[6],count=v[0],first=v[1],last=v[2]) for k,v in rows.items()])
  records.append(record)
path=Path(__file__).parent/'retained-ground-selectors.json';assert not path.exists()
path.write_text(json.dumps(records,indent=2,ensure_ascii=True),encoding='utf-8')
for r in records:
 print(r['folder'],r['status'],[(v['marker'],v['type'],v['asset'],v['reason'],v['count']) for v in r['groups']])
print('GROUND_SELECTOR_HISTORY',len(records),hashlib.sha256(path.read_bytes()).hexdigest())
