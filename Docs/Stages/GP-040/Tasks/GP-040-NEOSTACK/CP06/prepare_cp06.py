"""Offline fixture preparation; creates two owned projects; no Unreal or profile IO."""
import pathlib, json, hashlib, shutil, stat, sys
ROOT=pathlib.Path(__file__).resolve().parent
DEP=pathlib.Path(r"D:/0 Sirro/ATI-H1-20261201/Deployment")
STAGE=DEP/"Stage/4.0.17/NeoStackAI"
TEMPLATE=ROOT.parent/"GP-040-NEOSTACK-CP05/VendorTests"
NEO=ROOT/"NeoFixture"
ORACLE=ROOT/"NativeOracle"
def require(b,s):
    if not b: raise RuntimeError(s)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text(encoding="utf-8-sig"))
def safe(p):
    for q in (p,*p.parents):
        if q.exists(): require(not (getattr(q.lstat(),"st_file_attributes",0)&stat.FILE_ATTRIBUTE_REPARSE_POINT),"reparse point")
def hashes(p):
    safe(p)
    out={}
    for f in p.rglob("*"):
        require(not (getattr(f.lstat(),"st_file_attributes",0)&stat.FILE_ATTRIBUTE_REPARSE_POINT),"reparse point")
        if f.is_file(): out[f.relative_to(p).as_posix()]=sha(f)
    return out
def main():
    require(not NEO.exists() and not ORACLE.exists(),"workspace already exists")
    require(shutil.disk_usage(ROOT).free>40*1024**3,"disk headroom")
    m=read(STAGE.parent/"manifest.json")
    require(m["version"]=="4.0.17" and m["build_id"]=="55116800","stage pin")
    require(hashes(STAGE)==m["files"],"stage integrity")
    pins={"VendorTests.uproject":"ce29f6e0e4c9ecdcfaa6a62fa6ab7bcf7bd31ef4db4e8fbbac353dfece7592b3","Config/DefaultEngine.ini":"e8b3aae5866d20e5a083bc055b6e503d2e73250128f5d48ea57f4e4fe509f2ef","Config/DefaultNeoStackAI.ini":"cec4e6671d59a0a980fba1a150c0f2ec9704d8f3087f6d6f1425804c7d897534"}
    for f,h in pins.items(): require(sha(TEMPLATE/f)==h,"CP05 control mismatch "+f)
    NEO.mkdir(); (NEO/"Config").mkdir(); (NEO/"Plugins").mkdir(); (NEO/"Content").mkdir()
    shutil.copyfile(TEMPLATE/"VendorTests.uproject",NEO/"NeoFixture.uproject")
    for f in ("Config/DefaultEngine.ini","Config/DefaultNeoStackAI.ini"): shutil.copyfile(TEMPLATE/f,NEO/f)
    shutil.copytree(STAGE,NEO/"Plugins/NeoStackAI")
    require(hashes(NEO/"Plugins/NeoStackAI")==m["files"],"copy integrity")
    shutil.copytree(ROOT/"OracleTemplate",ORACLE)
    (ORACLE/"Config").mkdir(); (ORACLE/"Content").mkdir()
    shutil.copyfile(TEMPLATE/"Config/DefaultEngine.ini",ORACLE/"Config/DefaultEngine.ini")
    scripts={p.name:sha(p) for p in (ROOT/"Scripts").glob("*.lua")}
    require(set(scripts)=={"01_fixture.lua","02_retarget.lua","03_readback.lua"},"script names")
    report={"state":"PREPARED_NOT_RUN","stage_files":len(m["files"]),"neo_controls":{f:sha(NEO/f) for f in ("NeoFixture.uproject","Config/DefaultEngine.ini","Config/DefaultNeoStackAI.ini")},"oracle_sources":hashes(ORACLE/"Source"),"oracle_descriptor":sha(ORACLE/"CP06Oracle.uproject"),"scripts":scripts,"free_gib":shutil.disk_usage(ROOT).free/1024**3}
    (ROOT/"prepared.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
    print(json.dumps(report,indent=2))
if __name__=="__main__":
    try: main()
    except Exception as e: print("STOP:",str(e));sys.exit(1)
