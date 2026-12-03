"""CP116: re-pin the accepted reviewer on an immutable CP113 extracted archive.
Offline only. Does not regenerate native code, run UE, launch, or build.
"""
import argparse,hashlib,json,shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[4]
PINS=ROOT/"Docs/Stages/GP-020/Tasks/GP-020-D/J3-D10-CP116-H03HandoffPins.json"
OLD_FILES={"manifest.json","source-pins.json","package-pins.json","review.py","test_trace.py","h03_route.py","prepare_launcher.py"}
def blob(data):return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
def require(ok,why):
    if not ok:raise ValueError(why)
def git(root,*args):
    return subprocess.check_output(["git","-C",str(root),*args],text=True).strip()
def read_pin(path,sha):
    require(path.is_file() and not path.is_symlink(),"missing/linked file "+str(path))
    data=path.read_bytes()
    require(blob(data)==sha,"blob mismatch "+str(path))
    return data
def write_json(path,value):
    with path.open("xb") as f:f.write((json.dumps(value,indent=2,sort_keys=True)+"\n").encode())
def write_bytes(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open("xb") as f:f.write(data)
    require(path.read_bytes()==data,"output readback "+str(path))
def members(root):
    require(root.is_dir() and not root.is_symlink(),"invalid archive root")
    out=set()
    for p in root.rglob("*"):
        require(not p.is_symlink() and (p.is_dir() or p.is_file()),"nonregular member "+str(p))
        if p.is_file():out.add(p.relative_to(root).as_posix())
    return out
def verify_archive(archive,old,pin):
    rows=old["files"]
    require(len(rows)==83 and len({r["path"] for r in rows})==83 and sum(r["blob"]!=r["r07Blob"] for r in rows)==4,"native row count")
    for row in rows:
        rel=Path(row["path"])
        require(not rel.is_absolute() and ".." not in rel.parts and rel.parts[0]=="Plugins","invalid Stage path")
    expected=OLD_FILES|{"Stage/"+r["path"] for r in rows}
    require(members(archive)==expected,"archive member closure")
    require(json.loads((archive/"package-pins.json").read_text(encoding="utf-8"))==old,"old package pins mismatch")
    require(json.loads((archive/"manifest.json").read_text(encoding="utf-8"))==
        {"source":old["source"],"r07Source":old["r07Source"],"files":rows},"native manifest mismatch")
    require(json.loads((archive/"source-pins.json").read_text(encoding="utf-8"))==
        {r["path"]:r["blob"] for r in rows},"source pins mismatch")
    for row in rows:read_pin(archive/"Stage"/row["path"],row["blob"])
    for name,sha in (("review.py",pin["cp113"]["oldReviewerBlob"]),("test_trace.py",pin["cp113"]["oldRegressionBlob"]),
                     ("h03_route.py",pin["unchanged"]["route"]["blob"]),("prepare_launcher.py",pin["unchanged"]["launcher"]["blob"])):
        read_pin(archive/name,sha)
    return rows
def repin(archive,review_checkout,independent_checkout,output,origin,pins_path=PINS):
    archive,review_checkout,independent_checkout,output=map(Path.resolve,(archive,review_checkout,independent_checkout,output))
    require(len({archive,review_checkout,independent_checkout,output})==4 and
            all(q not in output.parents and output not in q.parents for q in (archive,review_checkout,independent_checkout)),
            "separate output required")
    require(not output.exists(),"new output only")
    pin=json.loads(pins_path.read_text(encoding="utf-8"))
    require(origin in pin["cp113"]["artifacts"],"unknown artifact origin")
    old=json.loads(read_pin(ROOT/pin["cp113"]["nativeManifestPath"],pin["cp113"]["nativeManifestBlob"]))
    require(old["source"]==pin["cp113"]["source"] and old["r07Source"]==pin["cp113"]["r07Source"],"native source mismatch")
    rows=verify_archive(archive,old,pin)
    rp=pin["reviewer"];hp=rp["independent"]
    require(git(review_checkout,"rev-parse","HEAD")==rp["commit"] and git(independent_checkout,"rev-parse","HEAD")==hp["commit"],"review checkout mismatch")
    review=read_pin(review_checkout/rp["path"],rp["blob"])
    tests=read_pin(review_checkout/rp["testPath"],rp["testBlob"])
    evidence=read_pin(independent_checkout/hp["path"],hp["blob"])
    require(blob(review)!=pin["cp113"]["oldReviewerBlob"] and blob(tests)!=pin["cp113"]["oldRegressionBlob"],"old reviewer/test must not ship")
    capture=read_pin(ROOT/pin["capture"]["path"],pin["capture"]["blob"])
    instruction=(ROOT/pin["capture"]["instructions"]).read_bytes()
    # Read all inputs before creating output; source and old archive remain unchanged.
    output.mkdir(parents=True,exist_ok=False)
    for name in sorted(OLD_FILES-{"review.py","test_trace.py","package-pins.json"}):
        write_bytes(output/name,(archive/name).read_bytes())
    for row in rows:write_bytes(output/"Stage"/row["path"],read_pin(archive/"Stage"/row["path"],row["blob"]))
    for name,data in (("review.py",review),("test_trace.py",tests),("H3-CP02-IndependentReview.md",evidence),
                      ("capture-window.ps1",capture),("Tester-H03-Capture.md",instruction)):
        write_bytes(output/name,data)
    result={**pin,"artifactOrigin":pin["cp113"]["artifacts"][origin],
            "artifactOriginVerification":"H3 independently rehashed original ZIP; this repack validates extracted member closure and exact source bytes",
            "nativeSource":old["source"],"nativeFiles":rows,
            "outputFiles":{name:blob((output/name).read_bytes()) for name in sorted(members(output))}}
    write_json(output/"package-pins.json",result)
    require(members(output)==set(result["outputFiles"])|{"package-pins.json"},"new member closure")
    for name,sha in result["outputFiles"].items():read_pin(output/name,sha)
    require(verify_archive(archive,old,pin)==rows,"archive changed")
    print("CP116_NATIVE_STAGE files=83 delta=4 unchanged_vs_R07=79; unchanged_vs_CP113=83")
    print("CP116_REVIEWER",rp["commit"],rp["blob"],rp["testBlob"])
    print("CP116_H3_CP02",hp["commit"],hp["blob"])
    print("CP116_CAPTURE",pin["capture"]["blob"],blob(instruction),"H03_VISUAL_NOT_RUN")
    print("CP116_PACKAGE",origin,"files="+str(len(members(output))),"pins="+blob((output/"package-pins.json").read_bytes()))
    return result
def main():
    a=argparse.ArgumentParser()
    for arg in ("archive","review-checkout","independent-checkout","output"):a.add_argument("--"+arg,type=Path,required=True)
    a.add_argument("--origin",choices=("ubuntu","windows"),required=True)
    x=a.parse_args();repin(x.archive,x.review_checkout,x.independent_checkout,x.output,x.origin)
if __name__=="__main__":main()
