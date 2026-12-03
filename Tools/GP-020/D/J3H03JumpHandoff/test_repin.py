"""Changed-risk only: exact new package and rejection of altered inputs.
Does not rerun CP111/CP115 suites or regenerate native source.
"""
import argparse,json,shutil,tempfile
from pathlib import Path
from repin_package import PINS,ROOT,blob,read_pin,repin,verify_archive
def need(ok,why):
    if not ok:raise AssertionError(why)
def main():
    a=argparse.ArgumentParser()
    for arg in ("archive","review-checkout","independent-checkout","output"):a.add_argument("--"+arg,type=Path,required=True)
    a.add_argument("--origin",required=True)
    o=a.parse_args()
    pin=json.loads(PINS.read_text(encoding="utf-8"))
    old=json.loads(read_pin(ROOT/pin["cp113"]["nativeManifestPath"],pin["cp113"]["nativeManifestBlob"]))
    package=json.loads((o.output/"package-pins.json").read_text(encoding="utf-8"))
    need(package["nativeFiles"]==old["files"],"native manifest changed")
    need(package["outputFiles"]["review.py"]==pin["reviewer"]["blob"],"active classifier mismatch")
    need(package["outputFiles"]["test_trace.py"]==pin["reviewer"]["testBlob"],"active tests mismatch")
    need(package["outputFiles"]["capture-window.ps1"]==pin["capture"]["blob"],"capture script mismatch")
    need((o.output/"h03_route.py").read_bytes()==(o.archive/"h03_route.py").read_bytes() and
         (o.output/"prepare_launcher.py").read_bytes()==(o.archive/"prepare_launcher.py").read_bytes(),"route or launcher changed")
    need(package["historical"]["review"]=="TRACE_COVERAGE_INCOMPLETE" and package["historical"]["contact"]=="NOT_RUN","historical status altered")
    print("CP116_CHECK verified package pins, unchanged route and launcher, exact historical status PASS")
    def reject(fn,label):
        try:fn()
        except ValueError:print("CP116_CHECK",label,"PASS");return
        raise AssertionError("accepted "+label)
    reject(lambda:repin(o.archive,o.review_checkout,o.independent_checkout,o.output,o.origin),"existing destination rejected")
    with tempfile.TemporaryDirectory() as root:
        base=Path(root);bad=base/"archive";shutil.copytree(o.archive,bad)
        p=bad/"review.py";original=p.read_bytes()
        p.write_bytes((o.output/"review.py").read_bytes())
        reject(lambda:verify_archive(bad,old,pin),"archive old-reviewer replacement rejected")
        p.write_bytes(original)
        p=bad/"Stage"/old["files"][0]["path"];original=p.read_bytes()
        p.write_bytes(original+b"\n")
        reject(lambda:verify_archive(bad,old,pin),"modified native byte rejected")
        p.write_bytes(original)
        (bad/"extra.txt").write_text("extra",encoding="utf-8")
        reject(lambda:verify_archive(bad,old,pin),"extra member rejected")
        (bad/"extra.txt").unlink()
        p=bad/"manifest.json";original=p.read_bytes()
        m=json.loads(original);m["source"]="wrong";p.write_text(json.dumps(m),encoding="utf-8")
        reject(lambda:verify_archive(bad,old,pin),"forged native metadata rejected")
        p.write_bytes(original)
        need(verify_archive(bad,old,pin)==old["files"],"control archive not recovered")
    print("CP116_CHECKS 6/6 PASS; no native regeneration or build")
if __name__=="__main__":main()
