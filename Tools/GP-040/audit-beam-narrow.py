from pathlib import Path
import json,hashlib,collections
base=Path(r'D:/PWG/Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2')
idx=json.loads((base/'export-index-private.json').read_text(encoding='utf-8-sig'))['rows']
project=Path(r'D:/PWG')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP477')
names=('beamactor','narrowpassageactor','bpc_parkoursystem','bp_ast_balancebeam','bp_ast_narrowpassage')
rows=[]
for row in idx:
 if not any(n in row['asset_path'].lower() for n in names):continue
 f=base/row['private_export'];raw=f.read_bytes();assert hashlib.sha256(raw).hexdigest()==row['export_sha256']
 asset=project/row['package_file'];actual=hashlib.sha256(asset.read_bytes()).hexdigest()
 j=json.loads(raw.decode('utf-8-sig'));g=j.get('graph',{});nodes=g.get('Nodes',[]);edges=g.get('Connections',[])
 names_=collections.Counter(n['GraphName'] for n in nodes)
 print(row['asset_path'],'pinned',actual==row['sha256_after'],'nodes',len(nodes),'graphs',[(k,v) for k,v in names_.items() if any(s in k.lower() for s in ('beam','narrow','balance','passage')) or 'bpc_parkour' not in row['asset_path'].lower()])
 wanted=set(k for k in names_ if any(s in k.lower() for s in ('beam','narrow','balance','passage')) or 'bpc_parkour' not in row['asset_path'].lower())
 by={n['NodeGuid']:n for n in nodes}
 details=[]
 for n in nodes:
  if n['GraphName'] not in wanted:continue
  links=[(by.get(e['FromNodeGuid'],{}).get('NodeName'),e['FromPinName'],e['ToPinName']) for e in edges if e['ToNodeGuid']==n['NodeGuid']]
  details.append(dict(graph=n['GraphName'],guid=n['NodeGuid'],node=n['NodeName'],literals=n.get('LiteralValues'),inputs=links))
 rows.append(dict(asset=row['asset_path'],file=row['package_file'],assetSHA256=actual,exportSHA256=row['export_sha256'],unchanged=actual==row['sha256_after'],graphs=dict(names_),details=details))
(o/'beam-narrow-graph-audit.json').write_text(json.dumps(rows,indent=2,ensure_ascii=True))
print('report',len(rows))
