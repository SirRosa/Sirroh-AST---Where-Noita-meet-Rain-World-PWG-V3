"""CP230: non-executing CP227 Developer startup configuration.

No process/network launch, directory creation, grant read/issue, privilege,
ACL operation, prior-session replay or protected lifecycle action.
Only the authorized operator may instantiate the unresolved inputs.
"""
import argparse
import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path

P = Path("D:/PWG")
STAGE = P / "Saved/ChatGPT/PWGv3/GP-050/CP227-GameStage"
PROJECT = STAGE / "Windows/AST_V1_18"
EXE = PROJECT / "Binaries/Win64/AST_V1_18.exe"
BACK = P / "Docs/Backups/GP050-MAIN14-CP227"
EVIDENCE = PROJECT / "Saved/ChatGPT/PWGv3/GP-010"
TESTER = Path("D:/PWGT")
SOURCE = "8da064ee80df95438ab55a8bf9f0464294d3c7d0"
EXE_SHA = "a22e055dfdefc192fa53fab42d1bddc3b0f90671b5bce921675df2d3b4eb773c"
MANIFEST_SHA = "1dcffad038fb52200da3ba547c2e937012ba0d87ce7e758583ccad2476c2dc6b"
BUILD_SHA = "3defd19b44d7f1a4faf18a14a977a5a20c998110794ae20d48196a5647959291"
MAP = "/AST_PWGv3/Maps/L_PWGv3_Sandbox"
NP = "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)"
COMMON = (
    "-PWGv3Harness", "-PWGv3Sandbox", "-PWGv3Physics2DDynamic", "-PWGv3D32",
    "-PWGv3D32Diagnostics", "-PWGv3D32FixedNP", "-PWGv3D2WriterPilot",
    "-PWGv3Scenario=GP010A_Control", "-PWGv3Seed=847", NP,
    "-PWGv3GP050Tool", "-PWGv3GP050Product",
    "-PWGv3GP040FieldPerf", "-PWGv3GP040CapabilityMetrics",
    "-PWGv3GP040GroundWitness", "-PWGv3GP040GroundMotor",
    "-PWGv3GP040CatchMotor", "-PWGv3GP040CatchPresentation",
    "-PWGv3GP040Capture", "-PWGv3GP040CatchIngress",
    "-PWGv3GP040NativeAstInput", "-PWGv3GP040NativeAstVisual",
    "-PWGv3GP040NativeAstDrop", "-PWGv3GP040TraversalNP",
    "-PWGv3GP040NP9NativeTest", "-PWGv3J1Terrain", "-PWGv3J1WorldId=17",
    "-PWGv3J1FloorBottom=2", "-PWGv3J1FloorThickness=1",
    "-PWGv3J1RemovalHalfCells=12", "-PWGv3J3TerrainMP",
    "-PWGv3J3PhaseTrace", "-PWGv3GP031ScaledSide=128",
    "-PWGv3GP040RigWitness", "-PWGv3GP040IKTrace",
    "-PWGv3GP031Showcase", "-MULTIHOME=127.0.0.1",
    "-Multiprocess", "-DisablePlugins=LudusAI", "-windowed", "-d3d11", "-nosplash",
    "-nosound", "-SCCProvider=None", "-notraceserver",
    "-ResX=880", "-ResY=540", "-WinY=40",
    "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0",
)
# These are unresolved slots, deliberately not valid credentials or an
# executable command. The tool has no mode for filling them.
HOST_NONCE = "<OPERATOR_HOST_EVIDENCE_NONCE>"
CLIENT_NONCE = "<OPERATOR_CLIENT_EVIDENCE_NONCE>"
GRANT = "<OPERATOR_FRESH_GRANT_ID>"
PROFILE = "<LIVE_SERVER_M1_PROFILE>"


def need(ok, message):
    if not ok:
        raise ValueError(message)


