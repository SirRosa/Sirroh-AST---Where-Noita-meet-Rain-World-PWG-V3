import sys
import csv, hashlib, io, json, re, subprocess, uuid
from pathlib import Path
def digest(stream):
    h=hashlib.sha256()
    for block in iter(lambda:stream.read(1<<20),b''): h.update(block)
    return h.hexdigest()
root=Path('D:/PWG')
source=sys.argv[3]
recipe=int(sys.argv[1]) if len(sys.argv)>1 else 1415
side=int(sys.argv[2]) if len(sys.argv)>2 else 128
assert recipe==3367 and side==128
with (root/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll').open('rb') as binary:
    build=digest(binary)
engine=Path('D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe')
name=f'GP060-DEC005-BasinWideDecor-{recipe}-{side}-{uuid.uuid4().hex[:8]}'
run=root/'Saved'/'ChatGPT'/'PWGv3'/'GP-010'/name/'GP-010-B'/'roles'/'standalone'/'1'
def saves():
    result={}
    for folder in ('Saved/SaveGames','Saved/PWGv3Persistence'):
        for p in (root/folder).rglob('*'):
            if p.is_file():
                with p.open('rb') as f: result[p.relative_to(root).as_posix()]=digest(f)
    return result
rows=csv.reader(io.StringIO(subprocess.check_output(['tasklist.exe','/FO','CSV','/NH'],text=True,errors='replace')))
busy=[r[0] for r in rows if r and re.fullmatch(r'(Kingdom.*|Unreal.*|AutomationTool|ShaderCompile.*|MSBuild|cl|link|dotnet)\.exe',r[0],re.I)]
if busy: raise SystemExit('Occupied UE/game/compile slot: '+', '.join(busy))
before=saves()
(run/'Saved'/'SaveGames').mkdir(parents=True,exist_ok=False)
evidence=run/'bridge'
evidence.mkdir()
args=[str(engine),str(root/'AST_V1_18.uproject'),'/AST_PWGv3/Maps/L_PWGv3_Sandbox','-game','-UserDir='+str(run),
      '-PWGv3Harness','-PWGv3Sandbox','-PWGv3Physics2DDynamic','-PWGv3D32','-PWGv3D32Diagnostics',
      '-PWGv3D32FixedNP','-PWGv3D2WriterPilot','-PWGv3Scenario=GP010A_Control','-PWGv3Seed=847',
      '-PWGv3J1Terrain','-PWGv3J1WorldId=601','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1',
      '-PWGv3J1RemovalHalfCells=12','-PWGv3GP050ContinuousStepSP','-PWGv3GP050ContinuousStepMode',
      '-PWGv3GP050StepCourse','-PWGv3GP050FloorPose','-PWGv3GP050StepCourseAuto',
      '-PWGv3GP060FreshSlice','-PWGv3GP060GeneratedRegion','-PWGv3GP060Guided128','-PWGv3GP060CompleteBasin',
      '-PWGv3GP060BasinMutationTrial','-PWGv3GP060V2Surface','-PWGv3GP060Decorations',
      '-PWGv3GP040NativeAstVisual','-PWGv3GP060BasinAstQuery',f'-PWGv3GP060RecipeSeed={recipe}',f'-PWGv3GP060RulesSide={side}','-PWGv3GP031Style','-SirrohDeveloperNoSave','-PWGv3ExpectedSavedDir='+str(run/'Saved'),
      '-PWGv3Evidence='+str(evidence),'-PWGv3Run='+name,'-PWGv3Role=standalone','-PWGv3Nonce='+uuid.uuid4().hex,
      '-PWGv3Commit='+source,'-PWGv3Build='+build,'-AbsLog='+str(run/'UE.log'),
      '-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)',
      '-DisablePlugins=LudusAI','-windowed','-d3d11','-nosplash','-nosound','-SCCProvider=None','-notraceserver','-ResX=1280','-ResY=720']
(run/'args.json').write_text(json.dumps(args,indent=2),encoding='utf-8')
(run/'protected-before.json').write_text(json.dumps(before),encoding='utf-8')
with (run/'stdout.log').open('wb') as out:
    p=subprocess.Popen(args,cwd=root,stdout=out,stderr=subprocess.STDOUT)
    (run/'pid.txt').write_text(str(p.pid),encoding='ascii')
    print(f'GP060_GAME pid={p.pid} run={run}',flush=True)
    try: result=p.wait(timeout=500)
    except subprocess.TimeoutExpired:
        p.terminate() # exactly our own fixture; no other processes
        result=p.wait(timeout=20)
same=saves()==before
log=(run/'UE.log').read_text(encoding='utf-8',errors='replace') if (run/'UE.log').exists() else ''
def matching(regex):
    return re.findall(regex,log,re.MULTILINE)
markers={
    'sameInitialBasin':bool(matching(r'GP060_GUIDED_WORLD .*field=bad74e9eb43756ef.*published=1 owners=10 runs=2512')),
    'originalPlayerInput':bool(matching(r'GP060_BASIN_MUTATION_INPUT .*')),
    'localOwnerSubmitted':bool(matching(r'GP060_BASIN_MUTATION_REQUEST tx=1 count=18 .*')),
    'viewportTx1':bool(matching(r'J2_VIEWPORT_OBSERVED result=1 .* tx=1 ')),
    'viewportTx2':bool(matching(r'J2_VIEWPORT_OBSERVED result=1 .* tx=2 ')),
    'newPhysicalSupport':bool(matching(r'GP060_BASIN_MUTATION_LANDED tx=2 old_support=[1-9][0-9]* new_support=[1-9][0-9]*')),
    'noTerrainDenial':not bool(matching(r'GP020D32_DENY|GP060_BASIN_LOCAL_FRAME_DENIED|RequestExitWithStatus\(0, 43')),
    'protectedUnchanged':same,
}
# Decorations are produced by actual component rebuild, not by authored spawn claims.
decor={}
for tx, *counts in matching(r'GP031_SHOWCASE_DECOR epoch=[1-9][0-9]* tx=([12]) grass=([0-9]+) root=([0-9]+) stone=([0-9]+) fungi=([0-9]+) fire=([0-9]+) collision=0'):
    decor[int(tx)]=[int(x) for x in counts]
markers['decorBefore']=decor.get(1)==[36,36,22,17,0]
markers['decorAfter']=2 in decor and markers['decorBefore'] and all(after<=before for after,before in zip(decor[2],decor[1]))
markers['completeV2TextureBatch']=all(bool(matching(r'GP031_STYLE_UPLOAD_CPU bytes=655360 tx='+str(tx))) for tx in (1,2))
removed=[a-b for a,b in zip(decor.get(1,[0]*5),decor.get(2,[0]*5))] if 2 in decor else None
resultDoc=dict(exit=result,markers=markers,decor=decor,decorRemoved=removed,scope='existing V2 art and expanded soil-supported native flora and rocks on full field, refreshed after a canonical cut; no persistence, appearance approval or MP claim')
(run/'result.json').write_text(json.dumps(resultDoc,indent=2),encoding='utf-8')
print(resultDoc,flush=True)
rows=matching(r'GP060_(?:GUIDED_WORLD|BASIN_MUTATION[^\r\n]*)[^\r\n]*|J2_VIEWPORT_OBSERVED[^\r\n]*|(?:GP031_SHOWCASE_DECOR|GP031_STYLE_UPLOAD_CPU|GP040_AST_QUERY_BUILD|J1_REMOVAL_REFUSED|J1_DENY|GP060_BASIN_LOCAL_FRAME_DENIED|J1_(?:PREPARE|COMMIT)[A-Z_]*)[^\r\n]*')
for line in rows[:80]:
    print(line,flush=True)
raise SystemExit(0 if result==0 and all(markers.values()) else 4)