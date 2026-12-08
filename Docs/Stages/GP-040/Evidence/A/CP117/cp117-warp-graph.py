import json,pathlib,hashlib
p=pathlib.Path(r'D:/PWG/Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/exports/32599a603cc2fd7fcba7.json')
raw=p.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0cbc8b955bc51680b59fe1cc9485c90ea9e6edcb5ad9c18e79b66ad560c3b91b'
g=json.loads(raw.decode('utf-8-sig'))['graph']
names=[n for n in sorted({n['GraphName'] for n in g['Nodes']}) if 'Warp' in n or 'Traversal Action' in n]
for name in names:
 ns=[n for n in g['Nodes'] if n['GraphName']==name]
 ids={n['NodeGuid'] for n in ns}
 print('GRAPH',name,len(ns))
 for n in ns:
  print(n['NodeGuid'][:8],n['NodeName'],json.dumps(n['LiteralValues'],ensure_ascii=True))
 print('EDGES')
 for e in g['Connections']:
  if e['FromNodeGuid'] in ids and e['ToNodeGuid'] in ids:
   print(e['FromNodeGuid'][:8],e['FromPinName'],'->',e['ToNodeGuid'][:8],e['ToPinName'])
