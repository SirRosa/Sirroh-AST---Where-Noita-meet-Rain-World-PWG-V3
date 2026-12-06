from pathlib import Path
import subprocess as S,os,hashlib,json
p=Path(__file__).parent; repo=p/'repo'; work=p/'portable/tests'; src=p/'portable/src/Public'; c='bf10a58d6f46d29aacc0c3a5230df46edd2e25b9'
def show(n):return S.check_output(['git','-C',str(repo),'show',c+':'+n])
deps=json.loads(show('Tools/GP-030/F5/GP031-dependencies.json'))
changes=[]
for n,v in deps.items():
 b=(src/n).read_bytes(); h=hashlib.sha256(b).hexdigest()
 if h!=v['sha256']:changes.append(n)
assert changes==['WorldField/JointFixtureA.h'],changes
print('B dependency delta:',changes,flush=True)
(work/'F5TestsCP03.cpp').write_bytes(show('Tools/GP-030/F5/Tests.cpp'))
batch=work/'f5-cp03.cmd'
batch.write_text(r'''@echo off
cd /d "%~dp0"
set TEMP=%CD%\temp
set TMP=%TEMP%
call "D:\Sirro\Programy\VS\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++20 /EHsc /O2 /DNOMINMAX /I"..\src\Public" F5TestsCP03.cpp /Fo:F5TestsCP03.obj /Fe:F5TestsCP03.exe /link Psapi.lib
exit /b %errorlevel%
''')
r=S.run(['cmd','/c',str(batch)],cwd=work,stdout=S.PIPE,stderr=S.STDOUT);(work/'f5-cp03-compile.log').write_bytes(r.stdout);print(r.stdout.decode(errors='replace'),flush=True);assert r.returncode==0
for profile in ['scaled128','scaled256']:
 d=work/('f5-cp03-smoke-'+profile);d.mkdir(exist_ok=False)
 r=S.run([str(work/'F5TestsCP03.exe'),'deterministic',str(d)],env=dict(os.environ,F5_PROFILE=profile,TEMP=str(work/'temp'),TMP=str(work/'temp')),stdout=S.PIPE,stderr=S.STDOUT,timeout=60)
 (work/('f5-cp03-'+profile+'.log')).write_bytes(r.stdout)
 print(profile,r.returncode,r.stdout.decode(errors='replace'),flush=True);assert r.returncode==0
print('CP03 F5 changed-dependency smoke PASS',flush=True)
