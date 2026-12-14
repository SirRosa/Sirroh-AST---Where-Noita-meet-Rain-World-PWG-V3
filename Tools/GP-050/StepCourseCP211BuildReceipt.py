"""Bind exact CP211 input correction graph, builds and targeted runner."""
import argparse,json,re,shutil
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import EXE,TARGET
SP=M.SP
S="Plugins/AST_PWGv3/Source/AST_PWGv3/"
N="Source/Sirroh_Reimagineg_v3/Private/Locomotion/"
T="Tools/GP-050/"
CHANGED=(S+"Public/Physics2D/PWGv3ProxyAnimationFloor.h",S+"Private/Physics2D/PWGv3ProxyAnimationFloor.cpp",N+"PWGProxyGroundGraphCommandlet.cpp",
         *(T+x for x in ("StepCourseMP.py","StepCoursePackagedLaunch.py","StepCoursePackagedReceipt.py","StepCoursePackagedPhasePair.py")))
NEW=(T+"StepCourseCP211BuildReceipt.py",)
ASSET="Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
ORIGINAL="587ddae6f9b8de7634f12c4090f4b023f1d82283968aa503552083c742813e92"
CANDIDATE="3bd6320a2f40659d3acc48722811cf68ee9bc08c95d75be50122ee1350d831dc"
BASE_PAWN="750fdd9ecdab2bcebb4bea2d9cb6db774a4b2e49b9a161a5a7275cf83014c77c"
def make(commit,game_exit,editor_exit,apply_exit,verify_exit):
    M.need(re.fullmatch(r"[a-f0-9]{40}",commit) is not None,"source commit")
    old=M.BUILDS["CP209"];stage,back=PL.candidate("CP211")
    M.need(game_exit==editor_exit==apply_exit==verify_exit==0 and not PL.conflicts(),"terminal build/graph results and free slot required")
    original=json.loads((old/"build-CP209.json").read_bytes())
    for f,h in original["pins"].items():
        if f not in CHANGED:M.need(SP.blob(M.P/f)==h,"unexpected source change "+f)
    for f,h in original["assets"].items():
        M.need(SP.sha(M.P/f)==(CANDIDATE if f==ASSET else h),"unexpected asset change "+f)
    M.need(original["assets"][ASSET]==ORIGINAL and SP.sha(back/"SandboxCharacter_Mover_ABP.uasset")==ORIGINAL,"preimage")
    M.need(SP.sha(M.P/"Content/Blueprints/SandboxCharacter_Mover.uasset")==BASE_PAWN,"base pawn modified")
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    logs=[back/"UBT-CP211-Game.log",back/"UBT-CP211-Editor.log"]
    for log in logs:M.need(b"Result: Succeeded" in log.read_bytes(),"UBT result missing "+log.name)
    for name,marker in (("CP211-GraphApply.log",b"GP050_PROXY_GRAPH_SAVED "),("CP211-GraphVerify.log",b"GP050_PROXY_GRAPH_VERIFIED ")):
        M.need(marker in (back/name).read_bytes() and b"Success - 0 error(s)" in (back/name).read_bytes(),"graph not verified")
    M.need(SP.sha(EXE)!=json.loads((old/"game-build-CP209.json").read_bytes())["exeSHA256"],"native Game unchanged")
    pins={f:SP.blob(M.P/f) for f in (*original["pins"],*NEW)}
    for src,dst in ((old/"AutoSDKInfo.txt",back/"AutoSDKInfo.txt"),(logs[1],back/"UBT-CP211.log")):
        with src.open("rb") as a,dst.open("xb") as b:shutil.copyfileobj(a,b)
    assets=dict(original["assets"]);assets[ASSET]=CANDIDATE
    r=dict(original,commit=commit,nativeBuildSource=commit,runnerCommit=commit,
        logSHA256=SP.sha(logs[1]),dllSHA256=SP.sha(M.DLL),gameSHA256=SP.sha(M.GAME),
        pins=pins,assets=assets,assetCompile="CP211_INPUT_GRAPH_APPLIED_AND_RELOADED")
    game=dict(scope="SCOPED_GAME_BUILD_NOT_COOKED",nativeSourceCommit=commit,
        target="AST_V1_18",platform="Win64",configuration="Development",exit=0,
        logSHA256=SP.sha(logs[0]),exeSHA256=SP.sha(EXE),exeBytes=EXE.stat().st_size,
        targetReceiptSHA256=SP.sha(TARGET),pins=pins,assets=r["assets"],protectedUnchanged=True)
    SP.write(back/"build-CP211.json",r);SP.write(back/"game-build-CP211.json",game)
    M.preflight("CP211")
    print("CP211 BUILD RECEIPTS PASS",len(pins),len(r["assets"]),game["exeSHA256"])
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--commit",required=True)
    for s in ("game","editor","apply","verify"):p.add_argument("--"+s+"-exit",type=int,required=True)
    a=p.parse_args();make(a.commit,a.game_exit,a.editor_exit,a.apply_exit,a.verify_exit)