def safe(path):
    path = Path(path)
    need(path.is_absolute() and ".." not in path.parts, "absolute canonical path required")
    for item in reversed((path, *path.parents)):
        try:
            s = item.lstat()
        except FileNotFoundError:
            continue
        need(not stat.S_ISLNK(s.st_mode) and not
             (getattr(s, "st_file_attributes", 0) & 0x400), "reparse/symlink rejected")
    return path


def absent(path):
    safe(path)
    try:
        path.lstat()
    except FileNotFoundError:
        return
    raise ValueError("run already exists; choose a fresh identifier")


def sha(path):
    h = hashlib.sha256()
    safe(path)
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def read_pinned(path, pin):
    need(sha(path) == pin, "pinned receipt mismatch: " + path.name)
    return json.loads(path.read_bytes())


def package_check():
    # CP229 subsequently changed the source-tree Game EXE. Bind the archived
    # CP227 stage to its original receipt, NOT the unrelated current build.
    safe(STAGE)
    safe(PROJECT)
    safe(EXE)
    r = read_pinned(BACK / "package-CP227.json", MANIFEST_SHA)
    b = read_pinned(BACK / "game-build-CP227.json", BUILD_SHA)
    need(r["scope"] == "SCOPED_COOK_STAGE_NOT_PRODUCT" and r["uatExit"] == 0,
         "CP227 stage receipt invalid")
    need(Path(r["project"]) == PROJECT and Path(r["exe"]) == EXE and
         r["exeSHA256"] == EXE_SHA, "wrong archived CP227 layout")
    need(b["nativeSourceCommit"] == SOURCE and b["target"] == "AST_V1_18" and
         b["platform"] == "Win64" and b["configuration"] == "Development" and
         b["exit"] == 0 and b["exeSHA256"] == EXE_SHA and
         b["targetReceiptSHA256"] == r["targetReceiptSHA256"], "wrong build receipt")
    log = BACK / "UAT-CP227-terminal.log"
    need(sha(log) == r["uatLogSHA256"] and b"ExitCode=0 (Success)" in log.read_bytes(),
         "UAT receipt mismatch")
    expected = r["files"]
    need(len(expected) == 51 and expected.get(EXE.relative_to(STAGE).as_posix()) == EXE_SHA,
         "wrong immutable file manifest")
    actual = {}
    # Do not enter existing isolated run trees, including their grant files.
    for directory, dirs, files in os.walk(STAGE, followlinks=False,
                                          onerror=lambda e: (_ for _ in ()).throw(e)):
        base = safe(Path(directory))
        for name in list(dirs):
            child = safe(base / name)
            if child == EVIDENCE:
                dirs.remove(name)
        for name in files:
            child = safe(base / name)
            actual[child.relative_to(STAGE).as_posix()] = child
    need(actual.keys() == expected.keys(), "staged file inventory differs")
    for name, path in actual.items():
        need(sha(path) == expected[name], "staged file hash differs: " + name)
    return {"source": SOURCE, "exeSHA256": EXE_SHA, "manifestSHA256": MANIFEST_SHA,
            "verifiedFiles": len(actual), "configuration": "Development"}


def parameters(run, port):
    need(type(run) is str and re.fullmatch(r"CP230-OP-[A-Za-z0-9_-]{1,48}", run) is not None,
         "run must be a fresh CP230-OP-* identifier (ASCII letters, digits, _ or -)")
    need(type(port) is int and 1024 <= port <= 65535, "port must be 1024..65535")
    return run, port


