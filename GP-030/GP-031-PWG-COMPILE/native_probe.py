from pathlib import Path
import subprocess,hashlib,json,re,sys,datetime
root=Path("D:/0 Sirro/Reports/GP-031-PWG-COMPILE")
project=Path("D:/PWG")
build=project/"Plugins/AST_PWGv3/Intermediate/Build/Win64/x64/UnrealEditor/Development/AST_PWGv3"
engine=Path("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Source")
toolchain=Path("D:/Sirro/Programy/VS/VC/Tools/MSVC/14.44.35207/bin/Hostx64/x64/cl.exe")
vcvars=Path("D:/Sirro/Programy/VS/VC/Auxiliary/Build/vcvars64.bat")
rsp=build/"J3D8ComposedCompileProbe.cpp.obj.rsp"
assert rsp.is_file() and engine.is_dir() and toolchain.is_file() and vcvars.is_file()
for f in json.loads((root/"manifest.json").read_text()):
    assert hashlib.sha256((project/f["path"]).read_bytes()).hexdigest()==f["post_sha256"], f["path"]
check=subprocess.check_output(["powershell","-NoProfile","-Command","Get-CimInstance Win32_Process | Where-Object Name -Match '^(dotnet|cl|link|Unreal.*|MSBuild|Uba.*)\\.exe$' | Select-Object -ExpandProperty Name"],text=True).strip()
assert not check,check
dest=root/"Native-Probe"
dest.mkdir(exist_ok=False)
text=rsp.read_text(encoding="utf-8-sig")
# Keep actual UBT includes, PCH and compiler options; redirect only generated outputs.
rules=[
(r'(?im)^/Fo"[^"]+"',f'/Fo"{dest.as_posix()}/J3D8ComposedCompileProbe.obj"'),
(r'(?im)^/experimental:log "[^"]+"',f'/experimental:log "{dest.as_posix()}/J3D8ComposedCompileProbe.sarif"'),
(r'(?im)^/sourceDependencies "[^"]+"',f'/sourceDependencies "{dest.as_posix()}/J3D8ComposedCompileProbe.dep.json"'),
]
for pat,val in rules:
    text,n=re.subn(pat,lambda m:val,text);assert n==1,(pat,n)
text,n=re.subn(r'(?im)^/Fd\s*"[^"]+"',lambda m:f'/Fd"{dest.as_posix()}/compiler.pdb"',text)
assert n<=1
shared=(build/"AST_PWGv3.Shared.rsp").read_text(encoding="utf-8-sig")
assert not re.search(r'(?im)^/(Fo|Fd|Fa|Fr|sourceDependencies|experimental:log|Yc)(?:\s|")',shared),"Shared rsp contains output"
assert not re.search(r'(?im)^/Yc',text)
local=dest/"native.rsp";local.write_text(text,encoding="utf-8")
bat=dest/"compile.cmd"
bat.write_text('@echo off\ncall "'+str(vcvars)+'" >nul\nif errorlevel 1 exit /b 1\ncd /d "'+str(engine)+'"\n"'+str(toolchain)+'" @"'+str(local)+'"\nexit /b %errorlevel%\n',encoding="ascii")
log=dest/"compile.log"
print("NATIVE_TU_BEGIN "+datetime.datetime.now().isoformat(),flush=True)
with log.open("wb") as fd:
    proc=subprocess.run(["cmd.exe","/d","/c",str(bat)],stdout=fd,stderr=subprocess.STDOUT)
obj=dest/"J3D8ComposedCompileProbe.obj"
result={"exit_code":proc.returncode,"object":str(obj),"object_exists":obj.exists(),"object_sha256":hashlib.sha256(obj.read_bytes()).hexdigest() if obj.exists() else None,"log_sha256":hashlib.sha256(log.read_bytes()).hexdigest(),"original_rsp_sha256":hashlib.sha256(rsp.read_bytes()).hexdigest(),"local_rsp_sha256":hashlib.sha256(local.read_bytes()).hexdigest(),"end":datetime.datetime.now().isoformat(),"compiler":str(toolchain)}
(dest/"result.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
print(json.dumps(result,indent=2),flush=True)
print(log.read_text(encoding="utf-8",errors="replace")[-14000:],flush=True)
sys.exit(proc.returncode if proc.returncode else (0 if obj.exists() else 2))
