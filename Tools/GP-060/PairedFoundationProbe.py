import argparse, csv, hashlib, io, json, re, socket, subprocess, time, uuid
from pathlib import Path
def digest(stream):
    h=hashlib.sha256()
    for block in iter(lambda:stream.read(1<<20),b""): h.update(block)
    return h.hexdigest()
p=Path("D:/PWG")
eng=Path("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe")
args=argparse.ArgumentParser()
args.add_argument("commit")
args.add_argument("--seed",type=int,default=3367)
args.add_argument("--tool",action="store_true",help="enable existing GP-050 tool; does not send input")
args.add_argument("--manual",action="store_true",help="keep ready player session open until normal Esc or close")
args.add_argument("--climb",action="store_true",help="technical native climb input only; exclusive with player handoff")
args.add_argument("--climb-host",action="store_true",help="compare actual host input from the forward seat")
args.add_argument("--hang-up",action="store_true",help="enable existing AST mantle on the integrated field")
args.add_argument("--catch-only",action="store_true",help="verify catch on the loaded cave wall without jump")
args.add_argument("--catch-early",action="store_true",help="earlier brake under the same bounded catch-only route")
args.add_argument("--short-catch-lead",action="store_true",help="compare an earlier start with unchanged ACK and clearance")
a=args.parse_args()
if a.short_catch_lead and not a.catch_only:args.error("--short-catch-lead requires --catch-only")
if a.catch_early and not a.catch_only:args.error("--catch-early requires --catch-only")
assert len(a.commit)==40 and 0<a.seed<2**31 and not (a.manual and a.climb) and (not a.climb_host or a.climb)
dll=p/"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
with dll.open("rb") as fp: build=digest(fp)
rp=subprocess.check_output(["tasklist.exe","/FO","CSV","/NH"],text=True,errors="replace")
busy=[r[0] for r in csv.reader(io.StringIO(rp)) if r and re.fullmatch(r"(Kingdom.*|Unreal.*|AutomationTool|ShaderCompile.*|MSBuild|cl|link|dotnet)\.exe",r[0],re.I)]
if busy: raise SystemExit("Engine or project busy: "+", ".join(busy))
def saves():
    result={}
    for folder in ("Saved/SaveGames","Saved/PWGv3Persistence"):
        for f in (p/folder).rglob("*"):
            if f.is_file():
                with f.open("rb") as fd: result[f.relative_to(p).as_posix()]=digest(fd)
    return result
before=saves()
port=17785
with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock: sock.bind(("127.0.0.1",port))
name=f"GP060-PairedFoundation-{a.seed}-{uuid.uuid4().hex[:8]}"
root=p/"Saved/ChatGPT/PWGv3/GP-010"/name/"GP-010-B"/"roles"
procs={}; paths={}; offsets={}; found={"host":set(),"client":set()}
ready=False
catalogues={"host":{},"client":{}}
markers=("D2_INITIALIZED enabled=0","PWGv3_C_INPUT_READY","D2_WRITER_OBSERVATION accepted=1",
         "GP060_INTEGRATED_NATIVE_WRITER","GP060_GUIDED_WORLD","GP060_INTEGRATED_SOURCE role=client","GP060_STANDING_SUPPORT",
         "J2_VIEWPORT_OBSERVED result=1","J1_DENY","GP020_DENY","GP020C_ACTIVATION_REFUSED","J3_READINESS_GATE",
         "J3_ACTIVATE","D2_INITIAL_FIXTURE status=0","D2_INITIAL_FIXTURE status=5","D2_INITIAL_FIXTURE status=6",
         "J3_CLIENT_CLOSED","RequestExitWithStatus(0, 43","J3_CUTOVER_NP_ALIGNED",
         "GP060_CLIMB_SMOKE begin","GP060_CLIMB_SMOKE reverse","GP060_CLIMB_SMOKE end",
         "GP040_CATCH_INGRESS ","GP040_CATCH_SELECT ","GP040_CATCH_MOTOR ","GP040_HANG_INGRESS",
         "GP050_D1_ACCEPT","GP050_D1_REJECT","GP050_D5_SUCCESS")
