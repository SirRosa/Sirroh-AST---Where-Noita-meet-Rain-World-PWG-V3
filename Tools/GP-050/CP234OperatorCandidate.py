"""Separate reviewed CP234 operator candidate. No launch, grant or registry read.
Seal only after real builds and UAT; prepare only new empty role directories.
"""
import argparse,json,os,re,sys
from pathlib import Path
import OperatorDeveloperConfigCP230 as C

P=C.P
STAGE=P/"Saved/ChatGPT/PWGv3/GP-050/CP234-OperatorStage"
PROJECT=STAGE/"Windows/AST_V1_18"
EXE=PROJECT/"Binaries/Win64/AST_V1_18.exe"
BACK=P/"Docs/Backups/GP050-MAIN14-CP234-Authority"
RECEIPT=BACK/"operator-package.json"
EVIDENCE=PROJECT/"Saved/ChatGPT/PWGv3/GP-010"
COOK=P/"Saved/Cooked/Windows/AST_V1_18"
TARGET=P/"Binaries/Win64/AST_V1_18.target"

def files():
    actual={}
    C.need(STAGE.is_dir(),"stage missing")
    for directory,dirs,names in os.walk(STAGE,followlinks=False,onerror=lambda e: (_ for _ in ()).throw(e)):
        base=C.safe(Path(directory))
        for name in list(dirs):
            child=C.safe(base/name)
            if child==EVIDENCE:dirs.remove(name)
        for name in names:
            p=C.safe(base/name)
            C.need(p.suffix.lower()!=".sav","unexpected save in immutable stage")
            actual[p.relative_to(STAGE).as_posix()]=C.sha(p)
    return actual

def seal(source,uat):
    C.need(re.fullmatch(r"[a-f0-9]{40}",source)!=None,"source commit required")
    C.absent(RECEIPT)
    C.absent(EVIDENCE)
    old=C.read_pinned(C.BACK/"package-CP227.json",C.MANIFEST_SHA)
    logs=[BACK/"UBT-CP234-Editor.log",BACK/"UBT-CP234-Game.log"]
    C.need(b"Result: Succeeded" in logs[1].read_bytes(),"native Game build not successful")
    editor_ok=b"Result: Succeeded" in logs[0].read_bytes()
    raw=Path(uat).read_bytes()
    # PowerShell Tee can produce UTF-16; preserve raw hash, decode only status.
    log=raw.decode("utf-16" if raw[:2] in (b"\xff\xfe",b"\xfe\xff") else "utf-8-sig",errors="replace")
    C.need(all(x in log for x in ("ExitCode=0 (Success)","BUILD SUCCESSFUL","-skipcook","CP234-OperatorStage","L_PWGv3_Sandbox")),"UAT scope/exit mismatch")
    actual=files()
    C.need(actual.keys()==old["files"].keys(),"stage file inventory differs from archived candidate")
    sha=C.sha(EXE)
    C.need(sha==C.sha(P/"Binaries/Win64/AST_V1_18.exe") and sha!=C.EXE_SHA,"wrong staged native EXE")
    for rel,entry in old["runtimeAssets"].items():
        C.need(C.sha(P/rel)==entry["source"] and C.sha(COOK/rel)==entry["cooked"],"asset differs: "+rel)
    instance="Plugins/AST_StateManager/Content/Blueprints/Instance/AST_GameInstance.uasset"
    C.need(C.sha(P/instance)==old["instanceSourceSHA256"] and C.sha(COOK/instance)==old["instanceCookedSHA256"],"instance changed")
    C.need(C.sha(P/"Config/DefaultGame.ini")==old["configSHA256"],"game config changed")
    maps=list(COOK.rglob("L_PWGv3_Sandbox.umap"))
    C.need(len(maps)==1 and C.sha(maps[0])==old["mapSHA256"],"cooked map changed")
    C.need(C.sha(COOK/"Content/Blueprints/SandboxCharacter_Mover_ABP.uexp")==old["restoredAnimCookedExport"],"anim export changed")
    result={"scope":"CP234_OPERATOR_NEW_NATIVE_CANDIDATE_NOT_RUNTIME_ACCEPTED","source":source,
            "exeSHA256":sha,"files":actual,"targetSHA256":C.sha(TARGET),
            "gameBuildPassed":True,"editorBuildPassed":editor_ok,
            "buildLogSHA256":[C.sha(p) for p in logs],"uatLogSHA256":C.sha(Path(uat)),
            "assetsReused":len(old["runtimeAssets"]),"mapSHA256":old["mapSHA256"]}
    with RECEIPT.open("x",encoding="utf-8") as f:json.dump(result,f,indent=2)
    print("CANDIDATE_SEALED",len(actual),sha,C.sha(RECEIPT))

