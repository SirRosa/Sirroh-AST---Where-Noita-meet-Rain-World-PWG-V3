"""Exact R04 inputs and read-only preflight reuse. No UE at import."""
import ast
import hashlib
import json
import re
import runpy
import stat
import sys
import types
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18")
ENGINE = Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8")
ROOT = PROJECT / "Saved/ChatGPT/PWGv3/GP-020"
R04 = "20261202-TESTER02-ClockM0R04"
OLD = "20261201-GP020PENDULUM-REF02"
RIG = "20261202-TESTER02-B039-RIGM0"
CP = "20261201-TESTER02-B011-CP70Compile"
N = "20261201-TESTER02-B019-MeasurementM0/DiagnosticDeployment"
B030 = "20261202-TESTER02-B030-M0JointRuntime"
PRIOR = R04 + "/runtime-M0P-reflected"
DLL = "Binaries/Win64/UnrealEditor-GP020Measurement.dll"
DLL_SHA = "24a64d8a969447136f9fad858e2a01be0dec5eae0860aff9c6c8e9eea9badb9a"
BASE_DLL = "b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690"
MAP_SHA = "2da393a0ee941f0098dd2b8d052b6bcd48572b87a28c7dc9e0ab681fa2fad140"
CANDIDATE = "2da960155af172ffe9e818536914ad2415901ecab1cd9e62aa0293c2db4c882a"
WORLD = "/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"
MAP = "/Game/__PWGv3_Tester01_B001/L_NativeReference.L_NativeReference"
PINS = {
 R04+"/clock_batch_t03_reflected.py":"5144a9e67c6eb831d2f8b857fa9fd0f373f6b0c365159b06cd7ea0cfc1277011",
 R04+"/run_clock_runtime_reflected_t03.py":"552f623f8b5b81d88de97377b77c7e04217c9ddc3d749be30ed01f35deb71165",
 R04+"/run_build.py":"261d127a55b66f71cb2cf3d5816e50c15402bb8d9a0c86f8f94207046ea20081",
 CP+"/prepare_stage.py":"c9ecf66b0ef0b71673650c34fb678be4b192435aeef96d2f938186cf59669d26",
 N+"/verify_package.py":"a36e8d92030104ecaec2c784f8a057f33a8928fb07a74931a8f3ca0ef4a8fccb",
 OLD+"/driver.py":"1310f8c33b8691c56270a55cd2b2ef77ac3beeb7855f057809153b2e35c436eb",
 OLD+"/referenceMP05.py":"f8451a2492e490b651c2cf9f7bf649f7413b877ed1f1c4a548699bbfa073454d",
 RIG+"/prepare_fixture.py":"45542488be8816467521304b859619d45ca955959fff661e9141761e3d726c67",
 R04+"/receipt.json":"37f07c4b37c07aa732f83ab91bfd7720cd9f0eeb2f70964b05c5d60e6e796ad6",
 R04+"/build.log":"f4234b409f3e6a41ee45ee6148f622590b04f665acb7f4361172bfe6227028d2",
 R04+"/package-sha256.json":"d7607b21ab7cec9aa36a710737fcd0ec619b803787c72e2b8a39a81690bda020",
 R04+"/normalized-package-sha256.json":"9cd05bfc9eda810fbee4b0e098173e16ea54542e51b96c32c3602984d16a1ab3",
 R04+"/protected-before.json":"70b675c34051d082419bcbea7dce913787041fe9c2fa351ef3eea5cff24ea1e1",
 R04+"/protected-after.json":"70b675c34051d082419bcbea7dce913787041fe9c2fa351ef3eea5cff24ea1e1",
 RIG+"/content-before.json":"f9e7127a1e714a94cc1228b98fcf412b807dfef8e44a5da4873fa320e259e868",
 R04+"/runtime-M0P/receipt.json":"65a4331adcba66a9dd21a41f7aab380006ac22987fd8d6e074f942e9d3541b7e",
 PRIOR+"/receipt.json":"c12fcc737c14731d77b8aea4554077054425b9c3fc8a6140041d015f979db882",
 PRIOR+"/run/receipt.json":"eba9bf7ec1e023e7d17c4c053308e76ef3c52507aabfe6ad16c06aa0c87c8783",
 PRIOR+"/independent-terminal-review.json":"0b8d935774bb9bb8da83f9a02a9d1433f7622234d2690adba6c2040430930d7c",
 PRIOR+"/run/state.json":"b69a17b7a11d43fb47d469da057665f5aff60e73fcf3802741e1f72b9fc9c3a2",
 PRIOR+"/run/ue.log":"a9969aaab859fbc83cce1bad4b61706c6104c7858414eb604cbdc88b2970f60e",
 PRIOR+"/run/launch.json":"622651fa0121de46f74f2fe836ebd065936a1603a2dcc73038def9d36e8ed0de",
 PRIOR+"/run/clock-0005-poll.json":"61aaecc9a9b70703cd8c9b7289047aa8ef42114b68ef4f9cbf1d2cb378e4e7b2",
 PRIOR+"/run/clock-0006-poll.json":"d5b94becf27be8a58e8bae82156b7834b7b836c6a6e4d65abefd095314526ed6",
 PRIOR+"/run/userdir/Saved/Crashes/UECC-Windows-9F81E20A4E1314DCE2B2A7AE775FA70E_0000/CrashContext.runtime-xml":"af716705e3aadc620066c5acf54a408ea08aea571cdb2e86494a96bacb972a40",
 PRIOR+"/run/userdir/Saved/Crashes/UECC-Windows-9F81E20A4E1314DCE2B2A7AE775FA70E_0000/UEMinidump.dmp":"34d6b87470fbb59bfc69d6747c8ba1b282f035fbf3eeff3487318b56b9dfac76",
 B030+"/fixture-retained/L_NativeReference.umap":MAP_SHA,
}
BLOBS = {"completed_step":"f2946ced75f0098403b9cccf3b044e695a796c2a",
         "clock_m0_trial":"56ef8179aca871cf3ffddb8c2a1d7c4db50554b3",
         "integration_review":"3bc617b703b94755e7ddde3b38e699207c85e884"}

