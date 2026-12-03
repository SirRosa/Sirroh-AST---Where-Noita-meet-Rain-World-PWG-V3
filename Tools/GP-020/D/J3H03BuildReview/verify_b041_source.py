# CP118 read-only historical B041 source and UHT evidence.
import hashlib,json
from pathlib import Path
A=Path(r'D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-020\20261202-TESTER02-CP105Prep')
sha=lambda b:hashlib.sha256(b).hexdigest()
blob=lambda b:hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
mraw=(A/'cp105-review.json').read_bytes();assert blob(mraw)=='7a5af847762faad77d2b5ac12fb2bda79322c840'
m=json.loads(mraw);pins={x['path']:x['blob'] for x in m['files']}
assert m['candidateSource']=='2643baa7c19a470693897587b06e9df663c76054' and len(pins)==83 and json.loads((A/'source-pins.json').read_bytes())==pins
for root in ('Stage','Retained'):
 for p,b in pins.items():assert blob((A/root/p).read_bytes())==b,p
recraw=(A/'receipt.json').read_bytes();assert sha(recraw)=='3e0de07c74ee7a1f2fb6e8b207d712586813254dd7a34393c8a3acbe9883da74'
rec=json.loads(recraw);candidate=(A/'candidate.json').read_bytes();assert sha(candidate)==rec['manifest']
log=(A/'build.log').read_bytes();assert sha(log)=='bfd1f5ec46daa8f4f91d471237a279cec17af7f95f89bd095750d223781d839d' and b'Result: Succeeded' in log
u=A/'Retained/Plugins/AST_PWGv3/Intermediate/Build/Win64/UnrealEditor/Inc/AST_PWGv3/UHT'
for name,h in rec['uht_files'].items():assert sha((u/name).read_bytes())==h
for sym,files in rec['uht_symbols'].items():
 for name in files:assert sym in (u/name).read_text(encoding='utf-8-sig')
ub=(A/'Retained/Intermediate/Build/Win64/AST_V1_18Editor/AST_V1_18Editor.uhtmanifest').read_bytes();assert sha(ub)=='c3e71d222099d43a622b050970e133d7ff530c3e7a576dfb7b20694a11cd477c'
mod=A/'Retained/Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules'
md=mod.read_bytes();assert sha(md)=='6fb0ebfe9e93f1872544c462bc0c91665d9dd617ac5618421756818f637b1685' and json.loads(md)['BuildId']=='55116800'
print('CP118_SOURCE '+json.dumps(dict(source=m['candidateSource'],manifest=blob(mraw),stage=len(pins),retained=len(pins),candidateManifest=sha(candidate),receipt=sha(recraw),uhtFiles=rec['uht_files'],uhtSymbols=rec['uht_symbols'],uhtManifest=sha(ub),moduleMetadata=sha(md),buildId=json.loads(md)['BuildId'],successLog=True)))
