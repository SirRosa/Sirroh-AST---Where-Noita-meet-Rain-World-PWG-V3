"""Bind a terminal successful UAT run to exact cooked/staged files.
No new cook, game launch, source changes or save operations.
"""
import argparse,json,shutil
from pathlib import Path
import StepCourseMP as M
import StepCoursePackagedLaunch as PL
from StepCourseGameCookPlan import STAGE,COOK,B,EXE,TARGET
SP=M.SP

def make(uat_log,exit_code,name="CP185"):
    stage,evidence=PL.candidate(name)
    uat_log=Path(uat_log);SP.safe(uat_log)
    M.need(exit_code==0,"UAT process did not exit successfully")
    raw=uat_log.read_bytes()
    M.need(b"ExitCode=0 (Success)" in raw and b"BUILD SUCCESSFUL" in raw,"UAT terminal success missing")
    M.need(b"BuildCookRun" in raw and b"L_PWGv3_Sandbox" in raw and stage.name.encode() in raw,"wrong UAT scope")
    M.need(not PL.conflicts(),"active game/build")
    checkpoint=PL.build_checkpoint(name)
    current=M.preflight(checkpoint)
    game=json.loads((M.BUILDS[checkpoint]/("game-build-"+checkpoint+".json")).read_bytes())
    if name in ("CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        gameLog="UBT-CP210-Game.log" if name=="CP209" else "UBT-"+name+"-Game.log"
        M.need(game["exit"]==0 and SP.sha(evidence/gameLog)==game["logSHA256"],"native Game build log mismatch")
        M.need(game["nativeSourceCommit"]==current["commit"] and game["pins"]==current["pins"] and game["assets"]==current["assets"],"Game/Editor source pins differ")
        if name in ("CP208","CP209","CP211","CP212","CP214","CP215"):
            M.need(b"-cook" in raw and b"-iterate" in raw,"CP208 must recook changed AnimBP")
        else:M.need(b"-skipcook" in raw,"CP189 must reuse existing cooked assets")
    project,exe=PL.layout(stage)
    M.need(SP.sha(exe)==game["exeSHA256"]==SP.sha(EXE),"staged Game binary mismatch")
    M.need(SP.sha(TARGET)==game["targetReceiptSHA256"],"native target receipt changed")
    maps=list((COOK/"Windows").rglob("L_PWGv3_Sandbox.umap"))
    M.need(len(maps)==1,"one actual cooked sandbox map required")
    M.need(any((project/"Content/Paks").glob("*.pak")),"staged pak missing")
    files=PL.package_files(project,stage)
    M.need(not any(f.suffix.lower()==".sav" for f in files),"unexpected staged save file")
    M.need(SP.protected()==SP.PROTECTED,"source protected saves changed")
    manifest=dict(scope="SCOPED_COOK_STAGE_NOT_PRODUCT",uatExit=exit_code,
        project=str(project),exe=str(exe),exeSHA256=game["exeSHA256"],
        targetReceiptSHA256=game["targetReceiptSHA256"],
        uatLogSHA256=SP.sha(uat_log),mapSHA256=SP.sha(maps[0]),source=current["commit"],
        files={f.relative_to(stage).as_posix():SP.sha(f) for f in files},
        totalBytes=sum(f.stat().st_size for f in files))
    if name in ("CP187","CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        instance=COOK/"Windows/AST_V1_18"/PL.INSTANCE
        M.need(instance.is_file(),"required AST_GameInstance not cooked")
        M.need(instance.with_suffix(".uexp").is_file(),"required AST_GameInstance export missing")
        staged=(stage/"Windows/Manifest_UFSFiles_Win64.txt").read_text(encoding="utf-8-sig")
        M.need(("AST_V1_18/"+PL.INSTANCE+"\t") in staged,"required AST_GameInstance not staged")
        manifest.update(configSHA256=SP.sha(M.P/"Config/DefaultGame.ini"),
                        instanceSourceSHA256=SP.sha(M.P/PL.INSTANCE),
                        instanceCookedSHA256=SP.sha(instance))
    if name in ("CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        from StepCoursePackagedAssetRequirements import requirements
        staged=(stage/"Windows/Manifest_UFSFiles_Win64.txt").read_text(encoding="utf-8-sig")
        manifest["runtimeAssets"]={}
        paths=(*requirements(),"Content/Blueprints/SandboxCharacter_Mover_ABP.uasset") if name in ("CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229") else requirements()
        for path in paths:
            source=M.P/path;cooked=COOK/"Windows/AST_V1_18"/path
            M.need(source.is_file() and cooked.is_file(),"required asset not cooked: "+path)
            M.need(("AST_V1_18/"+path+"\t") in staged,"required asset not staged: "+path)
            manifest["runtimeAssets"][path]=dict(source=SP.sha(source),cooked=SP.sha(cooked))
    if name in ("CP209","CP212","CP213","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        # CP208 graph was rolled back at source. Do not silently package
        # its stale cooked graph even when iterative UAT returns success.
        asset=COOK/"Windows/AST_V1_18/Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
        export=asset.with_suffix(".uexp")
        M.need(SP.sha(M.P/"Content/Blueprints/SandboxCharacter_Mover_ABP.uasset")=="587ddae6f9b8de7634f12c4090f4b023f1d82283968aa503552083c742813e92","restored graph source mismatch")
        M.need(b"UpdateProxyGroundNormal" not in asset.read_bytes() and b"UpdateProxyGroundLocation" not in asset.read_bytes() and b"UpdateProxyDirectionalInput" not in asset.read_bytes() and b"PWGv3ProxyAnimationFloor" not in asset.read_bytes(),"rejected CP208 graph still cooked")
        M.need(SP.sha(export)!="24d0ad598a3c5247bd425072fdfd92dacf780b9eccf065613e7f3aeeb4354e93","rejected CP208 export still cooked")
        manifest["restoredAnimCookedExport"]=SP.sha(export)
    if name=="CP211":
        asset=COOK/"Windows/AST_V1_18/Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
        M.need(b"UpdateProxyDirectionalInput" in asset.read_bytes() and b"UpdateProxyGroundNormal" not in asset.read_bytes(),"wrong source input graph cooked")
    if name=="CP214":
        asset=COOK/"Windows/AST_V1_18/Content/Blueprints/SandboxCharacter_Mover_ABP.uasset"
        M.need(b"UpdateProxyGroundLocation" in asset.read_bytes() and b"UpdateProxyDirectionalInput" not in asset.read_bytes() and b"UpdateProxyGroundNormal" not in asset.read_bytes(),"wrong floor-location graph cooked")
    log=evidence/("UAT-"+name+"-terminal.log")
    with log.open("xb") as f:f.write(raw)
    SP.write(evidence/("package-"+name+".json"),manifest)
    print("PACKAGE RECEIPT",len(files),manifest["totalBytes"],manifest["exeSHA256"])
    return manifest

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("uat_log");p.add_argument("--exit",type=int,required=True);p.add_argument("--candidate",choices=PL.CANDIDATES,default="CP185");a=p.parse_args()
    make(a.uat_log,a.exit,a.candidate)
