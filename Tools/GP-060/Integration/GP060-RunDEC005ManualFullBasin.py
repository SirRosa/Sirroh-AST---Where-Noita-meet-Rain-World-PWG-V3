import sys, time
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
name=f'GP060-DEC005-ManualFullBasin-{recipe}-{side}-{uuid.uuid4().hex[:8]}'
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
      '-PWGv3GP050StepCourse','-PWGv3GP050FloorPose','-PWGv3GP060ManualCave','-PWGv3GP060ManualReadyOnly','-PWGv3GP050StepCourseAuto',
      '-PWGv3GP060FreshSlice','-PWGv3GP060GeneratedRegion','-PWGv3GP060Guided128','-PWGv3GP060CompleteBasin',
      '-PWGv3GP060V2Surface','-PWGv3GP060Decorations','-PWGv3GP060BasinMutationTrial',
      '-PWGv3GP040NativeAstVisual','-PWGv3GP060BasinAstQuery','-PWGv3GP060BasinAstLive',
      '-PWGv3GP040CatchIngress','-PWGv3GP040CatchMotor','-PWGv3GP040NativeAstInput','-PWGv3GP040CatchPresentation',
      '-PWGv3GP040HangUp','-PWGv3GP040NativeAstDrop',
      f'-PWGv3GP060RecipeSeed={recipe}',f'-PWGv3GP060RulesSide={side}','-PWGv3GP031Style','-SirrohDeveloperNoSave','-PWGv3ExpectedSavedDir='+str(run/'Saved'),
      '-PWGv3Evidence='+str(evidence),'-PWGv3Run='+name,'-PWGv3Role=standalone','-PWGv3Nonce='+uuid.uuid4().hex,
      '-PWGv3Commit='+source,'-PWGv3Build='+build,'-AbsLog='+str(run/'UE.log'),
      '-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)',
      '-DisablePlugins=LudusAI','-windowed','-d3d11','-nosplash','-nosound','-SCCProvider=None','-notraceserver','-ResX=1600','-ResY=900']
(run/'args.json').write_text(json.dumps(args,indent=2),encoding='utf-8')
(run/'protected-before.json').write_text(json.dumps(before),encoding='utf-8')
# Player controls the window. No timeout or input injection after readiness.
markers={}
native_line=re.compile(r'GP020D32_COMMIT .*?base_ms=([\d.]+) resim=0 x=([\d.-]+) y=[\d.-]+ z=([\d.-]+) vx=([\d.-]+) vz=([\d.-]+)')
last_sample=None
lowest=None
pos=0
announced=False
seen_x=0.0
ue_log=run/'UE.log'
with (run/'stdout.log').open('wb') as out:
    p=subprocess.Popen(args,cwd=root,stdout=out,stderr=subprocess.STDOUT)
    (run/'pid.txt').write_text(str(p.pid),encoding='ascii')
    print(f'GP060_MANUAL_GAME pid={p.pid} run={run}',flush=True)
    while True:
        if ue_log.is_file():
            with ue_log.open('rb') as f:
                f.seek(pos)
                while True:
                    line=f.readline()
                    if not line.endswith(b'\n'): break
                    pos=f.tell()
                    line=line.decode('utf-8',errors='replace').strip()
                    for key in ('GP060_STANDING_SUPPORT','GP060_GUIDED_WORLD','J2_VIEWPORT_OBSERVED result=1','GP060_MANUAL_READY','GP060_MANUAL_HANDOFF','GP060_MANUAL_EXIT','J1_DENY','GP020_DENY','RequestExitWithStatus(0, 43','GP020D32_STANCE_BOUNDARY_DENY','GP060_JOINT_STANCE_APPLIED','GP031_SHOWCASE_DECOR','GP060_BASIN_MUTATION_LANDED','GP040_CATCH_INGRESS'):
                        if key in line and key not in markers:
                            markers[key]=line
                            print(line,flush=True)
                    m=native_line.search(line)
                    if m:
                        last_sample=tuple(map(float,m.groups()))
                        lowest=last_sample[2] if lowest is None else min(lowest,last_sample[2])
        exact='field=bad74e9eb43756ef' in markers.get('GP060_GUIDED_WORLD','') and 'owners=10 runs=2512' in markers.get('GP060_GUIDED_WORLD','')
        if not announced and exact and all(k in markers for k in ('GP060_STANDING_SUPPORT','J2_VIEWPORT_OBSERVED result=1','GP060_MANUAL_READY','GP060_MANUAL_HANDOFF','GP031_SHOWCASE_DECOR')):
            announced=True
            print(f'GP060_MANUAL_CAN_PLAY pid={p.pid} ready=1 input=player_only',flush=True)
        if p.poll() is not None: break
        if announced and last_sample and last_sample[0]-seen_x>=2500:
            seen_x=last_sample[0]
            print('GP060_MANUAL_SAMPLE t_ms=%.0f x=%.1f z=%.1f vx=%.1f vz=%.1f'%last_sample,flush=True)
        time.sleep(.5)
same=saves()==before
fatal=any(k in markers for k in ('J1_DENY','GP020_DENY','RequestExitWithStatus(0, 43','GP020D32_STANCE_BOUNDARY_DENY'))
result=dict(exit=p.returncode,engineFault=fatal,protectedUnchanged=same,manualReady=announced,lowestZ=lowest,lastSample=last_sample,marks=markers)
(run/'result.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(f'GP060_MANUAL_DONE no_save_unchanged={int(same)} ready={int(announced)} last={last_sample} min_z={lowest}',flush=True)
raise SystemExit(0 if announced and same and not fatal and p.returncode==0 else 4)