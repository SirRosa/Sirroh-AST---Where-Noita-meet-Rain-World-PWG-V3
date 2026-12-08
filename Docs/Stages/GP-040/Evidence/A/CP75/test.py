import subprocess,sys
from pathlib import Path
p=Path(__file__).parent
n=subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl,KingdomTwoCrowns -ErrorAction SilentlyContinue).Count'],text=True).strip()
if n!='0':sys.exit('occupied slot: '+n)
with (p/'run-r01.log').open('wb') as out:
    x=subprocess.run([str(p/'run.cmd')],cwd=p,stdout=out,stderr=subprocess.STDOUT)
print('EXIT',x.returncode)
sys.exit(x.returncode)
