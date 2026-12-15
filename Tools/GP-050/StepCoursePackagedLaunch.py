"""Native staged Game candidate adapter; preserves original sandbox gate.

A staged project has its own ProjectDir. Every role's UserDir and bridge
must be rooted in that project, never the source project's protected saves.
No launch here. A completed UAT receipt and exact package manifest are
required before a runner can use this adapter.
"""
import json
from pathlib import Path
import StepCourseMP as M
from StepCourseGameCookPlan import STAGE,B,EXE,TARGET
SP=M.SP
FIXED_STAGE=M.P/"Saved/ChatGPT/PWGv3/GP-050/CP187-GameStage"
FIXED_EVIDENCE=M.P/"Docs/Backups/GP050-MAIN12-CP187"
CANDIDATES=("CP185","CP187","CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229")
INSTANCE="Plugins/AST_StateManager/Content/Blueprints/Instance/AST_GameInstance.uasset"

def candidate(name):
    if name=="CP185":return STAGE,B
    if name=="CP187":return FIXED_STAGE,FIXED_EVIDENCE
    if name=="CP188":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP188-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP188"
    if name=="CP189":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP189-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP189"
    if name=="CP190":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP190-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP190"
    if name=="CP192":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP192-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP192"
    if name=="CP193":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP193-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP193"
    if name=="CP195":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP195-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP195"
    if name=="CP196":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP196-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP196"
    if name=="CP197":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP197-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP197"
    if name=="CP198":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP198-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP198"
    if name=="CP199":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP199-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP199"
    if name=="CP203":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP203-GameStage",M.P/"Docs/Backups/GP050-MAIN12-CP203"
    if name=="CP208":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP208-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP207"
    if name=="CP209":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP209-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP209"
    if name=="CP211":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP211-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP211"
    if name=="CP212":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP212-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP212"
    if name=="CP213":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP213-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP213"
    if name=="CP214":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP214-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP214"
    if name=="CP215":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP215-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP215"
    if name=="CP218":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP218-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP218"
    if name=="CP222":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP222-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP222"
    if name=="CP224":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP224-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP224"
    if name=="CP225":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP225-GameStage",M.P/"Docs/Backups/GP050-MAIN13-CP225"
    if name=="CP226":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP226-GameStage",M.P/"Docs/Backups/GP050-MAIN14-CP226"
    if name=="CP227":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP227-GameStage",M.P/"Docs/Backups/GP050-MAIN14-CP227"
    if name=="CP229":return M.P/"Saved/ChatGPT/PWGv3/GP-050/CP229-GameStage",M.P/"Docs/Backups/GP050-MAIN14-CP229"
    raise ValueError("unknown candidate")

def build_checkpoint(name):
    return name if name in ("CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229") else "CP185"

def need(ok,msg):
    if not ok: raise RuntimeError(msg)

def layout(stage):
    stage=Path(stage)
    SP.safe(stage)
    # Accept only the actual nested Game binary, never the bootstrap stub.
    candidates=[q for q in (stage/"Windows"/"AST_V1_18",stage/"AST_V1_18")
        if (q/"Binaries/Win64/AST_V1_18.exe").is_file()]
    need(len(candidates)==1,"one staged project layout required")
    project=candidates[0];exe=project/"Binaries/Win64/AST_V1_18.exe"
    SP.safe(project);SP.safe(exe)
    return project,exe

def package_files(project,stage=None):
    project=Path(project);stage=Path(stage) if stage is not None else project
    need(stage==project or stage in project.parents,"invalid stage root")
    # Include the entire staged runtime, not only project content. Exclude
    # only fresh per-run evidence; other Saved paths remain pinned.
    ignored=project/"Saved/ChatGPT/PWGv3/GP-010"
    files=[]
    for f in stage.rglob("*"):
        if f==ignored or ignored in f.parents:continue
        SP.safe(f)
        if f.is_file():files.append(f)
    return sorted(files)

