"""Read-only preflight and native UAT command for scoped Game candidate.
Not a cook result or a gameplay acceptance. No automatic launch.
Run only in reserved UE/BUILD slot with fresh paths and monitored disk.
"""
import json,shutil,subprocess
from pathlib import Path
import StepCourseMP as M
P=M.P; SP=M.SP; B=P/"Docs/Backups/GP050-MAIN11-CP185"
STAGE=P/"Saved/ChatGPT/PWGv3/GP-050/CP185-GameStage"
COOK=P/"Saved/Cooked"
EXE=P/"Binaries/Win64/AST_V1_18.exe"
TARGET=P/"Binaries/Win64/AST_V1_18.target"
UAT=SP.E/"Build/BatchFiles/RunUAT.bat"
DIRS=("/Game/SirrohIntegration","/Game/Input","/Game/Blueprints",
      "/Game/Characters/UEFN_Mannequin","/AST_ParkourSystem","/AST_StateManager")
def plan():
    for x in (STAGE,COOK,EXE,TARGET,UAT):SP.safe(x)
    r=json.loads((B/"game-build-CP185.json").read_bytes())
    M.need(r["exit"]==0 and SP.sha(EXE)==r["exeSHA256"] and SP.sha(TARGET)==r["targetReceiptSHA256"],"native Game build pin mismatch")
    M.need(SP.sha(B/"UBT-CP185-Game-b.log")==r["logSHA256"],"native Game compile receipt mismatch")
    M.need(all(SP.blob(P/f)==v for f,v in r["pins"].items() if not f.startswith("Tools/")) and all(SP.sha(P/f)==v for f,v in r["assets"].items()),"source or asset changed")
    M.need(SP.protected()==SP.PROTECTED,"protected saves changed")
    M.need(not COOK.exists() and not STAGE.exists(),"fresh cook and staging paths required; do not overwrite")
    M.need(shutil.disk_usage(P).free>50*1024**3,"need 50 GiB free before cook/stage")
    M.preflight("CP185")
    editor=B/"UBT-CP185-Editor.log"
    M.need(editor.is_file() and b"Result: Succeeded" in editor.read_bytes(),"current editor cook build not verified")
    # Keep normal AlwaysCook dependencies; explicit map overrides packaging
    # MapsToCook and NoDefaultMaps omits unrelated default showcase.
    extra=" ".join(("-NoDefaultMaps","-SkipZenStore","-DisablePlugins=LudusAI,NeoStackAI",*("-CookDir="+d for d in DIRS)))
    args=[str(UAT),"BuildCookRun","-project="+str(SP.PROJECT),"-target=AST_V1_18",
        "-platform=Win64","-clientconfig=Development","-skipbuild","-cook","-stage","-pak","-nop4",
        "-unattended","-map=/AST_PWGv3/Maps/L_PWGv3_Sandbox","-stagingdirectory="+str(STAGE),
        "-AdditionalCookerOptions="+extra]
    return dict(scope="SCOPED_COOK_STAGE_NOT_PRODUCT",command=subprocess.list2cmdline(args),cookRoot=str(COOK),stageRoot=str(STAGE),conflicts=SP.conflicts(),minimumFreeGiB=50,hardReserveGiB=20,protectedUnchanged=True,gameEXESHA256=r["exeSHA256"])
if __name__=="__main__":print(json.dumps(plan(),indent=2))
