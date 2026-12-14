"""Bind an Editor-only native -game candidate to actual terminal build.
No staged Game changes and no cook; CP199 accepted R3 stage stays intact.
"""
import argparse,json,re,shutil
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
SP=M.SP
S="Source/Sirroh_Reimagineg_v3/Private/Character/SirrohPoseBridgeComponent.cpp"
T="Tools/GP-050/"
DELTA=(S,T+"StepCourseMP.py")
NEW=(T+"StepCoursePostProcessPair.py",T+"StepCourseCP200EditorReceipt.py",T+"StepCoursePostProcessEvidence.py")
def make(commit,exit_code):
    M.need(exit_code==0 and re.fullmatch(r"[a-f0-9]{40}",commit) is not None,"source/terminal receipt")
    M.need(not PL.conflicts(),"active workload")
    old=M.BUILDS["CP199"];back=M.BUILDS["CP200"]
    r=json.loads((old/"build-CP199.json").read_bytes());log=back/"UBT-CP200.log"
    M.need(b"Result: Succeeded" in log.read_bytes(),"build failed")
    for f,h in r["pins"].items():
        if f not in DELTA:M.need(SP.blob(M.P/f)==h,"unexpected source change "+f)
    for f,h in r["assets"].items():M.need(SP.sha(M.P/f)==h,"asset changed "+f)
    M.need(SP.sha(M.DLL)==r["dllSHA256"] and SP.sha(M.GAME)!=r["gameSHA256"],"unexpected native build delta")
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    with (old/"AutoSDKInfo.txt").open("rb") as src,(back/"AutoSDKInfo.txt").open("xb") as dst:shutil.copyfileobj(src,dst)
    r.update(commit=commit,nativeBuildSource=commit,runnerCommit=commit,logSHA256=SP.sha(log),
        dllSHA256=SP.sha(M.DLL),gameSHA256=SP.sha(M.GAME),pins={f:SP.blob(M.P/f) for f in (*r["pins"],*NEW)})
    SP.write(back/"build-CP200.json",r);M.preflight("CP200")
    print("CP200 EDITOR RECEIPT",len(r["pins"]),len(r["assets"]),r["gameSHA256"])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("--commit",required=True);p.add_argument("--exit",type=int,required=True);a=p.parse_args();make(a.commit,a.exit)
