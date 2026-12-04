from pathlib import Path
import json,hashlib,copy,shutil,datetime
r=Path(r'D:\PWGT\P3PACE01');b=Path(r'D:\PWGT\P3NP13101')
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def dump(n,obj):
 p=r/n;assert not p.exists();p.write_bytes((json.dumps(obj,indent=2)+'\n').encode())
assert sha(b/'stage-manifest.json')=='8bd52c96e62ab7aa4e283cead6ded4521e85e70a122fa6185e6c9f14a87cfc99'
assert sha(r/'stage-proof.json')=='e1d877f2d892aaeb4d9a55f6092c8c8477cec8e7b5e03751c8b51dec69f72eed'
m=json.loads((b/'stage-manifest.json').read_bytes());p=json.loads((r/'stage-proof.json').read_bytes())
rb=json.loads((b/'rollback-template.json').read_bytes())
assert sha(b/'rollback-template.json')=='4263b5458e519bf9a676f9cd3064277ba95a03e8b9813f8b830cfce053176dfb'
assert sha(b/'launch-phase-pins.json')=='02f91332678c1b3ac3a65cccfcc08d1951e4b65b5d46544c4021c0aa754a603a'
assert sha(r/'test-pacing.cpp')=='0518d6cb45ec4d23a71eb3b7d9e6ada0c70bdc27f5df1fc5f9f010cc6df24383'
assert sha(r/'pacing-test.exe')=='9340421030a3353be99b4f8499a048e60a45981705152ec3080c54ccd93d65de'
inputs=p['inputs'];base={k:sha(x) for k,x in [(f.relative_to(b/'Stage').as_posix(),f) for f in (b/'Stage').rglob('*') if f.is_file()]}
assert len(base)==111 and all(base[k]==m['inputs'][k] for k in base)
assert {f.relative_to(r/'Stage').as_posix():sha(f) for f in (r/'Stage').rglob('*') if f.is_file()}==inputs
assert len(inputs)==112 and sum(inputs.get(k)==h for k,h in base.items())==107
asset=m['runtimeAsset'];a=asset['path'];src=Path(asset['source']);dst=r/'RuntimeAsset'/a
assert src.stat().st_size==5843 and sha(src)==asset['sha256']
dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst);assert sha(dst)==asset['sha256']
assert not (r/'launch-phase-pins.json').exists();shutil.copy2(b/'launch-phase-pins.json',r/'launch-phase-pins.json')
assert sha(r/'launch-phase-pins.json')==sha(b/'launch-phase-pins.json')
for x in json.loads((r/'launch-phase-pins.json').read_bytes()):
 if x['path'] in inputs:assert x['candidate']['sha256']==inputs[x['path']]
allinputs={**inputs,a:asset['sha256']}
rows={x['path']:x for x in rb['files']};assert len(rows)==112 and set(rows)==set(m['inputs'])
new=set(inputs)-set(base);assert len(new)==1
for x in rb['files']:
 n=x['path'];x['source']=str(r/('RuntimeAsset' if n==a else 'Stage')/n);x['afterSHA256']=allinputs[n]
for n in new:rb['files'].append(dict(path=n,source=str(r/'Stage'/n),before='ABSENT',beforeSHA256=None,afterSHA256=inputs[n]))
assert len(rb['files'])==113 and sum(x['before']!='ABSENT' for x in rb['files'])==18
for x in rb['files']:assert sha(Path(x['source']))==x['afterSHA256']
dump('rollback-template.json',rb)
dump('candidate-manifest.json',dict(schema='GP020-NP131-PACING-STAGE-v1',status='STAGE_READY_OFFLINE_SCOPED',baseManifestSHA256=sha(b/'stage-manifest.json'),baseTraceDecision='f75e8e5668afc63ff4e90b1a4ec4b40056cada1e',stageRoot=str(r/'Stage'),nativeInputs=112,runtimeInputs=1,inputs=allinputs,changes=p['changes'],patch=p['patch'],runtimeAsset={**asset,'source':str(dst)},mapSHA256=m['mapSHA256'],launchPhasePinsSHA256=sha(r/'launch-phase-pins.json'),rollbackTemplateSHA256=sha(r/'rollback-template.json'),stageProofSHA256=sha(r/'stage-proof.json'),offlineTest=dict(sourceSHA256=sha(r/'test-pacing.cpp'),exeSHA256=sha(r/'pacing-test.exe'),tool='MSVC x64 C++20 standalone',session=30516,exit=0,assertions=74),buildExit=None,outputs={},historicalCP46OutputsNotAdmitted=True,box2dVersion='3.2.0',traceClientOnly=['-PWGv3NP131BoundaryTrace','-PWGv3J3PhaseTrace'],runtimeStatus='NOT_RUN',checkedAt=datetime.datetime.now().astimezone().isoformat()))
print('STAGE',r/'Stage','native',len(inputs),'overlay',len(allinputs),'MANIFEST',sha(r/'candidate-manifest.json'),'ROLLBACK',sha(r/'rollback-template.json'),'PHASE',sha(r/'launch-phase-pins.json'))
