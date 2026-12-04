from pathlib import Path, PurePosixPath
import hashlib,json,shutil,stat,subprocess,datetime,copy
r=Path(r'D:\PWGT\P3NP13101')
b=Path(r'D:\PWGT\RIG-CP45-SP-ADMISSION-NATIVE-31')
patch=Path(r'D:\PWGT\GP020-NP131-RESUME-01\NP131-boundary-trace.patch')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3PlanarMode.cpp'
asset='Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset'
old='2a9bf19fbc125f0988694c2b4ee64d1743f9a3d5e3f738c961289ab59b269e78'
new='8afa0c614f2702daf7ad1cd778ce76d843929b3d1c6cf3880503c184e2c57129'
ph='13f51307b59ca1312af89088736ae1d024e13be09b6d530d894f29c3183a0f38'
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def pin(p):
 x=p.read_bytes()
 return dict(bytes=len(x),sha256=hashlib.sha256(x).hexdigest(),gitBlob=hashlib.sha1(b'blob '+str(len(x)).encode()+b'\0'+x).hexdigest())
def safe(p):
 assert not p.is_symlink() and not (p.exists() and p.stat().st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT),str(p)
def verify_rel(n):
 q=PurePosixPath(n)
 assert not q.is_absolute() and '..' not in q.parts and ':' not in n and '\\' not in n,n
def inv(root):
 out={}
 safe(root)
 for p in root.rglob('*'):
  safe(p)
  if p.is_file():out[p.relative_to(root).as_posix()]=sha(p)
 return out
def dump(p,v):
 assert not p.exists(),str(p)
 p.write_bytes((json.dumps(v,indent=2,ensure_ascii=True)+'\n').encode())
def cp(src,dst,h):
 safe(src);assert src.is_file() and sha(src)==h,str(src)
 assert not dst.exists();dst.parent.mkdir(parents=True,exist_ok=True)
 shutil.copy2(src,dst);assert sha(dst)==h,str(dst)
safe(r);safe(b);assert {p.name for p in r.iterdir()}=={'prepare-stage.py'}
basePins={'candidate-manifest.json':'e7108dfe99b765863e0572beebd7500bc094302389c823ce5f4ecea5dc555654','rollback-manifest.json':'cae57a3263e6ff2631328c70d5f3d65e886e0f6ca5a56041e66bdce7974a4989','launch-phase-pins.json':'02f91332678c1b3ac3a65cccfcc08d1951e4b65b5d46544c4021c0aa754a603a','compose-proof.json':'423a352b4dfd01203d5035a9b986083c9099bc07b7998c841ecfb7f969c08657'}
for n,h in basePins.items():assert sha(b/n)==h,n
m=json.loads((b/'candidate-manifest.json').read_bytes());rb=json.loads((b/'rollback-manifest.json').read_bytes());phase=json.loads((b/'launch-phase-pins.json').read_bytes())
assert m['buildExit']==0 and len(m['inputs'])==112 and len(m['outputs'])==6
inputs=m['inputs'];srcs={k:v for k,v in inputs.items() if k!=asset}
assert len(srcs)==111 and inv(b/'Stage')==srcs and srcs[rel]==old
assert len({k.casefold() for k in inputs})==112
rows={x['path']:x for x in rb['files']};assert len(rb['files'])==len(rows)==112 and set(rows)==set(inputs)
assert all(x['afterSHA256']==inputs[k] for k,x in rows.items())
assert len(rb['protected'])==20 and len(rb['trees'])==12 and len(rb['saves'])==2
assert len(phase)==7 and rel not in [x['path'] for x in phase]
for x in phase:
 if x['path'] in srcs:assert srcs[x['path']]==x['candidate']['sha256']
assert all((x['before']=='ABSENT')==(x['beforeSHA256'] is None) for x in rows.values())
assert sum(x['before']!='ABSENT' for x in rows.values())==18
# Verify retained rollback preimages without reading the active project.
for n,x in rows.items():
 verify_rel(n)
 if x['before']!='ABSENT':
  assert sha(b/'Preimage'/n)==x['beforeSHA256'],n
assert pin(patch)==dict(bytes=6678,sha256=ph,gitBlob='83647c1aa42445b14e6f5420a44c486c2df58fdd')
# Only complete source Stage, separate single runtime asset and metadata, not project clone.
assert shutil.disk_usage(r).free>20*1024**3
for n,h in srcs.items():cp(b/'Stage'/n,r/'Stage'/n,h)
cp(b/'Stage'/rel,r/'DeltaPreimage'/rel,old)
cp(patch,r/'NP131-boundary-trace.patch',ph)
for n in ('candidate-manifest.json','rollback-manifest.json','compose-proof.json'):cp(b/n,r/'Baseline'/n,basePins[n])
cp(b/'launch-phase-pins.json',r/'launch-phase-pins.json',basePins['launch-phase-pins.json'])
asset_source=Path(rows[asset]['source'])
assert rows[asset]['before']=='ABSENT' and inputs[asset]==m['runtimeAssetSHA256']=='54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5'
assert asset_source.stat().st_size==5843
cp(asset_source,r/'RuntimeAsset'/asset,inputs[asset])
assert inv(r/'Stage')==srcs
# Actual apply / reverse / reapply within the owned complete Stage only.
def apply(opts):
 p=subprocess.run(['git','-c','core.autocrlf=false','apply','--whitespace=nowarn',*opts,str(r/'NP131-boundary-trace.patch')],cwd=r/'Stage',capture_output=True,text=True,timeout=10)
 assert p.returncode==0,(opts,p.stdout,p.stderr)
