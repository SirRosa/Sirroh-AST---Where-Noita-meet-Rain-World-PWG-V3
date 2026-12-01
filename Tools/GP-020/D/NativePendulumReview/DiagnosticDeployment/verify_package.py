"""B012-only read-only package verifier. No installation, build, launch or write.
Output is a recipe for a separately granted Tester staging transaction.
Do not use as proof of UE runtime loading, isolation or solver timing.
"""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat

HERE = Path(__file__).resolve().parent
DESCRIPTOR = "GP020Measurement.uplugin"
MODULES = "Binaries/Win64/UnrealEditor.modules"
RAW = "805206aa3aad80f712fed039df22cd7611aa06656c38cc79265d7bcc7ce9e3ef"
NORMAL = "4860dd110e48b192a78cc03ccd7b0ca0e435aadc5e73a7f4ef4b9d16bc817d4a"
DLL = "Binaries/Win64/UnrealEditor-GP020Measurement.dll"
DLL_SHA = "241fe1b0eb47fb471de27aee9b6c0644c41144a43cd4c54c7c6f288191536dc8"
BUILD_ID = "55116800"
REPARSE = getattr(stat,"FILE_ATTRIBUTE_REPARSE_POINT",0x400)
EXPECTED_MODULE = {"Name":"GP020Measurement","Type":"Editor","LoadingPhase":"Default","PlatformAllowList":["Win64"]}

def req(ok, why):
    if not ok:
        raise ValueError(why)
def digest(b):
    return hashlib.sha256(b).hexdigest()
def json_object(raw):
    def pairs(xs):
        d={}
        for k,v in xs:
            req(k not in d,"duplicate JSON key")
            d[k]=v
        return d
    def constant(s):
        raise ValueError("nonfinite JSON constant")
    d=json.loads(raw,object_pairs_hook=pairs,parse_constant=constant)
    req(type(d) is dict,"expected JSON object")
    return d
def descriptor(raw,normalized):
    req(digest(raw)==(NORMAL if normalized else RAW),"exact B012 descriptor hash mismatch")
    d=json_object(raw)
    req(type(d.get("FileVersion")) is int and d["FileVersion"]==3 and d.get("Installed") is True
        and d.get("CanContainContent") is False and d.get("EngineVersion")=="5.8.0"
        and d.get("Modules")==[EXPECTED_MODULE],"unexpected descriptor semantics")
    req(("EnabledByDefault" in d and d["EnabledByDefault"] is False) if normalized
        else "EnabledByDefault" not in d,"incorrect default activation policy")
    return d
def normalize(raw):
    original=descriptor(raw,False)
    before=b'\t"CanContainContent": false,\r\n'
    req(raw.count(before)==1,"exact patch location")
    result=raw.replace(before,b'\t"EnabledByDefault": false,\r\n'+before,1)
    corrected=descriptor(result,True)
    req(corrected=={**original,"EnabledByDefault":False},"non-activation descriptor drift")
    return result
def validate_modules(raw):
    m=json_object(raw)
    req(m=={"BuildId":BUILD_ID,"Modules":{"GP020Measurement":"UnrealEditor-GP020Measurement.dll"}},"wrong build/module identity")
    return m
def manifest():
    p=json_object((HERE/"b012-package.json").read_bytes())
    original=p["original"];normalized=p["normalized"]
    req(p.get("schema")=="GP020Measurement.B012Package.v1" and p.get("source")=="22d5743d20891ad089a41ca0db03a95c5703023a"
        and p.get("buildId")==BUILD_ID and p.get("engineCL")==56057345,"wrong pinned source")
    req(len(original)==13 and original.get(DESCRIPTOR)==RAW and original.get(DLL)==DLL_SHA
        and normalized=={**original,DESCRIPTOR:NORMAL},"manifest delta must be descriptor only")
    for x in (original,normalized):
        expected_paths(x)
    return p
