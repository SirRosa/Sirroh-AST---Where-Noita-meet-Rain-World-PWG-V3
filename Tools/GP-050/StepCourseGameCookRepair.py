"""CP187 packaging repair: explicit AST_GameInstance cook dependency.
CP185 Game/Editor binaries and failed staged evidence are retained.
Default read-only plan; no launch or writes.
"""
import argparse,json,shutil,subprocess
from StepCoursePackagedAssetRequirements import CP188_DIRS,requirements
import StepCoursePackagedLaunch as PL
import StepCourseMP as M
import StepCourseRuntimeCompetition as RC
from StepCourseGameCookPlan import COOK,EXE,TARGET,UAT,DIRS
SP=M.SP

def plan(name="CP187"):
    stage,evidence=PL.candidate(name)
    current=M.P/"Config/DefaultGame.ini"
    backup=evidence/"DefaultGame.ini.before"
    for p in (stage,evidence,current,backup,M.P/PL.INSTANCE,UAT):SP.safe(p)
    before=backup.read_text(encoding="utf-8-sig")
    anchor='+DirectoriesToAlwaysCook=(Path="/NNEDenoiser")' if name=="CP187" else '+DirectoriesToAlwaysCook=(Path="/AST_StateManager/Blueprints/Instance")'
    added=('+DirectoriesToAlwaysCook=(Path="/AST_StateManager/Blueprints/Instance")',) if name=="CP187" else tuple('+DirectoriesToAlwaysCook=(Path="'+d+'")' for d in CP188_DIRS)
    M.need(before.count(anchor)==1 and all(line not in before for line in added),"unexpected packaging backup")
    M.need(current.read_text(encoding="utf-8-sig")==before.replace(anchor,anchor+"\n"+"\n".join(added)),"unexpected config delta")
    if name=="CP188":
        M.need(all((M.P/path).is_file() for path in requirements()),"required runtime source absent")
        previous_stage,previous_evidence=PL.candidate("CP187")
        previous=json.loads((previous_evidence/"package-CP187.json").read_bytes())
        project,_=PL.layout(previous_stage)
        M.need({f.relative_to(previous_stage).as_posix():SP.sha(f) for f in PL.package_files(project,previous_stage)}==previous["files"],"previous stage changed")
    M.need((M.P/PL.INSTANCE).is_file(),"required AST instance source absent")
    M.need(not stage.exists(),"fresh corrected stage required")
    old=PL.receipt()
    M.preflight("CP185")
    M.need(old["exeSHA256"]==SP.sha(EXE) and old["targetReceiptSHA256"]==SP.sha(TARGET),"Game build changed")
    M.need(shutil.disk_usage(M.P).free>50*1024**3,"need 50 GiB before cook")
    M.need(RC.enough_memory(RC.memory(),True),"memory reserve")
    M.need(not PL.conflicts(),"active game/build")
    extra=" ".join(("-NoDefaultMaps","-SkipZenStore","-DisablePlugins=LudusAI,NeoStackAI",*("-CookDir="+d for d in DIRS)))
    args=[str(UAT),"BuildCookRun","-project="+str(SP.PROJECT),"-target=AST_V1_18",
        "-platform=Win64","-clientconfig=Development","-skipbuild","-cook","-iterativecooking","-stage","-pak","-nop4",
        "-unattended","-map=/AST_PWGv3/Maps/L_PWGv3_Sandbox","-stagingdirectory="+str(stage),
        "-AdditionalCookerOptions="+extra]
    return dict(scope=name+"_PACKAGING_REPAIR",command=subprocess.list2cmdline(args),cookRoot=str(COOK),
                stageRoot=str(stage),configSHA256=SP.sha(current),instanceSourceSHA256=SP.sha(M.P/PL.INSTANCE),
                oldPackagePreserved=True,protectedUnchanged=True,gameEXESHA256=old["exeSHA256"])
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--candidate",choices=("CP187","CP188"),default="CP187")
    print(json.dumps(plan(p.parse_args().candidate),indent=2))
