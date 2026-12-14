import sys,subprocess
from pathlib import Path
sys.path.insert(0,"D:/PWG/Tools/GP-050")
import StepCourseConflictWitness as W
import StepCourseMP as M
e=M.SP.E;p=M.SP.PROJECT;r=Path("D:/PWG/Saved/ChatGPT/PWGv3/GP-010/test-only/GP-010-B/roles/client/1");owned={123:r}
args=["dotnet.exe","../../Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll","-Mode=ValidatePlatforms","-OutputSDKs","-AllPlatforms","-project="+str(p),"-log="+str(r/"Saved/Logs/AutoSDKInfo.txt"),"-verbose","-timestamps"]
row={"Name":"dotnet.exe","ProcessId":789,"ParentProcessId":456,"ExecutablePath":str(e/"Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe"),"CommandLine":subprocess.list2cmdline(args)}
anc=[{"Name":"cmd.exe","ProcessId":456,"ParentProcessId":123},{"Name":"UnrealEditor.exe","ProcessId":123,"ParentProcessId":1}]
assert W.sdk_query(row,anc,owned,p,e)["owner"]==123
for bad in (dict(row,Name="MSBuild.exe"),dict(row,ExecutablePath="C:/dotnet.exe"),dict(row,CommandLine=subprocess.list2cmdline(args+["-NoBuild"])),dict(row,CommandLine=subprocess.list2cmdline([a.replace("ValidatePlatforms","Build") for a in args])),dict(row,CommandLine=subprocess.list2cmdline([a.replace("AutoSDKInfo.txt","other.txt") for a in args])),dict(row,CommandLine=subprocess.list2cmdline([a.replace(str(p),"D:/other.uproject") for a in args]))):
    assert W.sdk_query(bad,anc,owned,p,e) is None
assert W.sdk_query(row,anc,{},p,e) is None
assert W.sdk_query(row,anc[:1],owned,p,e) is None
assert W.sdk_query(row,[dict(anc[0],Name="powershell.exe"),anc[1]],owned,p,e) is None
print("10/10 exact owned validation classification cases PASS")
print(M.SP.blob(M.P/"Tools/GP-050/StepCourseMP.py"),M.SP.blob(M.P/"Tools/GP-050/StepCourseConflictWitness.py"))