def prepare(run,port,pin,verify_only=False):
    C.need(re.fullmatch(r"CP234-OPV2-[A-Za-z0-9_-]{1,48}",run)!=None,"fresh operator run required")
    C.need(1024<=port<=65535,"port invalid")
    receipt=C.read_pinned(RECEIPT,pin)
    C.need(receipt["scope"]=="CP234_OPERATOR_NEW_NATIVE_CANDIDATE_NOT_RUNTIME_ACCEPTED" and files()==receipt["files"] and C.sha(EXE)==receipt["exeSHA256"],"candidate altered")
    base=EVIDENCE/run
    journal=C.TESTER/run/"F5-Isolated/TerrainJournal"
    if not verify_only:
        C.absent(base);C.absent(C.TESTER/run)
    C.need(C.TESTER.is_dir(),"tester root missing")
    roles={}
    leaves=[journal]
    for role,nonce in (("host",C.HOST_NONCE),("client",C.CLIENT_NONCE)):
        directory=base/"GP-010-B/roles"/role/"1"
        saved=directory/"Saved"
        leaves.extend([saved/"SaveGames",directory/"bridge"])
        args=[*C.COMMON,"-Port="+str(port),"-UserDir="+str(directory),
              "-PWGv3ExpectedSavedDir="+str(saved),"-PWGv3Evidence="+str(directory/"bridge"),
              "-PWGv3Run="+run,"-PWGv3Role="+role,"-PWGv3Nonce="+nonce,
              "-PWGv3Commit="+receipt["source"],"-PWGv3Build="+receipt["exeSHA256"],
              "-abslog="+str(directory/"UE.log"),"-WinX="+("10" if role=="host" else "920")]
        if role=="host":
            leaves.append(saved/"GP050")
            args += ["-PWGv3DeveloperAdmission","-PWGv3GP050J2Host","-PWGv3GP050LocalOperator",
                     "-PWGv3GP031F5Root="+str(journal.parent)]
        else:
            args += ["-PWGv3CombatRigSlicedStartup","-PWGv3CombatPrewarmPilot"]
        travel=C.MAP+"?listen" if role=="host" else "127.0.0.1:"+str(port)+"?PWGv3GrantId="+C.GRANT+"?PWGv3M1Profile="+C.PROFILE
        roles[role]={"executable":str(EXE),"workingDirectory":str(PROJECT),"argvTemplate":[travel,*args],"nonceUnresolved":nonce}
    for path in leaves:C.safe(path)
    if not verify_only:
        for path in leaves:path.mkdir(parents=True,exist_ok=False)
    roots=[base,C.TESTER/run]
    expected=set(leaves)
    for root in roots:
        for leaf in leaves:
            if root in leaf.parents:
                expected.update(p for p in leaf.parents if root in p.parents or p==root)
    actual=set()
    for root in roots:
        pending=[root]
        while pending:
            path=C.safe(pending.pop())
            C.need(path in expected and path.is_dir(),"unexpected path in fresh run")
            actual.add(path)
            pending.extend(path.iterdir())
    C.need(actual==expected and all(not list(p.iterdir()) for p in leaves),"prepared namespace mismatch")
    print(json.dumps({"status":"PREPARED_NOT_AUTHORIZED","launchAllowed":False,
                      "run":run,"endpoint":"127.0.0.1:"+str(port),"source":receipt["source"],
                      "exeSHA256":receipt["exeSHA256"],"roles":roles,"emptyLeaves":len(leaves),
                      "operatorCommands":["PWG.Operator.JoinNew","PWG.Operator.ReconnectLatest"],
                      "note":"Only actual locally authorized operator may start host and approve Windows Hello. No grant in plan."},indent=2))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__,allow_abbrev=False);sp=p.add_subparsers(dest="mode",required=True)
    s=sp.add_parser("seal");s.add_argument("--source",required=True);s.add_argument("--uat-log",required=True)
    for mode in ("prepare","verify-prepared"):
        q=sp.add_parser(mode);q.add_argument("--run",required=True);q.add_argument("--port",type=int,required=True);q.add_argument("--receipt-sha",required=True)
    a=p.parse_args()
    try:
        if a.mode=="seal":seal(a.source,a.uat_log)
        else:prepare(a.run,a.port,a.receipt_sha,verify_only=a.mode=="verify-prepared")
    except (ValueError,OSError,KeyError) as e:
        print("PREPARATION_DENIED: "+str(e),file=sys.stderr);sys.exit(2)
