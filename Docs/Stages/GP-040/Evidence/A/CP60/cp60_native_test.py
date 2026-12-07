from pathlib import Path
import subprocess,hashlib,sys,json
r=Path(r'D:/0 Sirro/Reports/GP-040-A');p=Path(r'D:/PWG')
assert (r/'cp60-build-exit.txt').read_text().strip()=='0'
assert subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,KingdomTwoCrowns,cl -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0','slot'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def pins():return {x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}
saved=pins(); assert saved=={'Saved/SaveGames/PWGv2_asd.sav':'e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68','Saved/SaveGames/SirrohCharacter.sav':'7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513'}
log=r/'cp60-hang-native.log';assert not log.exists()
args=[r'D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe',str(p/'AST_V1_18.uproject'),'-NoAnalytics','-NoLiveCoding','-ini:Engine:[HTTP]:bEnableHttp=False','-DisablePlugins=LudusAI','-nullrhi','-unattended','-nosound','-ExecCmds=Automation RunTests PWGv3.GP040.HangChooser','-TestExit=Automation Test Queue Empty','-abslog='+str(log)]
pr=subprocess.Popen(args,cwd=p)
print('NATIVE_TEST_PID',pr.pid,flush=True)
code=pr.wait();assert pins()==saved,'protected saves changed'
s=log.read_text(encoding='utf-8-sig',errors='replace')
success='Test Completed. Result={Success} Name={HangChooser}' in s
result=dict(exit=code,actualTestSuccess=success,protectedSavesUnchanged=True,logSHA256=sha(log))
(r/'CP60-hang-result.json').write_text(json.dumps(result,indent=2))
print(result,flush=True);sys.exit(0 if code==0 and success else 1)