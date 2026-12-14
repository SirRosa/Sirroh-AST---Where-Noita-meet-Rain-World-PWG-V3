"""Bind CP203 R3 full native R3 successor native builds and reuse the exact CP199 cook."""
import argparse,json,re,shutil,subprocess
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import COOK,EXE,TARGET,UAT,DIRS
SP=M.SP
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
T="Tools/GP-050/"
DELTA=("Source/Sirroh_Reimagineg_v3/Private/Character/SirrohPoseBridgeComponent.cpp","Source/Sirroh_Reimagineg_v3/Public/Character/SirrohPoseBridgeComponent.h",*(T+f for f in (
    "StepCourseMP.py","StepCoursePackagedLaunch.py","StepCoursePackagedReceipt.py",
    "StepCoursePackagedAssetRequirementsTests.py")))
def make(commit,game_exit,editor_exit):
    M.need(re.fullmatch(r"[a-f0-9]{40}",commit) is not None,"source commit")
    old=M.BUILDS["CP199"];stage,back=PL.candidate("CP203")
    M.need(game_exit==editor_exit==0 and not PL.conflicts(),"terminal build results required")
    original=json.loads((old/"build-CP199.json").read_bytes())
    for f,h in original["pins"].items():
        if f not in DELTA:M.need(SP.blob(M.P/f)==h,"unexpected source change "+f)
    for f,h in original["assets"].items():M.need(SP.sha(M.P/f)==h,"asset changed "+f)
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    logs=[back/"UBT-CP203-Game.log",back/"UBT-CP203.log"]
    for log in logs:M.need(b"Result: Succeeded" in log.read_bytes(),"UBT result missing "+log.name)
    M.need(SP.sha(EXE)!=json.loads((old/"game-build-CP199.json").read_bytes())["exeSHA256"],"native Game unchanged")
    pins={f:SP.blob(M.P/f) for f in (*original["pins"],T+"StepCourseCP203BuildReceipt.py",T+"StepCoursePackagedPostProcessPair.py",T+"StepCourseExactPoseEvidence.py",T+"StepCourseExactPoseEvidenceTests.py",T+"StepCoursePostProcessEvidenceV2.py",T+"StepCoursePostProcessEvidenceV2Tests.py",T+"StepCoursePostProcessWitnessTests.cpp","Source/Sirroh_Reimagineg_v3/Public/Locomotion/PWGStepPostProcessWitness.h")}
    sdk=back/"AutoSDKInfo.txt"
    with (old/"AutoSDKInfo.txt").open("rb") as src,sdk.open("xb") as dst:shutil.copyfileobj(src,dst)
    r=dict(original,commit=commit,nativeBuildSource=commit,runnerCommit=commit,
        logSHA256=SP.sha(logs[1]),dllSHA256=SP.sha(M.DLL),gameSHA256=SP.sha(M.GAME),
        pins=pins,assets=original["assets"])
    game=dict(scope="SCOPED_GAME_BUILD_NOT_COOKED",nativeSourceCommit=commit,
        target="AST_V1_18",platform="Win64",configuration="Development",exit=0,
        logSHA256=SP.sha(logs[0]),exeSHA256=SP.sha(EXE),exeBytes=EXE.stat().st_size,
        targetReceiptSHA256=SP.sha(TARGET),pins=pins,assets=r["assets"],protectedUnchanged=True)
    SP.write(back/"build-CP203.json",r);SP.write(back/"game-build-CP203.json",game)
    M.preflight("CP203")
    print("CP203 BUILD RECEIPTS PASS",len(pins),len(r["assets"]),game["exeSHA256"])
def plan():
    r=M.preflight("CP203");stage,back=PL.candidate("CP203")
    old_stage,old_back=PL.candidate("CP199")
    previous=json.loads((old_back/"package-CP199.json").read_bytes())
    game=json.loads((back/"game-build-CP203.json").read_bytes())
    M.need(game["nativeSourceCommit"]==r["commit"] and game["pins"]==r["pins"],"native source mismatch")
    M.need(SP.sha(EXE)==game["exeSHA256"] and SP.sha(TARGET)==game["targetReceiptSHA256"],"Game pin mismatch")
    M.need(SP.sha(back/"UBT-CP203-Game.log")==game["logSHA256"],"Game build log mismatch")
    M.need(SP.sha(M.P/"Config/DefaultGame.ini")==previous["configSHA256"],"config changed")
    M.need(SP.sha(M.P/PL.INSTANCE)==previous["instanceSourceSHA256"],"instance changed")
    M.need(SP.sha(COOK/"Windows/AST_V1_18"/PL.INSTANCE)==previous["instanceCookedSHA256"],"cooked instance changed")
    for f,h in previous["runtimeAssets"].items():
        M.need(SP.sha(M.P/f)==h["source"] and SP.sha(COOK/"Windows/AST_V1_18"/f)==h["cooked"],"asset changed "+f)
    maps=list((COOK/"Windows").rglob("L_PWGv3_Sandbox.umap"))
    M.need(len(maps)==1 and SP.sha(maps[0])==previous["mapSHA256"],"cooked map changed")
    old_project,_=PL.layout(old_stage)
    M.need({f.relative_to(old_stage).as_posix():SP.sha(f) for f in PL.package_files(old_project,old_stage)}==previous["files"],"old package changed")
    M.need(not stage.exists() and not PL.conflicts(),"fresh stage and exclusive slot required")
    M.need(shutil.disk_usage(M.P).free>20*1024**3,"stage disk reserve")
    extra=" ".join(("-NoDefaultMaps","-SkipZenStore","-DisablePlugins=LudusAI,NeoStackAI",*("-CookDir="+d for d in DIRS)))
    args=[str(UAT),"BuildCookRun","-project="+str(SP.PROJECT),"-target=AST_V1_18","-platform=Win64",
        "-clientconfig=Development","-skipbuild","-skipcook","-stage","-pak","-nop4","-unattended",
        "-map=/AST_PWGv3/Maps/L_PWGv3_Sandbox","-stagingdirectory="+str(stage),"-AdditionalCookerOptions="+extra]
    print(json.dumps(dict(command=subprocess.list2cmdline(args),scope="REUSE_EXACT_CP199_COOK",source=r["commit"],game=game["exeSHA256"]),indent=2))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--commit");p.add_argument("--game-exit",type=int);p.add_argument("--editor-exit",type=int);a=p.parse_args()
    if a.commit:make(a.commit,a.game_exit,a.editor_exit)
    else:plan()