def require(ok, why):
    if not ok: raise ValueError(why)
def digest(raw): return hashlib.sha256(raw).hexdigest()
def blob(raw): return hashlib.sha1(b"blob "+str(len(raw)).encode()+b"\0"+raw).hexdigest()
def safe(path):
    path=Path(path).absolute()
    for p in (path,*path.parents):
        try: s=p.lstat()
        except FileNotFoundError: continue
        require(not stat.S_ISLNK(s.st_mode) and not getattr(s,"st_file_attributes",0)&0x400,"reparse/link "+str(p))
        if p==path and stat.S_ISREG(s.st_mode):require(s.st_nlink==1,"hardlink "+str(p))
    return path
def read(path, cap=32*1024*1024):
    p=safe(path);a=p.stat();require(p.is_file() and a.st_size<=cap,"file or cap "+str(p))
    raw=p.read_bytes();b=p.stat()
    require((a.st_dev,a.st_ino,a.st_size,a.st_mtime_ns)==(b.st_dev,b.st_ino,b.st_size,b.st_mtime_ns),"file changed "+str(p))
    return raw
def sha(path):return digest(read(path))
def obj(raw):
    def pairs(xs):
        d={}
        for k,v in xs:require(k not in d,"duplicate JSON key");d[k]=v
        return d
    def constant(s):raise ValueError("nonfinite JSON")
    return json.loads(raw.decode("utf-8-sig"),object_pairs_hook=pairs,parse_constant=constant)
def load(path):return obj(read(path))
def write_new(path,value):
    raw=json.dumps(value,indent=2,allow_nan=False).encode("utf-8")
    safe(path)
    with path.open("xb") as f:f.write(raw)
    require(read(path)==raw,"write readback")
def checked_inputs(root):
    root=safe(root);out={}
    for rel,want in PINS.items():
        out[rel]=sha(root/rel);require(out[rel]==want,"pin mismatch "+rel)
    for n,want in BLOBS.items():
        rel=R04+"/receiver/"+n+".py";raw=read(root/rel)
        require(blob(raw)==want,"receiver blob "+rel);out[rel]=digest(raw)
    return out

def verify_path(candidate, original, helper, control):
    require(digest(candidate)==CANDIDATE and control.prepare(original)==candidate,"exact candidate transform")
    prefix=helper.split(b"game_settings=u.get_default_object(u.GameMapsSettings)",1)
    require(len(prefix)==2 and prefix[0]==read(HERE/"referenceMP05-helper-prefix.py.txt"),"exact helper prefix")
    ast.parse(prefix[0].decode("utf-8-sig"))
    tree=ast.parse(candidate.decode("utf-8"))
    native={"start_pendulum_clock_observation","poll_pendulum_clock_observation","abort_pendulum_clock_observation"}
    calls=[n for n in ast.walk(tree) if isinstance(n,ast.Call) and isinstance(n.func,ast.Attribute) and n.func.attr in native]
    lambdas=[n for n in ast.walk(tree) if isinstance(n,ast.Lambda) and n.body in calls]
    require(len(calls)==len(lambdas)==1 and calls[0].func.attr=="start_pendulum_clock_observation","only deferred Start")
    require(not any(x.encode() in prefix[0] for x in native),"helper alternate clock path")
    return {"candidate_sha256":digest(candidate),"original_sha256":digest(original),
            "helper_sha256":digest(helper),"helper_prefix_sha256":digest(prefix[0]),"deferred_start_only":True}

