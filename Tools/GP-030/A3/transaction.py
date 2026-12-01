from pathlib import Path
import hashlib,json,os,shutil,stat,subprocess,sys,time,traceback
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
E=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8")
R=Path(__file__).parent
B=R/"Baseline"; RET=R/"Retained"
PL=Path("Plugins/AST_PWGv3")
ASSET=PL/"Content/GP030A3"
CFILE=P/"Saved/ChatGPT/PWGv3/GP-020/20261130-GP020C-01/candidate-05.json"
SFILE=P/"Saved/ChatGPT/PWGv3/GP-010/20261130-GP020A-K05/GP-010-F/production-before.json"
DIRS=[PL/"Binaries",PL/"Intermediate",Path("Binaries/Win64")]
META=P/"Intermediate/Build"
def safe(p):
    for q in (p,*p.parents):
        if q.exists():
            assert not q.lstat().st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT,str(q)
def sha(p):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda:f.read(1024*1024),b""):h.update(chunk)
    return h.hexdigest()
def blob(b):return hashlib.sha1(("blob "+str(len(b))+"\0").encode()+b).hexdigest()
def dump(p,v):p.write_text(json.dumps(v,indent=2,sort_keys=True),encoding="utf-8")
def tree(p):
    safe(p)
    out={}
    if p.exists():
        for f in p.rglob("*"):
            safe(f)
            if f.is_file():out[f.relative_to(p).as_posix()]=sha(f)
    return out
def meta():
    return {f.relative_to(P).as_posix():sha(f) for f in META.rglob("*") if f.is_file() and f.suffix.lower() not in (".obj",".pch",".lib",".pdb",".dll",".exe",".ipdb",".iobj",".exp") and f.stat().st_size<20*1024*1024}
def idle():
    tasks=subprocess.check_output(["tasklist","/FO","CSV"],text=True).lower()
    assert not any('"'+n+'"' in tasks for n in ("unrealeditor.exe","unrealeditor-cmd.exe","unrealbuildtool.exe","shadercompileworker.exe","livecodingconsole.exe","cl.exe","msbuild.exe","dotnet.exe")),"competing UE/build process"
def protected():
    out={}
    for rel in ["Config","Saved/SaveGames","Plugins/AST_PWGv3/Source","Plugins/AST_PWGv3/Content"]:
        for k,v in tree(P/rel).items():
            if k.startswith("AST_PWGv3/Public/WorldField/") or k.startswith("AST_PWGv3/Private/WorldField/") or k.startswith("GP030A3/"):continue
            out[rel+"/"+k]=v
    for rel in ["AST_V1_18.uproject","Plugins/AST_PWGv3/AST_PWGv3.uplugin"]:
        out[rel]=sha(P/rel)
    return out
def cp(p,q):
    safe(p);safe(q);q.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,q);assert sha(p)==sha(q)
def prepare(payload):
    idle();safe(R);safe(P);safe(E)
    version=json.loads((E/"Engine/Build/Build.version").read_text())
    assert (version["MajorVersion"],version["MinorVersion"],version["PatchVersion"],version["Changelist"])==(5,8,1,56057345)
    C=json.loads(CFILE.read_text());assert len(C)==66 and sha(CFILE)=="9cd1494b916674f5cb55fdf8bd95db4d7a6d7d625cd8f90eceb07fa919c5b761"
    assert all(sha(P/k)==v for k,v in C.items()),"C preimage drift"
    assert not B.exists() and not RET.exists() and not (P/ASSET).exists()
    for k,item in payload["files"].items():
        assert not (P/k).exists(),k
        assert blob(item["text"].encode("utf-8"))==item["sha"],k
    assert not (P/PL/"Source/AST_PWGv3/Public/WorldField").exists()
    assert not (P/PL/"Source/AST_PWGv3/Private/WorldField").exists()
    saves=json.loads(SFILE.read_text())
    actual={str(x.relative_to(P)):sha(x) for x in (P/"Saved/SaveGames").rglob("*") if x.is_file()}
    assert actual=={s["path"]:s["sha256"].lower() for s in saves} and len(actual)==3
    base={"C":C,"protected":protected(),"dirs":{},"meta":meta(),"pin":{k:x["sha"] for k,x in payload["files"].items()},"source":payload["commit"],"engine":version}
    B.mkdir()
    for rel in DIRS:
        base["dirs"][rel.as_posix()]=tree(P/rel)
        shutil.copytree(P/rel,B/rel,copy_function=shutil.copy2)
        assert tree(B/rel)==base["dirs"][rel.as_posix()]
    for k in base["meta"]:cp(P/k,B/k)
    dump(R/"baseline.json",base)
    print("PREFLIGHT C66 SAVES3 PROTECTED",len(base["protected"]),"BACKUP_VERIFIED",flush=True)
    return base
