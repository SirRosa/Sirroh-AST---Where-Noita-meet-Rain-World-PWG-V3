"""Bind CP229 startup presentation native build to unchanged CP227 assets."""
import argparse,json,re,shutil
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import EXE,TARGET
SP=M.SP
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
N="Source/Sirroh_Reimagineg_v3/"
T="Tools/GP-050/"
CHANGED=(S+"Private/PWGv3SandboxGameMode.cpp",
         *(T+x for x in ("StepCourseMP.py","StepCoursePackagedLaunch.py","StepCoursePackagedReceipt.py")))
NEW=tuple(T+x for x in ("StepCourseCP229BuildReceipt.py","StepCourseIntegrationCP229.py","StepCourseIntegrationVisualCP229.py"))
ASSET="Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
ORIGINAL="587ddae6f9b8de7634f12c4090f4b023f1d82283968aa503552083c742813e92"
BASE_PAWN="750fdd9ecdab2bcebb4bea2d9cb6db774a4b2e49b9a161a5a7275cf83014c77c"
def make(commit,game_exit,editor_exit):
    M.need(re.fullmatch(r"[a-f0-9]{40}",commit) is not None,"source commit")
    old=M.BUILDS["CP227"];stage,back=PL.candidate("CP229")
    M.need(game_exit==editor_exit==0 and not PL.conflicts(),"terminal build results and free slot required")
    original=json.loads((old/"build-CP227.json").read_bytes())
    for f,h in original["pins"].items():
        if f not in CHANGED:M.need(SP.blob(M.P/f)==h,"unexpected source change "+f)
    for f,h in original["assets"].items():
        M.need(SP.sha(M.P/f)==h,"unexpected asset change "+f)
    M.need(original["assets"][ASSET]==ORIGINAL,"original graph unchanged")
    M.need(SP.sha(M.P/"Content/Blueprints/SandboxCharacter_Mover.uasset")==BASE_PAWN,"base pawn modified")
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    logs=[back/"UBT-CP229-Game.log",back/"UBT-CP229-Editor.log"]
    for log in logs:M.need(b"Result: Succeeded" in log.read_bytes(),"UBT result missing "+log.name)
    M.need(SP.sha(EXE)!=json.loads((old/"game-build-CP227.json").read_bytes())["exeSHA256"],"native Game unchanged")
    pins={f:SP.blob(M.P/f) for f in dict.fromkeys((*original["pins"],*CHANGED,*NEW))}
    for src,dst in ((old/"AutoSDKInfo.txt",back/"AutoSDKInfo.txt"),(logs[1],back/"UBT-CP229.log")):
        with src.open("rb") as a,dst.open("xb") as b:shutil.copyfileobj(a,b)
    r=dict(original,commit=commit,nativeBuildSource=commit,runnerCommit=commit,
        logSHA256=SP.sha(logs[1]),dllSHA256=SP.sha(M.DLL),gameSHA256=SP.sha(M.GAME),
        pins=pins,assetCompile="ORIGINAL_CP227_COOK_REUSE_EXACT")
    game=dict(scope="SCOPED_GAME_BUILD_NOT_COOKED",nativeSourceCommit=commit,
        target="AST_V1_18",platform="Win64",configuration="Development",exit=0,
        logSHA256=SP.sha(logs[0]),exeSHA256=SP.sha(EXE),exeBytes=EXE.stat().st_size,
        targetReceiptSHA256=SP.sha(TARGET),pins=pins,assets=r["assets"],protectedUnchanged=True)
    SP.write(back/"build-CP229.json",r);SP.write(back/"game-build-CP229.json",game)
    M.preflight("CP229")
    print("CP229 BUILD RECEIPTS PASS",len(pins),len(r["assets"]),game["exeSHA256"])
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--commit",required=True)
    for s in ("game","editor"):p.add_argument("--"+s+"-exit",type=int,required=True)
    a=p.parse_args();make(a.commit,a.game_exit,a.editor_exit)
