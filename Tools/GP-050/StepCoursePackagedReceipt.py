"""Bind a terminal successful UAT run to exact cooked/staged files.
No new cook, game launch, source changes or save operations.
"""
import argparse,json,shutil
from pathlib import Path
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import STAGE,COOK,B,EXE,TARGET
SP=M.SP

def make(uat_log,exit_code):
    uat_log=Path(uat_log);SP.safe(uat_log)
    M.need(exit_code==0,"UAT process did not exit successfully")
    raw=uat_log.read_bytes()
    M.need(b"ExitCode=0 (Success)" in raw and b"BUILD SUCCESSFUL" in raw,"UAT terminal success missing")
    M.need(b"BuildCookRun" in raw and b"L_PWGv3_Sandbox" in raw and b"CP185-GameStage" in raw,"wrong UAT scope")
    M.need(not PL.conflicts(),"active game/build")
    current=M.preflight("CP185")
    game=json.loads((B/"game-build-CP185.json").read_bytes())
    project,exe=PL.layout(STAGE)
    M.need(SP.sha(exe)==game["exeSHA256"]==SP.sha(EXE),"staged Game binary mismatch")
    M.need(SP.sha(TARGET)==game["targetReceiptSHA256"],"native target receipt changed")
    maps=list((COOK/"Windows").rglob("L_PWGv3_Sandbox.umap"))
    M.need(len(maps)==1,"one actual cooked sandbox map required")
    M.need(any((project/"Content/Paks").glob("*.pak")),"staged pak missing")
    files=PL.package_files(project,STAGE)
    M.need(not any(f.suffix.lower()==".sav" for f in files),"unexpected staged save file")
    M.need(SP.protected()==SP.PROTECTED,"source protected saves changed")
    manifest=dict(scope="SCOPED_COOK_STAGE_NOT_PRODUCT",uatExit=exit_code,
        project=str(project),exe=str(exe),exeSHA256=game["exeSHA256"],
        targetReceiptSHA256=game["targetReceiptSHA256"],
        uatLogSHA256=SP.sha(uat_log),mapSHA256=SP.sha(maps[0]),source=current["commit"],
        files={f.relative_to(STAGE).as_posix():SP.sha(f) for f in files},
        totalBytes=sum(f.stat().st_size for f in files))
    log=B/"UAT-CP185-terminal.log"
    with log.open("xb") as f:f.write(raw)
    SP.write(B/"package-CP185.json",manifest)
    print("PACKAGE RECEIPT",len(files),manifest["totalBytes"],manifest["exeSHA256"])
    return manifest

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("uat_log");p.add_argument("--exit",type=int,required=True);a=p.parse_args()
    make(a.uat_log,a.exit)