def expected_paths(hashes):
    req(type(hashes) is dict and hashes,"empty or invalid manifest")
    paths=set();dirs=set();fold=set()
    for name,value in hashes.items():
        req(type(name) is str and type(value) is str and re.fullmatch(r"[a-f0-9]{64}",value),"invalid hash entry")
        p=PurePosixPath(name)
        req(not p.is_absolute() and p.as_posix()==name and len(p.parts)>0 and
            all(re.fullmatch(r"[A-Za-z0-9_.-]+",part) and part not in (".","..") and not part.endswith(".") for part in p.parts),"unsafe path")
        req(name.casefold() not in fold,"case alias")
        fold.add(name.casefold());paths.add(name)
        dirs.update(x.as_posix() for x in p.parents if x.as_posix()!=".")
    req(not paths&dirs,"file directory collision")
    req(len({x.casefold() for x in paths|dirs})==len(paths|dirs),"case alias directory")
    return paths,dirs
def checked_stat(p):
    s=p.lstat()
    req(not stat.S_ISLNK(s.st_mode) and not (getattr(s,"st_file_attributes",0)&REPARSE),"symlink/reparse point")
    return s
def filehash(p):
    h=hashlib.sha256()
    first=checked_stat(p)
    req(stat.S_ISREG(first.st_mode) and first.st_nlink==1,"not an independent ordinary file")
    with p.open("rb") as f:
        for buf in iter(lambda:f.read(1024*1024),b""):
            h.update(buf)
    after=checked_stat(p)
    req((first.st_dev,first.st_ino,first.st_size,first.st_mtime_ns)==(after.st_dev,after.st_ino,after.st_size,after.st_mtime_ns),"file changed during read")
    return h.hexdigest()
def verify_tree(root, hashes):
    # Read-only. Caller independently coordinates an exclusive stable Tester
    # package root; filesystem races outside this audit remain unsupported.
    root=Path(root).absolute()
    req(stat.S_ISDIR(checked_stat(root).st_mode),"root not directory")
    for parent in root.parents:
        req(stat.S_ISDIR(checked_stat(parent).st_mode),"ancestor not ordinary directory")
    paths,dirs=expected_paths(hashes)
    seen=set();seen_dirs=set()
    def walk(directory,rel):
        with os.scandir(directory) as entries:
            for e in entries:
                p=Path(e.path);name=(rel+"/"+e.name).lstrip("/")
                st=checked_stat(p)
                if stat.S_ISDIR(st.st_mode):
                    req(name in dirs,"unexpected directory "+name)
                    seen_dirs.add(name);walk(p,name)
                else:
                    req(name in paths and name not in seen,"unexpected file "+name)
                    req(filehash(p)==hashes[name],"hash mismatch "+name)
                    seen.add(name)
    walk(root,"")
    req(seen==paths and seen_dirs==dirs,"incomplete package closure")
    return {"files":len(seen),"directories":len(seen_dirs)}
def audit(root,normalized=False):
    p=manifest()
    hashes=p["normalized" if normalized else "original"]
    report=verify_tree(root,hashes)
    root=Path(root)
    raw=(root/DESCRIPTOR).read_bytes()
    descriptor(raw,normalized)
    module=(root/MODULES).read_bytes()
    req(digest(module)==hashes[MODULES],"module manifest changed")
    validate_modules(module)
    result=raw if normalized else normalize(raw)
    return {"status":"VERIFIED_NORMALIZED_BYTES" if normalized else "VERIFIED_RAW_RECIPE_ONLY",
            "source":p["source"],"buildId":BUILD_ID,"dllSha256":DLL_SHA,"files":report["files"],
            "normalizedDescriptorSha256":NORMAL,"normalizedDescriptorBase64":base64.b64encode(result).decode("ascii"),
            "normalizedExpectedFiles":p["normalized"],"runtimeAuthorized":False,"runtimeVerified":False}
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package",type=Path)
    parser.add_argument("--normalized",action="store_true",help="verify a separately prepared copy, never write")
    a=parser.parse_args()
    print(json.dumps(audit(a.package,a.normalized),indent=2))
if __name__=="__main__":
    main()