def stage(payload):
    idle()
    (R/"transaction.started").write_text("restore required")
    for k,item in payload["files"].items():
        p=P/k;safe(p);assert not p.exists()
        p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(item["text"].encode("utf-8"))
        assert blob(p.read_bytes())==item["sha"]
    print("STAGE",len(payload["files"]),"EXACT_BLOBS",flush=True)
def run(name,args):
    idle()
    dump(R/(name+"-args.json"),[str(x) for x in args])
    with (R/(name+".log")).open("wb") as f:
        q=subprocess.Popen([str(x) for x in args],cwd=P,stdout=f,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
        dump(R/(name+"-pid.json"),{"pid":q.pid,"started":time.time()})
        print(name,"PID",q.pid,flush=True)
        code=q.wait()
    print(name,"EXIT",code,flush=True)
    return code
def restore(m):
    idle();safe(P);safe(R);assert not RET.exists()
    assert protected()==m["protected"],"protected drift before restore"
    for k,v in m["pin"].items():
        p=P/k
        if p.exists():assert blob(p.read_bytes())==v,"source drift "+k
    for k,v in m["dirs"].items():assert tree(B/k)==v
    assert all(sha(B/k)==v for k,v in m["meta"].items())
    RET.mkdir()
    for k in m["pin"]:
        p=P/k
        if p.exists():cp(p,RET/k);p.unlink()
    for rel in [PL/"Source/AST_PWGv3/Public/WorldField",PL/"Source/AST_PWGv3/Private/WorldField"]:
        if (P/rel).exists():
            assert not list((P/rel).iterdir());(P/rel).rmdir()
    if (P/ASSET).exists():
        assert all(f.is_file() and f.name=="M_TerrainA3.uasset" for f in (P/ASSET).iterdir()),"unexpected asset"
        dst=RET/ASSET;dst.parent.mkdir(parents=True,exist_ok=True);shutil.move(P/ASSET,dst)
    for k,v in m["dirs"].items():
        dst=RET/k;dst.parent.mkdir(parents=True,exist_ok=True);shutil.move(P/k,dst)
        shutil.copytree(B/k,P/k,copy_function=shutil.copy2)
        assert tree(P/k)==v
    for k,v in meta().items():
        if m["meta"].get(k)!=v:
            cp(P/k,RET/k)
            if k in m["meta"]:cp(B/k,P/k)
            else:(P/k).unlink()
    for k,v in m["meta"].items():
        if not (P/k).exists():cp(B/k,P/k)
        assert sha(P/k)==v
    assert meta()==m["meta"]
    assert protected()==m["protected"] and all(sha(P/k)==v for k,v in m["C"].items())
    assert all(not (P/k).exists() for k in m["pin"]) and not (P/ASSET).exists()
    dump(R/"restoration.json",{"C_files":len(m["C"]),"protected_files":len(m["protected"]),"dirs":{k:len(v) for k,v in m["dirs"].items()},"metadata":len(m["meta"]),"baseline_dll":m["C"][(PL/"Binaries/Win64/UnrealEditor-AST_PWGv3.dll").as_posix()]})
    (R/"transaction.restored").write_text("verified C66 and protected manifest")
    print("RESTORED C66 PROTECTED",len(m["protected"]),flush=True)
def execute(m):
    # Reuse an exact successful build only when every staged source blob matches.
    prior=R.parent/"20261201-A3-02"
    priorproof=json.loads((prior/"build-proof.json").read_text())
    assert (prior/"transaction.restored").is_file()
    assert priorproof["pin"]==m["pin"]
    assert priorproof["source"]=="44e36e95dddaf14dd77fa617e2905bc740e22ca3"
    binary=PL/"Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
    assert sha(prior/"Retained"/binary)==priorproof["dll_sha256"]
    cp(prior/"Retained"/binary,P/binary)
    module=PL/"Binaries/Win64/UnrealEditor.modules"
    cp(prior/"Retained"/module,P/module)
    dump(R/"build-proof.json",priorproof)
    print("REUSED_EXACT_VERIFIED_DLL",priorproof["dll_sha256"],flush=True)
    return run_preview(m)
def original_build(m):
    code=run("build",[E/"Engine/Build/BatchFiles/Build.bat","AST_V1_18Editor","Win64","Development","-Project="+str(P/"AST_V1_18.uproject"),"-WaitMutex","-NoHotReloadFromIDE","-NoUBTMakefiles","-NoXGE","-NoUBA","-NoFASTBuild","-NoSNDBS","-MaxParallelActions=4"])
    if code:return code
    dll=P/PL/"Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
    dump(R/"build-proof.json",{"source":m["source"],"dll_sha256":sha(dll),"pin":m["pin"]})
    return run_preview(m)
def run_preview(m):
    exe=E/"Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    matroot=R/"MaterialUser"
    common=["-unattended","-nosplash","-nosound","-NoLiveCoding","-DisablePlugins=LudusAI","-SCCProvider=None","-ini:Engine:[/Script/EngineSettings.GameMapsSettings]:GameInstanceClass=/Script/Engine.GameInstance"]
    code=run("material",[exe,P/"AST_V1_18.uproject","-run=pythonscript","-script="+(R/"material.py").as_posix(),"-EnablePlugins=PythonScriptPlugin","-UserDir="+matroot.as_posix(),"-abslog="+(R/"material-ue.log").as_posix(),*common])
    if code:return code
    assert (P/ASSET/"M_TerrainA3.uasset").is_file()
    root=R/"GameUser";saved=root/"Saved"
    code=run("game",[E/"Engine/Binaries/Win64/UnrealEditor.exe",P/"AST_V1_18.uproject","/Engine/Maps/Entry?game=/Script/AST_PWGv3.PWGv3TerrainA3GameMode","-game","-GP030A3","-GP030A3ExpectedSaved="+saved.as_posix(),"-UserDir="+root.as_posix(),"-abslog="+(R/"game-ue.log").as_posix(),"-d3d12","-RenderOffscreen","-windowed","-ResX=1280","-ResY=720","-ForceRes",*common])
    log=(R/"game-ue.log").read_text(errors="replace")
    pics={p.name:sha(p) for p in saved.glob("*.png")}
    dump(R/"runtime-proof.json",{"exit":code,"captures":pics,"asset":sha(P/ASSET/"M_TerrainA3.uasset"),"lines":[l for l in log.splitlines() if "GP030A3" in l]})
    return code if code else (0 if "GP030A3 FINAL PASS" in log and len(pics)==5 else 77)
if __name__=="__main__":
    if len(sys.argv)>1 and sys.argv[1]=="restore":
        restore(json.loads((R/"baseline.json").read_text()));sys.exit(0)
    payload=json.loads((R/"source-payload.json").read_text(encoding="utf-8-sig"))
    m=prepare(payload);code=99
    try:
        stage(payload);code=original_build(m)
    except Exception:traceback.print_exc()
    finally:
        if (R/"transaction.started").exists():restore(m)
    sys.exit(code)