apply(['--check']);apply([])
post=dict(srcs);post[rel]=new
assert inv(r/'Stage')==post
apply(['--reverse','--check']);apply(['--reverse']);assert inv(r/'Stage')==srcs
apply(['--check']);apply([]);assert inv(r/'Stage')==post
assert pin(r/'DeltaPreimage'/rel)==dict(bytes=66691,sha256=old,gitBlob='2b66c1445d1275bb4e236bdec038844f45276aad')
assert pin(r/'Stage'/rel)==dict(bytes=71120,sha256=new,gitBlob='9caf606717ad240f26677ff6840056b32c842aa8')
# Template for fresh Tester transaction, not an actual backup receipt.
template=copy.deepcopy(rb)
for x in template['files']:
 n=x['path']
 x['source']=str(r/('RuntimeAsset' if n==asset else 'Stage')/n)
 if n==rel:x['afterSHA256']=new
 assert sha(Path(x['source']))==x['afterSHA256']
origrows=rb['files']
assert all({k:v for k,v in x.items() if k not in ('source','afterSHA256')}=={k:v for k,v in y.items() if k not in ('source','afterSHA256')} for x,y in zip(template['files'],origrows))
assert [x['path'] for x,y in zip(template['files'],origrows) if x['afterSHA256']!=y['afterSHA256']]==[rel]
assert all(template[k]==rb[k] for k in rb if k!='files')
dump(r/'rollback-template.json',template)
manifest=dict(schema='GP020-NP131-STAGE-v1',status='STAGE_READY_BUILD_NOT_RUN',sourceIdentity='07c988c9c3d107cc622d10dae0e52396ca4e35fe',decision='09e9843ea87da5be93258a49170ac3fe0ae29752',baseRoot=str(b),baseManifestSHA256=basePins['candidate-manifest.json'],baseMetadataSHA256=basePins,stageRoot=str(r/'Stage'),inputs={**post,asset:inputs[asset]},nativeInputs=111,runtimeInputs=1,changedSource=rel,delta=dict(preimage=pin(r/'DeltaPreimage'/rel),postimage=pin(r/'Stage'/rel),patch=pin(r/'NP131-boundary-trace.patch')),runtimeAsset=dict(path=asset,source=str(r/'RuntimeAsset'/asset),sha256=inputs[asset],bytes=5843,before='ABSENT'),mapSHA256=m['mapSHA256'],launchPhasePinsSHA256=sha(r/'launch-phase-pins.json'),rollbackTemplateSHA256=sha(r/'rollback-template.json'),buildExit=None,outputs={},historicalCP46Outputs=m['outputs'],historicalOutputsNotAdmitted=True,box2dVersion='3.2.0',traceClientOnly=['-PWGv3NP131BoundaryTrace','-PWGv3J3PhaseTrace','-trace=default,NetworkPrediction,bookmark,log','-tracefile=D:/PWGT/T04NP13101/client.utrace','-notraceserver'],runtimeStatus='NOT_RUN')
dump(r/'stage-manifest.json',manifest)
assert inv(b/'Stage')==srcs
for n,h in basePins.items():assert sha(b/n)==h
assert sha(asset_source)==inputs[asset] and sha(patch)==ph
assert (r/'launch-phase-pins.json').read_bytes()==(b/'launch-phase-pins.json').read_bytes()
assert inv(r/'Stage')==post and len(post)==111 and sum(post[n]!=srcs[n] for n in srcs)==1
proof=dict(status='STAGE_READY_BUILD_NOT_RUN',stage=str(r/'Stage'),stageFiles=111,unchanged=110,changed=[rel],runtimeAssetBytes=5843,stageBytes=sum((r/'Stage'/n).stat().st_size for n in post),preimage=manifest['delta']['preimage'],postimage=manifest['delta']['postimage'],patch=manifest['delta']['patch'],applyCheck=True,applyExact=True,reverseExact=True,reapplyExact=True,phasePins=7,phasePinsExact=True,baselinePreimages=18,baselineAbsent=94,protected=20,rollbackTrees=12,saves=2,baseUnchanged=True,build='NOT_RUN',runtime='NOT_RUN',manifestSHA256=sha(r/'stage-manifest.json'),rollbackTemplateSHA256=sha(r/'rollback-template.json'),launchPhasePinsSHA256=sha(r/'launch-phase-pins.json'),prepareSHA256=sha(r/'prepare-stage.py'),checkedAt=datetime.datetime.now().astimezone().isoformat())
dump(r/'stage-proof.json',proof)
print(json.dumps(proof),flush=True)
