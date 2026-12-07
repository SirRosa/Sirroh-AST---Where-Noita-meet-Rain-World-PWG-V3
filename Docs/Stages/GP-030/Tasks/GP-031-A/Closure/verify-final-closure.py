from pathlib import Path
import hashlib,json,re
p=Path(__file__).parent
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def js(f):return json.loads(f.read_text(encoding='utf-8-sig'))
r=p/'FinalMP128'; f=r/'runtime-result.json'; a=js(f)
assert sha(f)=='53bd556047d817b430fc97493090dea80b16b17ab369cb218b4daa3870ed0a42'
assert a['status']=='CP28_INSTALLED_MP_ACCEPTANCE_PASS_SCOPED' and a['slotReleased'] and a['protectedSavesUnchanged'] and a['inputsUnchanged']
assert all(v['exit']==0 and not v['faults'] and not v['remainingReady'] and not v['saves'] and not v['persistence'] for v in a['roles'].values())
v=a['verdict']
b={k:z for k,z in a.items() if k!='verdict'}
b['verdict']={k:z for k,z in v.items() if k in ('profile','warm','domain','asyncTX1','clientAuthority')}
b['movement']={k:{'start':z['before']['pos'],'after':z['after']['pos'],'land':z['land']['pos'],'jumpHeight':max(t['pos']['z'] for t in z['jump']['samples'])-z['after']['pos']['z'],'moveBackground':z['move']['background'],'jumpBackground':z['jump']['background'],'landGrounded':z['land']['grounded']} for k,z in v['gameplay'].items()}
b['systemFaults']={}
for role in ('host','client'):
 lines=(r/(role+'-UE.log')).read_text(encoding='utf-8-sig',errors='replace').splitlines()
 warnings=[l for l in lines if 'SystemFault:' in l]
 b['systemFaults'][role]={'count':len(warnings),'examples':warnings[:5]}
b['artifactHashes']={x.name:{'bytes':x.stat().st_size,'sha256':sha(x)} for x in r.iterdir() if x.is_file() and x.name!='evidence-summary.json'}
project=Path('D:/PWG'); inputs=js(r/'physical-inputs.json')
assert len(inputs)==185 and all(sha(project/n)==h for n,h in inputs.items())
candidate=js(p/'candidate-manifest.json'); source=js(p/'main-source-map.json')
assert len(source)==len(candidate['inputs'])==142 and source.keys()==candidate['inputs'].keys()
for n,h in candidate['inputs'].items():
 z=(project/n).read_bytes();assert hashlib.sha256(z).hexdigest()==h and hashlib.sha1(b'blob '+str(len(z)).encode()+b'\0'+z).hexdigest()==source[n]
actual={x.relative_to(project).as_posix() for x in (project/'Plugins/AST_PWGv3/Source/AST_PWGv3').rglob('*') if x.is_file()}
assert actual|{'Plugins/AST_PWGv3/AST_PWGv3.uplugin'}==set(source)
assert all(sha(project/n)==v['sha256'] for n,v in candidate['outputs'].items())
assert sha(project/'Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/lib/Win64/box2d.lib')==candidate['box2dLibSHA256']
b['installedIdentity']={'sourceFiles':len(source),'inputFiles':len(inputs),'allMatch':True,'box2dLibSHA256':candidate['box2dLibSHA256'],'localSourceMapSHA256':sha(p/'main-source-map.json'),'candidateManifestSHA256':sha(p/'candidate-manifest.json'),'installedReceiptSHA256':sha(p/'FinalIntegration/receipt.json')}
(r/'evidence-summary.json').write_text(json.dumps(b,indent=2))
print('FINAL_SMOKE_VERIFIED',sha(f),len(source),len(inputs),sha(r/'evidence-summary.json'),flush=True)
# Licensed NeoStack dependency: only hash receipts and factual repair provenance,
# never copy vendor source, binary, credentials, or configuration into Git.
n=project/'Plugins/NeoStackAI'
q=Path('D:/0 Sirro/Reports/GP-031-NEOSTACK/R01')
reports=q.parent
exp=js(q/'export-fix.json');tx=js(q/'transaction.json')
verify=js(q/'r03-verification.json')
descriptor=sha(n/'NeoStackAI.uplugin')
archived={k:{'originalSHA256':h,'activeSourceAbsent':not (n/k).exists()} for k,h in tx['archived'].items()}
source_expected=js(q/'source-post-r03.json')
# Exact existing post-repair files; no vendor source content is published.
diff=[]
for k,h in source_expected.items():
 f=n/'Source'/k
 now=sha(f) if f.is_file() else None
 if now!=h:diff.append({'path':k,'expected':h,'actual':now})
deps={'box2d':{'version':'3.2.0','librarySHA256':candidate['box2dLibSHA256']},'licensedNeoStack':{'descriptorSHA256':descriptor,'recordedDescriptorSHA256':tx.get('descriptor_sha256'),'descriptorMatchesRecorded':descriptor==tx.get('descriptor_sha256'),'exportFix':exp,'exportMatches':sha(n/exp['path'])==exp['post_sha256'],'archivedPaths':archived,'sourceManifestCount':len(source_expected),'sourceManifestSHA256':sha(q/'source-post-r03.json'),'sourceMismatches':diff,'R03EvidenceSHA256':sha(q/'r03-verification.json'),'R03AbiBuildExit':verify.get('abi_build_exit'),'R03MissingCoreExports':verify.get('missing_original_core_exports'),'R03UnresolvedImports':verify.get('unresolved_plugin_imports'),'currentCoreDLLSHA256':sha(n/'Binaries/Win64/UnrealEditor-NeoStackAI.dll'),'integratedFreshGraphExit':(reports/'Integrated32-FreshGraph-20261206-190958/exit.txt').read_text().strip(),'integratedFreshGraphLogSHA256':sha(reports/'Integrated32-FreshGraph-20261206-190958/build.log'),'localReportRoot':str(reports),'publishVendorContent':False}}
(p/'dependency-provenance.json').write_text(json.dumps(deps,indent=2))
print('DEPENDENCIES',json.dumps({'box2d':deps['box2d'],'neostack':{k:v for k,v in deps['licensedNeoStack'].items() if k not in ('archivedPaths','exportFix')}}),flush=True)