def make_plan(run, port):
    run, port = parameters(run, port)
    root = EVIDENCE / run / "GP-010-B/roles"
    journal = TESTER / run / "F5-Isolated/TerrainJournal"
    roles = {}
    for role, nonce in (("host", HOST_NONCE), ("client", CLIENT_NONCE)):
        directory = root / role / "1"
        saved = directory / "Saved"
        args = [*COMMON, "-Port=" + str(port), "-UserDir=" + str(directory),
                "-PWGv3ExpectedSavedDir=" + str(saved), "-PWGv3Evidence=" + str(directory / "bridge"),
                "-PWGv3Run=" + run, "-PWGv3Role=" + role, "-PWGv3Nonce=" + nonce,
                "-PWGv3Commit=" + SOURCE, "-PWGv3Build=" + EXE_SHA,
                "-abslog=" + str(directory / "UE.log"), "-WinX=" + ("10" if role == "host" else "920")]
        if role == "host":
            args += ["-PWGv3DeveloperAdmission", "-PWGv3GP031F5Root=" + str(journal.parent)]
        else:
            args += ["-PWGv3CombatRigSlicedStartup", "-PWGv3CombatPrewarmPilot"]
        roles[role] = {"workingDirectory": str(PROJECT), "executable": str(EXE),
                       "userDir": str(directory), "savedDir": str(saved),
                       "bridgeDir": str(directory / "bridge"),
                       "requiredFreshDirectories": [str(saved / "SaveGames"), str(directory / "bridge")],
                       "argumentsTemplate": args,
                       "travelTemplate": MAP + "?listen" if role == "host" else
                           "127.0.0.1:" + str(port) + "?PWGv3GrantId=" + GRANT + "?PWGv3M1Profile=" + PROFILE}
    return {"schema": "PWG.CP230.OperatorDeveloper.Preparation.v1",
            "status": "PREPARED_NOT_AUTHORIZED", "launchAllowed": False,
            "run": run, "port": port, "endpoint": "127.0.0.1:" + str(port),
            "product": "NP9", "terrain": "128/10", "source": SOURCE,
            "roles": roles, "hostOnlyJournal": str(journal),
            "hostGrantRegistryPath": str(root / "host/1/Saved/GP050/DeveloperGrants.json"),
            "operatorRequired": [
                "Independent authorized server operator approval and exclusive slot.",
                "Fresh role directories and empty host-only journal, no inherited grants or saves.",
                "Operator supplies fresh evidence nonces for both roles.",
                "Observe actual host scope; operator owns fresh registry and selects real grant/profile.",
                "Native admission decides; no fallback if denied.",
                "Protected live J2-J4 lifecycle is NOT enabled or tested by this preparation."],
            "unresolved": [HOST_NONCE, CLIENT_NONCE, GRANT, PROFILE]}


def check_plan(plan):
    need(type(plan) is dict, "plan must be an object")
    # Exact canonical comparison: reject unknown fields, injected switches,
    # non-loopback, reused role paths, concrete credentials and enabled launch.
    expected = make_plan(plan.get("run"), plan.get("port"))
    need(plan == expected, "noncanonical, completed or altered preparation plan rejected")
    return True


def check_fresh(plan):
    check_plan(plan)
    safe(TESTER)
    need(TESTER.is_dir(), "native tester root D:/PWGT unavailable")
    if os.name == "nt":
        import ctypes
        need(ctypes.windll.kernel32.GetDriveTypeW(str(TESTER.anchor)) == 3,
             "native tester drive is not fixed")
    else:
        raise ValueError("CP227 requires Windows")
    safe(EVIDENCE)
    need(EVIDENCE.is_dir(), "staged evidence root unavailable")
    # Only metadata on proposed NEW namespaces. Never inspect old run content.
    absent(EVIDENCE / plan["run"])
    absent(TESTER / plan["run"])
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--run", required=True, help="fresh CP230-OP-* run ID")
    parser.add_argument("--port", required=True, type=int, help="operator-selected loopback port")
    a = parser.parse_args()
    try:
        plan = make_plan(a.run, a.port)
        check_fresh(plan)
        report = package_check()
        print(json.dumps({"preflight": report, "freshNamespaces": True,
                          "portAvailability": "NOT_PROBED", "plan": plan},
                         indent=2, allow_nan=False))
        return 0
    except (ValueError, OSError, KeyError) as e:
        print("CP230 PREPARATION DENIED: " + str(e), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