def launch_args(template, run_dir, batch, run, nonce):
    require(type(template) is list and all(type(x) is str for x in template),"launch template")
    require(re.fullmatch(r"T03_NOSTART_[A-Z0-9_]{8,40}",run) is not None and re.fullmatch(r"[a-f0-9]{32}",nonce) is not None,"fresh identity")
    args=list(template)
    for prefix,value in (("-UserDir=",str(run_dir/"userdir")),("-abslog=",str(run_dir/"ue.log")),
                         ("-ExecutePythonScript=",batch.as_posix()),("-GP020MeasurementRun=",run),("-GP020MeasurementNonce=",nonce)):
        hits=[i for i,x in enumerate(args) if x.startswith(prefix)]
        require(len(hits)==1,"launch key "+prefix);args[hits[0]]=prefix+value
    for flag in ("-GP020Measurement","-GP020MeasurementClock","-nullrhi","-NoCompile","-NoLiveCoding"):
        require(args.count(flag)==1,"launch flag "+flag)
    require("-GP020MeasurementRig" not in args and "-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer,GP020Measurement" in args,"launch scope")
    return args

def guard(root, control):
    """Future Tester only: import exact retained helpers without their main.
    No source/build/launch function of the historical wrapper is called.
    Reject optimization: old reviewed guards rely on asserts.
    """
    require(sys.flags.optimize==0 and sys.version_info[:2]==(3,11),"Python 3.11 nonoptimized")
    require(Path(root)==ROOT,"exact original archive root")
    checked_inputs(root)
    verify_path(read(HERE/"clock_batch_no_start_control.py.txt"),read(root/(R04+"/clock_batch_t03_reflected.py")),read(root/(OLD+"/referenceMP05.py")),control)
    sys.dont_write_bytecode=True
    # Compile pinned source bytes directly instead of importing stale pyc.
    for name,rel in (("prepare_stage",CP+"/prepare_stage.py"),("verify_package",N+"/verify_package.py"),("run_build",R04+"/run_build.py"),*((n,R04+"/receiver/"+n+".py") for n in BLOBS)):
        require(name not in sys.modules,"run in fresh isolated interpreter: "+name)
        p=root/rel;raw=read(p)
        require(digest(raw)==PINS[rel] if rel in PINS else blob(raw)==BLOBS[name],"module pin")
        m=types.ModuleType(name);m.__file__=str(p);sys.modules[name]=m
        exec(compile(raw,str(p),"exec"),m.__dict__)
    wrapper=root/(R04+"/run_clock_runtime_reflected_t03.py")
    require(sha(wrapper)==PINS[R04+"/run_clock_runtime_reflected_t03.py"],"wrapper pin")
    # runpy only top-level definitions/imports. The exact wrapper's __main__
    # is not entered; only check() is used below.
    w=runpy.run_path(str(wrapper),run_name="gp020_nostart_guard")
    return w

def snapshot(w,root):
    # Old exact read-only guards include full content, protected source/saves,
    # package manifests, previous build archives and conflicting process census.
    pinned=checked_inputs(root)
    g,ct,raw,normal=w["check"]()
    v=w["v"];p=w["p"]
    require(len(normal)==19 and normal[DLL]==DLL_SHA and len(ct)==9450,"historical exact inventory")
    for previous in ("runtime-M0P","runtime-M0P-reflected"):
        a=root/R04/previous
        require(v.verify_tree(a/"plugin-retained",normal)["files"]==19 and sha(a/"fixture-retained/L_NativeReference.umap")==MAP_SHA,"retained runtime archive")
    # Old protected inventory already includes original live DLL; find exact
    # expected entry independently and rehash it.
    inv=g["inventory"]
    matches=list({(k,h) for group in inv.values() for k,h in group.items()
             if Path(k).name=="UnrealEditor-AST_PWGv3.dll"})
    require(len(matches)==1 and matches[0][1]==BASE_DLL and sha(PROJECT/matches[0][0])==BASE_DLL,"original live DLL")
    return {"protected":g,"content":ct,"raw":raw,"normal":normal,"pins":pinned,"original_dll_sha256":BASE_DLL}
