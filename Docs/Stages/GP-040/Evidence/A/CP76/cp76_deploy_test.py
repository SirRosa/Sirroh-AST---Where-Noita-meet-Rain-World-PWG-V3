from pathlib import Path
import hashlib,json,subprocess,sys
r=Path(r'D:/0 Sirro/Reports/GP-040-A');s=r/'CP76-staged';p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
def slot():return subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl,KingdomTwoCrowns -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0'
pre=json.loads((s/'pre.json').read_text());post=json.loads((s/'post.json').read_text())
assert pre.keys()==post.keys()
assert all(blob((p/f).read_bytes())==v for f,v in pre.items())
changed=[f for f in pre if pre[f]!=post[f]]
assert len(changed)==7
assert all(blob((s/f).read_bytes())==post[f] for f in changed)
assert slot(),'occupied slot'
backup=r/'CP76-preimages';backup.mkdir(exist_ok=True)
for f in changed:
    dst=backup/f;dst.parent.mkdir(parents=True,exist_ok=True)
    if not dst.exists():dst.write_bytes((p/f).read_bytes())
    assert blob(dst.read_bytes())==pre[f]
assert slot(),'occupied slot after backup'
done=[]
try:
    for f in changed:
        done.append(f);(p/f).write_bytes((s/f).read_bytes())
    assert all(blob((p/f).read_bytes())==v for f,v in post.items())
except BaseException:
    for f in done:(p/f).write_bytes((backup/f).read_bytes())
    raise
(r/'CP76-live-post.json').write_text(json.dumps(post,indent=2))
print('LIVE exact',changed,flush=True)
assert slot(),'occupied after deployment'
with (s/'test-r01.log').open('xb') as f:
    x=subprocess.run([str(s/'run.cmd')],cwd=s,stdout=f,stderr=subprocess.STDOUT)
print('TEST_EXIT',x.returncode,flush=True)
sys.exit(x.returncode)