terminal={"D2_INITIAL_FIXTURE status=5","D2_INITIAL_FIXTURE status=6","J1_DENY","GP020_DENY","GP020C_ACTIVATION_REFUSED",
          "J3_CLIENT_CLOSED","RequestExitWithStatus(0, 43"}
def tick(role):
    log=paths[role]/"UE.log"
    if not log.is_file():return
    with log.open("rb") as fd:
        fd.seek(offsets.get(role,0))
        while True:
            l=fd.readline()
            if not l.endswith(b"\n"):break
            offsets[role]=fd.tell()
            line=l.decode("utf-8",errors="replace").strip()
            if "Command Line:" in line or "commandline=" in line:continue
            c=re.search(r"GP040_CATCH_CATALOGUE .*?player=(\d+).*?count=(\d+)",line)
            if c:
                who,count=map(int,c.groups())
                if (who,count)!=(who,catalogues[role].get(who)):
                    catalogues[role][who]=count
                    print(role,line,flush=True)
            if (role=="host" and "J3_AUTHORITY_RECEIPT" in line and "interactive=1" in line) or (role=="client" and "J3_CUTOVER_NP_ALIGNED" in line):
                if "paired_tick" not in found[role]:
                    found[role].add("paired_tick")
                    print(role,line,flush=True)
            for m in markers:
                if m in line and m not in found[role]:
                    found[role].add(m)
                    print(role,line,flush=True)
def start(role):
    d=root/role/"1"
    (d/"Saved/SaveGames").mkdir(parents=True,exist_ok=False)
    (d/"bridge").mkdir();paths[role]=d
    world="/AST_PWGv3/Maps/L_PWGv3_Sandbox?listen" if role=="host" else f"127.0.0.1:{port}"
    cmd=[str(eng),str(p/"AST_V1_18.uproject"),world,"-game","-Multiprocess","-noanalytics","-nosplash","-nosound","-windowed","-d3d11","-SCCProvider=None","-notraceserver",
        "-DisablePlugins=LudusAI",f"-MULTIHOME=127.0.0.1",f"-Port={port}",
        "-ResX=960","-ResY=540","-WinY=40","-WinX="+("10" if role=="host" else "990"),
        "-PWGv3Harness","-PWGv3Sandbox","-PWGv3Physics2DDynamic","-PWGv3D32","-PWGv3D32Diagnostics","-PWGv3D32FixedNP","-PWGv3D2WriterPilot",
        "-PWGv3Scenario=GP010A_Control","-PWGv3Seed=847",
        "-SirrohDeveloperNoSave","-PWGv3GP040FieldPerf","-PWGv3GP040CapabilityMetrics","-PWGv3GP040GroundWitness","-PWGv3GP040GroundMotor",
        "-PWGv3GP040CatchMotor","-PWGv3GP040CatchPresentation","-PWGv3GP040Capture","-PWGv3GP040CatchIngress","-PWGv3GP040NativeAstInput","-PWGv3GP040NativeAstVisual","-PWGv3GP040NativeAstDrop",
        "-PWGv3GP040TraversalNP","-PWGv3GP040NP9NativeTest","-PWGv3GP060IntegratedTerrain",f"-PWGv3GP060RecipeSeed={a.seed}",
        "-PWGv3J1Terrain","-PWGv3J1WorldId=17","-PWGv3J1FloorBottom=2","-PWGv3J1FloorThickness=1","-PWGv3J1RemovalHalfCells=12",
        "-PWGv3J3TerrainMP","-PWGv3J3PhaseTrace","-PWGv3GP031ScaledSide=128","-PWGv3GP031DiagnosticScene","-PWGv3GP031Style",
        "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)",
        f"-UserDir={d}",f"-PWGv3ExpectedSavedDir={d/'Saved'}",f"-PWGv3Evidence={d/'bridge'}",f"-AbsLog={d/'UE.log'}",f"-PWGv3Run={name}",f"-PWGv3Role={role}",
        f"-PWGv3Nonce={uuid.uuid4().hex}",f"-PWGv3Commit={a.commit}",f"-PWGv3Build={build}"]
    if a.tool:cmd.append("-PWGv3GP050Tool")
    if a.manual:cmd.append("-PWGv3GP060ManualCave")
    if a.climb:cmd.append("-PWGv3GP060ClimbSmoke")
    if a.climb_host:cmd.append("-PWGv3GP060ClimbHost")
    if a.hang_up:cmd.append("-PWGv3GP040HangUp")
    if a.catch_only:cmd.append("-PWGv3GP060CatchOnly")
    if a.catch_early:cmd.append("-PWGv3GP060CatchEarly")
    if a.short_catch_lead:cmd.append("-PWGv3GP060CatchLead6")
    if role=="client":cmd.extend(["-PWGv3CombatRigSlicedStartup","-PWGv3CombatPrewarmPilot"])
    (d/"args.json").write_text(json.dumps(cmd,indent=2),encoding="utf-8")
    with (d/"stdout.log").open("xb") as f: child=subprocess.Popen(cmd,cwd=p,stdout=f,stderr=subprocess.STDOUT)
    procs[role]=child
    print(f"GP060_PAIR_PROCESS role={role} pid={child.pid} run={d}",flush=True)