def receipt(stage=STAGE,evidence=B):
    project,exe=layout(stage)
    names=[name for name in CANDIDATES if (stage,evidence)==candidate(name)]
    need(len(names)==1,"unknown package evidence")
    name=names[0]
    r=json.loads((evidence/("package-"+name+".json")).read_bytes())
    need(r["scope"]=="SCOPED_COOK_STAGE_NOT_PRODUCT" and r["uatExit"]==0,"no successful UAT receipt")
    log=evidence/("UAT-"+name+"-terminal.log")
    if name in ("CP187","CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        need(r["configSHA256"]==SP.sha(M.P/"Config/DefaultGame.ini"),"packaging config changed")
        need(r["instanceSourceSHA256"]==SP.sha(M.P/INSTANCE),"AST instance source changed")
        need(r["instanceCookedSHA256"]==SP.sha(M.P/"Saved/Cooked/Windows/AST_V1_18"/INSTANCE),"AST instance cooked pin changed")
    if name in ("CP188","CP189","CP190","CP192","CP193","CP195","CP196","CP197","CP198","CP199","CP203","CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        from StepCoursePackagedAssetRequirements import requirements
        expected=set(requirements())
        if name in ("CP208","CP209","CP211","CP212","CP213","CP214","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):expected.add("Content/Blueprints/SandboxCharacter_Mover_ABP.uasset")
        need(set(r["runtimeAssets"])==expected,"runtime asset receipt incomplete")
        for path, hashes in r["runtimeAssets"].items():
            need(SP.sha(M.P/path)==hashes["source"],"runtime source asset changed "+path)
            need(SP.sha(M.P/"Saved/Cooked/Windows/AST_V1_18"/path)==hashes["cooked"],"runtime cooked asset changed "+path)
    if name in ("CP209","CP212","CP213","CP215","CP218","CP222","CP224","CP225","CP226","CP227","CP229"):
        need(SP.sha(M.P/"Saved/Cooked/Windows/AST_V1_18/Content/Blueprints/SandboxCharacter_Mover_ABP.uexp")==r["restoredAnimCookedExport"],"restored animation export changed")
    need(SP.sha(log)==r["uatLogSHA256"] and b"ExitCode=0 (Success)" in log.read_bytes(),"successful UAT log mismatch")
    need(project==Path(r["project"]) and exe==Path(r["exe"]),"staged layout mismatch")
    need(SP.sha(exe)==r["exeSHA256"]==SP.sha(EXE),"staged Game binary mismatch")
    need(SP.sha(TARGET)==r["targetReceiptSHA256"],"native target receipt changed")
    files=package_files(project,stage)
    actual={f.relative_to(stage).as_posix():SP.sha(f) for f in files}
    need(actual==r["files"],"staged package changed")
    need(SP.protected()==SP.PROTECTED,"source protected saves changed")
    return r

def transform(args,project,exe,directory):
    project=Path(project);exe=Path(exe);directory=Path(directory)
    SP.safe(project);SP.safe(directory);SP.safe(exe)
    root=project/"Saved/ChatGPT/PWGv3/GP-010"
    # Same native IsIsolatedSandbox directory grammar as editor fixture.
    rel=directory.relative_to(root)
    need(len(rel.parts)==5 and rel.parts[1:3]==("GP-010-B","roles")
         and rel.parts[3] in ("host","client") and rel.parts[4]=="1","invalid packaged role root")
    need(Path(args[0])==SP.EXE and Path(args[1])==SP.PROJECT and "-game" in args,"unexpected editor argv")
    need(args.count("-UserDir="+str(directory))==1 and
         args.count("-PWGv3ExpectedSavedDir="+str(directory/"Saved"))==1 and
         args.count("-PWGv3Evidence="+str(directory/"bridge"))==1,"role isolation args mismatch")
    # Game executable already selects its compiled project. Keep actual
    # sandbox map/connect URL, role, native NP/input and evidence arguments.
    return [str(exe),*(a for a in args[2:] if a!="-game")]

def conflicts():
    import csv,io,re,subprocess
    raw=subprocess.check_output(["tasklist.exe","/FO","CSV","/NH"],text=True,errors="replace")
    rx=re.compile(r"^AST_V1_18\.exe$",re.I)
    return M.SP.conflicts()+[(r[0],r[1]) for r in csv.reader(io.StringIO(raw)) if len(r)>=2 and rx.fullmatch(r[0])]
