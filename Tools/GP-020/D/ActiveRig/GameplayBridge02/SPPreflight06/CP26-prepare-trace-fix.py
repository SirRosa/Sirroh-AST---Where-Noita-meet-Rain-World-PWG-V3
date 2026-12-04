from pathlib import Path
import ast,hashlib,json,difflib,subprocess,tempfile,shutil
r=Path(r'D:\PWGT\RIG-REAL-RECOVERY-13');previous=Path(r'D:\PWGT\RIG-SP-WRITER-11')
def sha(b):return hashlib.sha256(b).hexdigest()
raw=(previous/'transaction-rig.py').read_bytes()
assert sha(raw)=='746501d14e17c5985f618e2d6a8f0354f83cd5ee012b5bd72882adacd115ed1e'
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine')
source=engine/'Source/Runtime/Core/Private/ProfilingDebugging/TraceAuxiliary.cpp'
core=engine/'Binaries/Win64/UnrealEditor-Core.dll'
b=source.read_bytes()
assert sha(b)=='2b22138854ce293b9ada5065da500f17b814cbfc1a5b9ece09701a5de337501a'
text=b.decode('utf-8-sig')
assert text.count('if (!(FParse::Param(CommandLine, TEXT("notraceserver")) || FParse::Param(CommandLine, TEXT("buildmachine"))))')==1
assert 'return LaunchTraceServerCommand(ELaunchTraceServerCommand::Fork, true);' in text
b=core.read_bytes()
assert sha(b)=='699c363afb106fef627df463f93c861fd4d618b22a2be9a9161efa680e66d4ca'
assert b.count('notraceserver'.encode('utf-16le'))==1
version=json.loads((engine/'Build/Build.version').read_text(encoding='utf-8-sig'))
assert (version['MajorVersion'],version['MinorVersion'],version['PatchVersion'],version['Changelist'])==(5,8,1,56057345)
base=raw.decode();s=base
def rep(a,b):
 global s
 assert s.count(a)==1,a
 s=s.replace(a,b,1)
rep("r=pathlib.Path(r'D:\\PWGT\\RIG-SP-WRITER-11')","r=pathlib.Path(r'D:\\PWGT\\RIG-REAL-RECOVERY-13')")
rep("run='20261204-RIG-SP11-'","run='20261204-RIG-SP13-'")
# Bind the actual installed binary that contains the verified switch, before any project writes.
rep("assert not (r/'transaction.json').exists()","""assert not (r/'transaction.json').exists()
assert sha(pathlib.Path(r'D:\\0 Sirro\\UE 5.8.1\\UE_5.8\\Engine\\Binaries\\Win64\\UnrealEditor-Core.dll'))=='699c363afb106fef627df463f93c861fd4d618b22a2be9a9161efa680e66d4ca','ENGINE_CORE_PIN_MISMATCH'
assert sha(pathlib.Path(r'D:\\PWGT\\RIG-SP-WRITER-11\\recovery-receipt.json'))=='f9897d47c98bc5b469fe0e457ea11b88729f357e816c15c315966b9bac7e8a9b','CP25_RECOVERY_PIN_MISMATCH'""")
rep("  args.append(arg)\n assert all('{' not in a and '}' not in a for a in args)","""  args.append(arg)
 # UE 5.8.1 CL56057345 TraceAuxiliary.cpp:2363-2370. Suppress automatic
 # UTS start, not tracing generally. No process allowlist or census change.
 assert not any(a.lower()=='-notraceserver' for a in args),'DUPLICATE_NOTRACESERVER'
 args.append('-notraceserver')
 assert all('{' not in a and '}' not in a for a in args)""")
out=r/'transaction-rig.py';compile(s,str(out),'exec');out.open('xb').write(s.encode())
patch=''.join(difflib.unified_diff(base.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/CP24-runtime-only.py',tofile='b/CP24-runtime-only.py'))
patchfile=r/'CP24-notraceserver.patch';patchfile.open('xb').write(patch.encode())
# Actual reversible source patch check in a disposable local-only directory.
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/'CP24-runtime-only.py';f.write_bytes(raw)
 git=shutil.which('git');assert git
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(patchfile)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==out.read_bytes()
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(patchfile)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
# Exact AST invariants, not a new physics classifier.
a=ast.parse(base);z=ast.parse(s)
old={n.name:ast.dump(n,include_attributes=False) for n in ast.walk(a) if isinstance(n,ast.FunctionDef)}
new={n.name:ast.dump(n,include_attributes=False) for n in ast.walk(z) if isinstance(n,ast.FunctionDef)}
assert set(old)==set(new) and {k for k in old if old[k]!=new[k]}=={'runtime_once'}
# Verify all nested guards including process ownership, writer, and rollback unchanged.
for k in old:
 if k!='runtime_once':assert old[k]==new[k],k
assert s.count('ue=subprocess.Popen(args,cwd=str(p)')==1 and s.count('u.PostMessageW(hwnd,0x100,0x78')==1
assert s.count('global_deadline=started+220')==1 and s.count('s=wait(c_ready,150)')==1
assert s.count("args.append('-notraceserver')")==1
assert 'Build.bat' not in s
# Replay only argv assembly from actual AST, with fake fresh substitutions, no live transaction.
def argv(tree):
 fn=next(n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name=='runtime_once')
 nodes=[];active=False
 for n in fn.body:
  if isinstance(n,ast.Assign) and isinstance(n.targets[0],ast.Name) and n.targets[0].id=='args':active=True
  if active:
   if isinstance(n,ast.Assert) and 'pathlib.Path(args[0])' in ast.unparse(n):break
   nodes.append(n)
 manifest=json.loads((Path(r'D:\PWGT\RIG-SP-PREFLIGHT-06')/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
 replacements={'{ROLE_ROOT}':'D:/fictional/role','{FRESH_RUN_ID}':'OFFLINE-13','{FRESH_NONCE}':'offline','{NEW_SOURCE_COMMIT}':'d7749b86a3e9bf8fa67813da8ccf562a968206d0','{NEW_DLL_SHA256}':'9bfea6038d9118f7ea153ac44d91323d9daf436631392e1579248e8b26bdcb79'}
 ns={'manifest':manifest,'substitutions':replacements}
 exec(compile(ast.Module(body=nodes,type_ignores=[]),'<argv-only>','exec'),ns)
 return ns['args']
assert argv(z)==argv(a)+['-notraceserver']
proof={'status':'OFFLINE_SOURCE_AND_PATCH_PASS','nativeRuntime':'NOT_RUN','baseSHA256':sha(raw),'launcherSHA256':sha(out.read_bytes()),'launcherBytes':out.stat().st_size,'patchSHA256':sha(patch.encode()),'patchBytes':patchfile.stat().st_size,'engine':{'version':'5.8.1','changelist':56057345,'sourceSHA256':sha(source.read_bytes()),'coreSHA256':sha(core.read_bytes()),'switch':'-notraceserver','wideStringCount':1,'sourceLines':'2363-2370,2794-2805,2967-2970'},'verification':['exact source and installed binary pin','real git apply/reverse byte equality','all functions except runtime_once identical AST','argv assembly actual AST: exactly one extra flag','one Popen/F9 and 150/220 preserved'],'command':r'python -B -X utf8 -u D:\PWGT\RIG-REAL-RECOVERY-13\transaction-rig.py --authorized-once'}
(r/'proof.json').write_text(json.dumps(proof,indent=2),encoding='utf-8')
print(json.dumps(proof),flush=True)