def wait_role(role,mark,until):
    while mark not in found[role] and time.monotonic()<until and procs[role].poll() is None:
        for side in tuple(procs):
            tick(side)
            if found[side].intersection(terminal):raise RuntimeError(f"{side}: native failure {sorted(found[side].intersection(terminal))}")
        time.sleep(.4)
    if mark not in found[role]:raise RuntimeError(f"{role} not ready: {mark}")
try:
    start("host")
    start_at=time.monotonic()
    wait_role("host","D2_INITIALIZED enabled=0",start_at+180.)
    start("client")
    end=start_at+490.
    wait_role("client","PWGv3_C_INPUT_READY",end)
    wait_role("host","GP060_INTEGRATED_NATIVE_WRITER",end)
    wait_role("client","GP060_INTEGRATED_NATIVE_WRITER",end)
    print("GP060_PAIR_INPUT_READY host=",procs["host"].pid,"client=",procs["client"].pid,flush=True)
    while time.monotonic()<end and all(c.poll() is None for c in procs.values()):
        tick("host");tick("client")
        if (not ready and "GP060_INTEGRATED_SOURCE role=client" in found["client"] and
            all("J2_VIEWPORT_OBSERVED result=1" in f and "paired_tick" in f for f in found.values()) and
            all(len(x)==2 and all(count>0 for count in x.values()) for x in catalogues.values())):
            ready=True
            end=float("inf") if a.manual else time.monotonic()+80.
            print("GP060_PAIR_READY both_views=1 both_roles=1 ast_catalogues=1",flush=True)
        if any(f.intersection(terminal) for f in found.values()):break
        time.sleep(.5)
finally:
    for role,child in procs.items():
        tick(role)
        if child.poll() is None:
            subprocess.run(["taskkill.exe","/PID",str(child.pid)],capture_output=True,check=False) # only exact launcher-owned process
            try:child.wait(timeout=12)
            except subprocess.TimeoutExpired: print(f"GP060_PAIR_STILL_OPEN {role} {child.pid}",flush=True)
    final={"protectedUnchanged":saves()==before,"bothViews":ready,"catalogues":catalogues,
           "interactiveBoth":all("paired_tick" in f for f in found.values()),"engineFault":any(f.intersection(terminal) for f in found.values()),
           "markers":{k:sorted(v) for k,v in found.items()}}
    if root.is_dir():(root/"result.json").write_text(json.dumps(final,indent=2),encoding="utf-8")
    print("GP060_PAIR_RESULT",final,flush=True)
if not ready or not final["protectedUnchanged"] or final["engineFault"]: raise SystemExit(4)
