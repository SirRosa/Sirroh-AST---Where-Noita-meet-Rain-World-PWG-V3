"""Bind exact CP209 source and original restored AnimBP to verified builds."""
import argparse,json,re,shutil
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import EXE,TARGET
SP=M.SP
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
N="Source/Sirroh_Reimagineg_v3/"
T="Tools/GP-050/"
CHANGED=(S+"Public/PWGv3SandboxGameMode.h",S+"Private/PWGv3SandboxGameMode.cpp",
         N+"Private/Character/SirrohPoseBridgeComponent.cpp",N+"Sirroh_Reimagineg_v3.Build.cs",
         *(T+x for x in ("StepCourseMP.py","StepCoursePackagedLaunch.py","StepCoursePackagedReceipt.py")))
NEW=(S+"Public/PWGv3CosmeticPhase.h",S+"Private/PWGv3CosmeticPhase.cpp",
     N+"Private/Locomotion/PWGStepPhaseAlignment.h",N+"Private/Locomotion/PWGStepPhaseSync.h",
     N+"Private/Locomotion/PWGStepPhaseSync.cpp",T+"StepPhaseAlignmentTests.cpp",
     T+"StepCourseCP209BuildReceipt.py",T+"StepCoursePackagedPhasePair.py",T+"StepCoursePhaseSyncEvidence.py",N+"Sirroh_Reimagineg_v3.Build.cs")
ASSET="Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
ORIGINAL="587ddae6f9b8de7634f12c4090f4b023f1d82283968aa503552083c742813e92"
BASE_PAWN="750fdd9ecdab2bcebb4bea2d9cb6db774a4b2e49b9a161a5a7275cf83014c77c"
def make(commit,game_exit,editor_exit):
    M.need(re.fullmatch(r"[a-f0-9]{40}",commit) is not None,"source commit")
    old=M.BUILDS["CP208"];stage,back=PL.candidate("CP209")
    M.need(game_exit==editor_exit==0 and not PL.conflicts(),"terminal build results required")
    original=json.loads((old/"build-CP208.json").read_bytes())
    for f,h in original["pins"].items():
        if f not in CHANGED:M.need(SP.blob(M.P/f)==h,"unexpected source change "+f)
    for f,h in original["assets"].items():
        M.need(SP.sha(M.P/f)==(ORIGINAL if f==ASSET else h),"unexpected asset change "+f)
    M.need(SP.sha(M.P/"Content/Blueprints/SandboxCharacter_Mover.uasset")==BASE_PAWN,"base pawn modified")
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    logs=[back/"UBT-CP210-Game.log",back/"UBT-CP210-Editor.log"]
    for log in logs:M.need(b"Result: Succeeded" in log.read_bytes(),"UBT result missing "+log.name)
    M.need(SP.sha(EXE)!=json.loads((old/"game-build-CP208.json").read_bytes())["exeSHA256"],"native Game unchanged")
    pins={f:SP.blob(M.P/f) for f in (*original["pins"],*NEW)}
    for src,dst in ((old/"AutoSDKInfo.txt",back/"AutoSDKInfo.txt"),(logs[1],back/"UBT-CP209.log")):
        with src.open("rb") as a,dst.open("xb") as b:shutil.copyfileobj(a,b)
    assets=dict(original["assets"]);assets[ASSET]=ORIGINAL
    r=dict(original,commit=commit,nativeBuildSource=commit,runnerCommit=commit,
        logSHA256=SP.sha(logs[1]),dllSHA256=SP.sha(M.DLL),gameSHA256=SP.sha(M.GAME),
        pins=pins,assets=assets,assetCompile="ORIGINAL_CP208_ROLLBACK_EXACT")
    game=dict(scope="SCOPED_GAME_BUILD_NOT_COOKED",nativeSourceCommit=commit,
        target="AST_V1_18",platform="Win64",configuration="Development",exit=0,
        logSHA256=SP.sha(logs[0]),exeSHA256=SP.sha(EXE),exeBytes=EXE.stat().st_size,
        targetReceiptSHA256=SP.sha(TARGET),pins=pins,assets=r["assets"],protectedUnchanged=True)
    SP.write(back/"build-CP209.json",r);SP.write(back/"game-build-CP209.json",game)
    M.preflight("CP209")
    print("CP209 BUILD RECEIPTS PASS",len(pins),len(r["assets"]),game["exeSHA256"])
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--commit",required=True)
    p.add_argument("--game-exit",type=int,required=True);p.add_argument("--editor-exit",type=int,required=True)
    a=p.parse_args();make(a.commit,a.game_exit,a.editor_exit)
